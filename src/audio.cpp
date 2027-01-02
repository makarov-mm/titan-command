#include "mixer.hpp"
#include "battle.hpp"
#include "sound_files.hpp"

#ifdef __APPLE__
#include <AudioToolbox/AudioToolbox.h>
#include <Accelerate/Accelerate.h>
#include <chrono>
#else
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <wrl/client.h>
#endif

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <mutex>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>

namespace tc {
namespace sound {
static std::uint64_t nowMs() {
#ifdef __APPLE__
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
#else
    return GetTickCount64();
#endif
}

struct Profile {
    float seconds, level;
    unsigned gapMs;
};

// Suppress duplicate transients when a formation fires on the same tick.
constexpr Profile profiles[] = {
    { .08f, .14f, 35 }, { .13f, .16f, 45 }, { .19f, .15f, 90 }, // Select, Order, Invalid
    { .12f, .16f, 45 }, { .29f, .18f, 90 },                      // Queue, Ready
    { .26f, .13f, 55 }, { .29f, .11f, 84 }, { .85f, .18f, 135 }, // Gun, Laser, Shell
    { .55f, .15f, 115 },                                         // Flame
    { 1.4f, .21f, 170 }, { .44f, .19f, 180 },                    // Explosion, Captured
    { .83f, .21f, 600 }, { 1.2f, .22f, 600 },                     // Victory, Defeat
    { .73f,.17f,115 }, { 1.14f,.22f,130 }, { 2.45f,.28f,240 }, // rockets, artillery, collapse
    { .57f,.14f,210 }, { .84f,.14f,270 }, { 1.28f,.12f,425 }, { .72f,.13f,275 }, // machinery
    { 3.8f,.14f,840 }, { 4.2f,.115f,840 }, { 4.3f,.14f,840 }, // surf, wind, hangar
    { .21f,.14f,55 }, { .9f,.19f,1600 }, { .58f,.16f,170 },
    { .91f,.115f,290 }, { .63f,.12f,315 }, { .46f,.10f,650 }, // driveline, hydraulic piston, suspension
    { 4.f,.135f,840 }, { .34f,.13f,185 }, { .93f,.17f,165 }, // rain, flyby, sonic
    { .68f,.16f,125 }, { 2.85f,.2f,225 } // electric discharge, molten slag
};
static_assert(std::size(profiles) == unsigned(Cue::Count));

void loadEffects(const std::filesystem::path& assets,Recordings& recordings) {
    constexpr const char* names[]{
        "Select","Order","Invalid","Queue","Ready","Gun","Laser","Shell","Flame","Explosion",
        "Captured","Victory","Defeat","Rocket","Heavy","Collapse","Weld","Treads","Rotor","Ore",
        "Surf","Wind","Hangar","Debit","Warning","Deploy","Engine","Hydraulic","Suspension","Rain","Flyby","Sonic","Discharge","Slag"
    };
    static_assert(std::size(names)==unsigned(Cue::Count));
    constexpr unsigned hz=rate/2;
    const auto folder=assets/"effects";
    for(unsigned i=0;i<std::size(names);++i)
        recordings.effects[i]=loadSoundFile(folder/names[i],1,hz,hz*8,hz/100);
}

// Random start points prevent a whole convoy from repeating the same stroke.
// The engine and tracks overlap under a short window, actuators play from rest.
static float fieldSample(const Samples& pcm,float at,unsigned offset) {
    const auto index=(unsigned(at)+offset)%pcm.size();
    const auto next=index+1<pcm.size()?index+1:0;
    return std::lerp(float(pcm[index]),float(pcm[next]),at-unsigned(at))/32768.f;
}

// Chassis resonance and filtered noise follow the weapon design of Titan
// Rivals. The command deck uses relay clicks, scanner sweeps and servos.
float Voice::sample(const Recordings& recordings) {
    // One-shots never wrap. Preserve the recorded attack, including the first
    // few milliseconds of a shot. The common mixer handles pan, gain and echo.
    // Short, falling 73 to 45 Hz pressure pulse under both the shipped
    // blast recordings and the procedural fallback. No extra mixer voice.
    float pressure=0.f;
    if((cue==Cue::Heavy || cue==Cue::Explosion || cue==Cue::Collapse) && frame<rate/2) {
        const float u=float(frame)/rate;
        pressure=.34f*std::sin(283.f*u+10.f*(1.f-std::exp(-18.f*u)))*
                 std::min(1.f,u*125.f)*std::exp(-7.f*u)*(1.f-2.f*u);
    }
    if(cue!=Cue::Count) {
        const auto& clip=recordings.effects[unsigned(cue)];
        if(!clip.empty()) {
            const float at=float(frame)*(.5f*pitch);
            const auto index=unsigned(at);
            const float fade=std::min(1.f,float(length-frame)/96.f);
            ++frame;
            if(index>=clip.size()) return 0.f;
            const auto next=index+1<clip.size()?index+1:index;
            return (std::lerp(float(clip[index]),float(clip[next]),at-index)/32768.f+pressure)*fade;
        }
    }
    const float t = float(frame) * pitch / float(rate);
    seed = 1664525u * seed + 1013904223u;
    const float noise = float(seed >> 8) * (2.f / 16777216.f) - 1.f;
    low += .037f * (noise - low);
    const float rise = std::min(1.f, float(frame) / 35.f);
    const float tail = std::min(1.f, float(length - frame) / 320.f);
    ++frame;
    using std::sin;
    using std::exp;
    const float click = (.6f * noise + sin(4800*t)) * exp(-160*t);
    float s{};
    const auto pulse=[](float phase,float sharpness) {
        return 1.f/(1.f+sharpness*(1-std::cos(phase)));
    };
    switch (cue) {
    case Cue::Rocket:
        s=noise*exp(-48*t)+(3.3f*low+.14f*noise+.29f*sin(t*(2400-1150*t)+6*low))*
          (1-exp(-68*t))*exp(-5.4f*t);
        break;
    case Cue::Heavy:
        // Muzzle crack, pressure wave and the slower breech return.
        s=(noise*1.6f+sin(1700*t))*exp(-74*t)+(.91f*sin(252*t+4.4f*sin(35*t))+5.1f*low)*exp(-5*t);
        s+=.46f*sin(t*(650.f/(1+8*t)))*exp(-10*t);
        if(t>.143f) {
            const float dt=t-.143f;
            s+=(low*2.f+.065f*noise)*exp(-5*dt)+(.26f*sin(dt*2900)+.34f*noise)*exp(-42*dt);
        }
        break;
    case Cue::Collapse:
        s=(4.8f*low+.73f*sin(213*t+3.1f*sin(71*t)))*exp(-2.2f*t)+noise*exp(-50*t);
        s+=(3.f*low+noise*.19f+sin(1310*t)*.26f)*pulse(55*t+2*sin(39*t),9)*exp(-1.3f*t);
        if(t>.28f)s+=(2.3f*low+.22f*sin(t*162))*exp(-2*(t-.28f));
        break;
    case Cue::Weld:
        s=(.21f*noise+.23f*sin(t*766+4*low)+.91f*noise*pulse(773*t,32))*
          (.64f+.35f*sin(t*41+sin(t*5)))*exp(-3*t);
        break;
    case Cue::Engine: case Cue::Treads: {
        const auto& pcm=cue==Cue::Engine?recordings.engine:recordings.tracks;
        const float rpm=123*t+.19f*sin(t*12);
        s=cue==Cue::Engine ?
            .9f*low+(.22f*sin(2*rpm)+.18f*sin(3*rpm)+.11f*sin(6*rpm))*(.91f+.09f*sin(29*t)):
            .32f*sin(348*t+3*low)+1.85f*low+(.56f*noise+sin(892*t))*pulse(92*t,37);
        if(!pcm.empty()) s=.38f*s+1.24f*fieldSample(pcm,t*(rate/2),offset);
        const float window=sin(3.141593f*frame/length);
        s*=window*window;
        break;
    }
    case Cue::Hydraulic: {
        const float stroke=sin(3.141593f*frame/length);
        s=(.19f*sin(t*(2750.f-1270.f*t))+.24f*noise+1.4f*low)*stroke*stroke;
        if(!recordings.hydraulic.empty())
            s=.4f*s+fieldSample(recordings.hydraulic,t*(rate/2),0)*stroke;
        if(t>.34f) {
            const float dt=t-.34f;
            s+=(1.2f*low+.48f*sin(dt*369)+.18f*noise)*exp(-23*dt);
        }
        break;
    }
    case Cue::Suspension: {
        // Spring compression and a loose metallic link rattling on rebound.
        const float scrape=.14f*sin(t*(3450.f-1740.f*t)+1.3f*sin(131*t))+.25f*noise;
        s=(1.8f*low+.35f*sin(517*t)+scrape)*exp(-27*t)+scrape*exp(-9*t);
        if(t>.108f) {
            const float dt=t-.108f;
            s+=(.34f*sin(dt*1610)+.23f*sin(dt*2751)+.33f*noise)*exp(-31*dt);
        }
        break;
    }
    case Cue::Rotor:
        s=(2.66f*low+.25f*sin(646*t+sin(25*t))+.15f*sin(3550*t+2*sin(6*t)))*
          (.63f+.37f*sin(161*t))*std::sin(3.141593f*frame/length);
        break;
    case Cue::Ore:
        s=(.31f*noise+2.3f*low)*exp(-4.75f*t)+
          (.33f*sin(15200*t)+.18f*sin(21324*t)+.34f*noise)*pulse(69*t+3*sin(24*t),9.f)*exp(-4*t);
        break;
    case Cue::Discharge: {
        const float arc=sin(780*t+6*sin(1930*t+low*8));
        const float crackle=pulse(98*t+low*7,4.f);
        s=(noise*.65f+sin(3200*t/(1+12*t)))*exp(-23*t)
          +(.5f*arc+.43f*noise)*(.23f+crackle)*exp(-5*t)+2.4f*low*exp(-10*t);
        break;
    }
    case Cue::Slag: {
        const float bubble=pulse(43*t+3*sin(24*t),19.f);
        s=(noise+sin(360*t+6*sin(22*t)))*exp(-9*t)+3.6f*low*exp(-2.2f*t)
          +(noise*(.13f+.45f*bubble)+.3f*sin(930*t+9*sin(70*t))*bubble)*exp(-1.3f*t);
        break;
    }
    case Cue::Sonic: {
        // Audible harmonics of the transducer, followed by a bass impulse
        // and three damped beats. Keep all components inside the audio band.
        const float u=std::max(0.f,t-sonicCharge);
        const float charge=std::min(t/sonicCharge,1.f);
        s=.23f*charge*charge*sin(t*(2100.f+8900.f*t))*exp(-42.f*u);
        if(u>0) {
            const float phase=425.f*u+12.f*(1.f-exp(-45.f*u));
            const float beats=.65f+.35f*cos(74.f*u);
            s+=(.9f*sin(phase)+.45f*sin(phase*2.045f)+2.f*low)*beats*exp(-4.9f*u)
              +(.27f*noise+.28f*sin(phase*6))*exp(-22.f*u);
        }
        break;
    }
    case Cue::Flyby: {
        const float u=float(frame)/length;
        const float envelope=sin(3.141593f*u);
        // A short pitch drop and a broadband slipstream at closest approach.
        s=(.23f*sin(t*(7200.f-5100.f*t)+.48f*low)+.24f*noise+2.7f*low)*envelope*envelope;
        break;
    }
    case Cue::Rain: {
        // A broad wash under individual splashes. A droplet's pitch rises
        // briefly as its air pocket shrinks. Each overlapping voice gets
        // its own seed and stereo position, so showers do not repeat.
        rainBand+=.33f*(noise-rainBand);
        if((seed>>20)<3 && drop<.015f) {
            drop=.09f+.25f*float((seed>>9)&255)/255.f;
            frequency=(.085f+.29f*float(seed&511)/511.f)*pitch;
            phase=0;
        }
        float tap=0;
        if(drop>.0001f) {
            phase+=frequency;
            frequency*=1.00027f;
            tap=drop*(.45f*sin(phase)+rainBand);
            drop*=.993f;
        }
        const float window=sin(3.141593f*frame/length);
        s=(.37f*low+.24f*rainBand+.023f*noise+tap)*window*window;
        break;
    }
    case Cue::Surf: case Cue::Wind: case Cue::Hangar: {
        const float swell=std::sin(3.141593f*frame/length);
        s=cue==Cue::Surf?(1.1f*low+.072f*noise)*(.71f+.26f*sin(4*t+low)):
          cue==Cue::Wind?(.86f*low+.034f*noise+.038f*sin(1940*t+36*sin(t)))*(.69f+.21f*sin(3*t)):
          (.52f*low+.092f*sin(266*t+sin(t*1.4f))+.047f*sin(534*t))*(.84f+.12f*sin(t*7.f));
        s*=swell*swell;
        break;
    }
    case Cue::Debit: s=click+(.42f*sin(3920*t/(1+5*t))+.86f*low)*exp(-16*t);break;
    case Cue::Warning: s=.46f*sin(3892*t+2.2f*sin(89*t))*pulse(29*t,2)*exp(-2.8f*t);break;
    case Cue::Deploy: s=(1.68f*low+.53f*sin(1220*t+6*sin(35*t)))*exp(-7*t)+.27f*sin(4150*t)*exp(-10*t);break;
    case Cue::Count:break;
    case Cue::Select:   s = click + .52f*sin(7900*t)*exp(-59*t); break;
    case Cue::Order:    s = click + .6f*sin(t*(4700+13300*t))*exp(-31*t); break;
    case Cue::Invalid:  s = (.12f*noise + .72f*sin(1280*t + 1.5f*sin(227*t)))*exp(-14*t); break;
    case Cue::Queue:    s = click + (3*low + .53f*sin(1700*t))*exp(-40*t); break;
    case Cue::Ready:    s = click + (.62f*sin(8100*t/(1+3*t)) + .15f*noise)*exp(-13*t); break;
    case Cue::Gun:
        s = (4*low + .94f*sin(380*t+5*sin(58*t)))*exp(-22*t) + noise*exp(-67*t);
        if(t>.036f) s+=(.19f*sin(6210*t)+.26f*noise)*exp(-85*(t-.036f));
        break;
    case Cue::Laser:
        s = (.95f*sin(7500*t/(1+5*t)+2*sin(810*t)) + .12f*noise)*exp(-18*t);
        break;
    case Cue::Shell:
        s = (5.8f*low + .68f*sin(285*t+6*sin(49*t)))*exp(-6*t) + noise*exp(-25*t);
        s+=.42f*sin(900*t/(1+11*t))*exp(-14*t);
        if(t>.095f) s+=(.32f*sin(2260*t)+.22f*noise+low)*exp(-48*(t-.095f));
        break;
    case Cue::Flame:
        s = (4.2f*low + .22f*noise + .13f*sin(322*t+11*sin(23*t))) *
            (1-exp(-85*t))*exp(-5.3f*t)*(1.f+.17f*sin(83*t));
        break;
    case Cue::Explosion:
        s = (5.1f*low + .68f*sin(235*t+2*sin(83*t)))*exp(-3.3f*t) + noise*exp(-26*t);
        break;
    case Cue::Captured:
        s = click + (.48f*sin(t*(1650+7200*t) + .75f*sin(316*t)) + low)*exp(-9*t);
        break;
    case Cue::Victory:
        s = (4*low + .62f*sin(463*t/(1+2*t)))*exp(-7*t)
            + (.39f*sin(t*(1250+4880*t)) + .14f*noise)*t*15*exp(-8*t);
        break;
    case Cue::Defeat:
        s = (3.2f*low + .62f*sin(1760*t/(1+2*t) + 1.2f*sin(125*t)))*exp(-3.4f*t);
        break;
    }
    return (s+pressure) * rise * tail;
}

static int priority(Cue cue) {
    if (cue==Cue::Victory || cue==Cue::Defeat) return 3;
    if (cue==Cue::Captured || cue==Cue::Warning) return 2;
    if ((cue>=Cue::Surf && cue<=Cue::Hangar) || cue==Cue::Rain) return -2;
    if ((cue>=Cue::Weld && cue<=Cue::Ore) || cue>=Cue::Engine) return -1;
    if (cue>=Cue::Rocket && cue<=Cue::Collapse) return 0;
    return cue>=Cue::Gun && cue<=Cue::Explosion ? 0 : 1;
}

bool Mixer::play(Cue cue,float pan,float volume,std::uint64_t now,Reflection reflection,std::optional<float> endPan) {
    const unsigned i=unsigned(cue);
    if (i>=std::size(profiles) || !std::isfinite(pan) || !(volume>0) ||
        muted || now<retryAfter) return false;
    // The client has already applied fog and distance. Observe the volley
    // before effects volume, voice limits and duplicate suppression.
    if(!onTitle && music && master) score.hear(cue,volume);
    if(now<nextTime[i]) return false;
    Voice* slot=nullptr;
    for (auto& v:voices) {
        if (v.frame>=v.length) { slot=&v; break; }
        // Keep long explosions from masking control and objective cues.
        if (priority(v.cue)>=priority(cue)) continue;
        if (!slot || priority(v.cue)<priority(slot->cue) ||
            (priority(v.cue)==priority(slot->cue) && v.length-v.frame<slot->length-slot->frame))
            slot=&v;
    }
    if (!slot) return false;
    const auto& p=profiles[i];
    pan=std::clamp(pan,-1.f,1.f);
    const float gain=p.level*std::min(volume,1.f);
    if(master==0 || (priority(cue)==-2?ambience:priority(cue)<=0?effects:ui)==0) return false;
    random=1664525u*random+1013904223u;
    const float pitch=priority(cue)<=0 ? .93f+.14f*float(random>>16)/65535.f : 1.f;
    *slot={cue,gain*std::sqrt(1-pan),gain*std::sqrt(1+pan),pitch,0,0,unsigned(rate*p.seconds),random};
    const auto& clip=recordings.effects[i];
    if(!clip.empty()) slot->length=unsigned(std::ceil(2.f*float(clip.size())/pitch));
    slot->offset=random>>8;
    if(endPan && std::isfinite(*endPan) && slot->length) {
        const float end=std::clamp(*endPan,-1.f,1.f);
        slot->leftStep=(gain*std::sqrt(1-end)-slot->left)/slot->length;
        slot->rightStep=(gain*std::sqrt(1+end)-slot->right)/slot->length;
    }
    if(reflection.gain>0 && std::isfinite(reflection.pan) && std::isfinite(reflection.delay)) {
        const float side=std::clamp(reflection.pan,-1.f,1.f);
        const float level=gain*std::min(.4f,reflection.gain);
        slot->delay=unsigned(std::clamp(reflection.delay,.012f,.23f)*rate);
        slot->echoLeft=level*std::sqrt(1-side);
        slot->echoRight=level*std::sqrt(1+side);
    }
    nextTime[i]=now+p.gapMs;
    return true;
}

RadioBank RadioBank::read(std::istream& file) {
    // TCR1, rate, count, one length in samples per line, then mono s16le.
    static_assert(std::endian::native==std::endian::little);
    constexpr unsigned count=unsigned(Line::Count);
    const std::streamoff bytes=file.seekg(0,std::ios::end).tellg();
    if(bytes<=12 || bytes>64*1024*1024 || bytes%2) return {};
    file.seekg(0);
    char magic[4];
    std::array<std::uint32_t,2+count> header{};
    if(!file.read(magic,4) || std::string_view(magic,4)!="TCR1" ||
       !file.read(reinterpret_cast<char*>(header.data()),8) || header[0]!=rate/2) return {};
    const unsigned lines=header[1];
    if(lines!=count && lines!=unsigned(Line::CrewStandBy)) return {};
    const unsigned headerSize=12+4*lines;
    if(bytes<=headerSize || !file.read(reinterpret_cast<char*>(header.data()+2),4*lines)) return {};
    const auto samples=unsigned((bytes-headerSize)/2);
    RadioBank result;
    result.offsets.fill(samples);
    result.offsets[0]=0;
    for(unsigned i=0;i<lines;++i) {
        const auto n=header[i+2];
        if(!n || n>samples-result.offsets[i]) return {};
        result.offsets[i+1]=result.offsets[i]+n;
    }
    if(result.offsets[lines]!=samples) return {};
    result.pcm.resize(samples);
    if(!file.read(reinterpret_cast<char*>(result.pcm.data()),bytes-headerSize)) return {};
    return result;
}

static constexpr unsigned radioGap=rate/10;
namespace {
constexpr unsigned readingTime=2500;
constexpr bool constructionReport(Line line) {return line>=Line::BuildHQ && line<=Line::BuildMany;}
constexpr bool alertReport(Line line) {return line>=Line::GridLow && line<=Line::MissionLoss;}
constexpr bool supersedesAlert(Line next,Line queued) {
    if(next<=Line::GridUp) return true;
    if(queued<=Line::GridUp) return false;
    return next<=Line::BaseHit || queued!=Line::BaseHit;
}
} // namespace

Line RadioCaptions::visible(std::uint64_t now) const {
    if(now<until) return current;
    return now<until+readingTime?building:Line::Count;
}

void RadioCaptions::show(Line line,std::uint64_t now,unsigned clipMs) {
    if(subtitleKey(line).empty()) return;
    // Spoken lines follow the mixer's actual start order. In silent play an
    // urgent report can precede one combined construction update.
    if(!clipMs && now<until && alertReport(current)) {
        if(constructionReport(line)) building=combineBuilds(building,line);
        if(!alertReport(line) || !supersedesAlert(line,current)) return;
    } else {
        const Line previous=visible(now);
        building=Line::Count;
        if(!clipMs && constructionReport(previous)) {
            if(alertReport(line)) building=previous;
            else if(constructionReport(line)) line=combineBuilds(previous,line);
        }
    }
    current=line;
    until=now+std::max(readingTime,clipMs);
}

void Mixer::startLine(Line line,std::uint64_t now) {
    radio.current=line;
    const auto id=unsigned(line);
    const auto samples=bank.offsets[id+1]-bank.offsets[id];
    captions.show(line,now,(samples+23)/24); // Mono clips at 24 kHz.
}

void Mixer::silenceRadio(std::uint64_t now) {
    if(onTitle) captions={};
    else {
        captions.show(radio.alert,now);
        captions.show(radio.construction,now);
    }
    radio={};
}

bool Mixer::say(Line line,bool order,std::uint64_t now) {
    const auto available=[&](Line clip) {
        const auto id=unsigned(clip);
        return id<unsigned(Line::Count) && bank.offsets[id]<bank.offsets[id+1] && bank.offsets[id+1]<=bank.pcm.size();
    };
    if(onTitle) return false;
    if(muted || !master || !speech || now<retryAfter || !available(line)) {
        captions.show(line,now);
        return false;
    }
    if(radio.current==Line::Count && !radio.gap) {
        startLine(line,now);
        return true;
    }
    // Reserve two bounded slots for the command post. A grid transition
    // supersedes stale grid news. Don't interrupt the speaker mid-word.
    if(line>=Line::BuildHQ && line<=Line::MissionLoss) {
        radio.pending=Line::Count;
        if(line<=Line::BuildMany) {
            const auto group=combineBuilds(radio.construction,line);
            radio.construction=available(group)?group:line;
        } else if(supersedesAlert(line,radio.alert)) {
            radio.alert=line;
        } else return false;
        return true;
    }
    // Only the latest explicit command may follow, within 1.25 seconds.
    if(!order || radio.alert!=Line::Count || radio.construction!=Line::Count) return false;
    radio.pending=Line::Count;
    if(radio.current==line) return false;
    if(radio.current!=Line::Count) {
        const auto id=unsigned(radio.current);
        const auto remaining=2*(bank.offsets[id+1]-bank.offsets[id])-radio.frame;
        if(remaining+radioGap>rate*5/4) return false;
    }
    radio.pending=line;
    return true;
}

bool Mixer::mixRadio(float* stereo,unsigned frames) {
    if(muted || onTitle || !master || !speech) {
        if(radio.current!=Line::Count || radio.gap) silenceRadio(nowMs());
        return false;
    }
    bool active=radio.pending!=Line::Count || radio.alert!=Line::Count || radio.construction!=Line::Count;
    for(unsigned i=0;i<frames;++i) {
        float sample=0;
        if(radio.current!=Line::Count) {
            active=true;
            const auto id=unsigned(radio.current);
            const auto at=bank.offsets[id]+radio.frame/2;
            const auto end=bank.offsets[id+1];
            // Interpolate 24 kHz to 48 kHz without reading across a boundary.
            sample=bank.pcm[at];
            if((radio.frame&1) && at+1<end) sample=.5f*(sample+bank.pcm[at+1]);
            const auto length=2*(end-bank.offsets[id]);
            if(length>rate/10) {
                // A short squelch at push-to-talk edges over a much quieter
                // radio bed. Leave speech colour and silent channel gaps intact.
                radio.seed=1664525u*radio.seed+1013904223u;
                const float noise=float(radio.seed>>8)*(2.f/16777216.f)-1.f;
                radio.hiss+=.51f*(noise-radio.hiss);
                const auto edge=std::min(radio.frame,length-1-radio.frame);
                const float burst=std::max(0.f,1.f-edge/(rate*.037f));
                sample+=radio.hiss*(46.f+435.f*burst*burst)*std::min(1.f,edge/65.f);
            }
            if(++radio.frame==length) {
                radio.current=Line::Count;
                radio.frame=0;
                radio.gap=radioGap;
            }
            radio.duck=std::min(1.f,radio.duck+80.f/rate);
        } else {
            if(radio.gap && !--radio.gap) {
                auto& next=radio.alert!=Line::Count ? radio.alert :
                           radio.construction!=Line::Count ? radio.construction : radio.pending;
                if(next!=Line::Count) startLine(std::exchange(next,Line::Count),nowMs());
            }
            if(!radio.duck) {
                if(radio.current==Line::Count && !radio.gap) break;
                continue;
            }
            radio.duck=std::max(0.f,radio.duck-6.f/rate);
        }
        const float bed=1.f-.35f*speech*radio.duck;
        const float center=sample*(speech*master/32768.f);
        stereo[2*i]=stereo[2*i]*bed+center;
        stereo[2*i+1]=stereo[2*i+1]*bed+center;
    }
    return active;
}

void Mixer::clearEchoes() {
    if(echoFrames) std::fill(echoes.begin(),echoes.end(),std::array<float,2>{});
    echoFrames=0;
}

bool Mixer::mixEffects(float* stereo,unsigned frames) {
    if(!master || !effects) clearEchoes();
    bool active=false;
    for (auto& v:voices) {
        if (v.frame>=v.length) continue;
        const int pr=priority(v.cue);
        const float gain=master*(pr==-2?ambience:pr<=0?effects:ui);
        if(!gain) { v.frame=v.length; continue; }
        active=true;
        for (unsigned i=0;i<frames && v.frame<v.length;++i) {
            const float s=v.sample(recordings);
            stereo[2*i]+=s*v.left*gain;
            stereo[2*i+1]+=s*v.right*gain;
            v.left+=v.leftStep;
            v.right+=v.rightStep;
            if(v.delay) {
                // A dull wall return followed by a quieter, diffuse bounce.
                // The two taps live in one fixed ring, never in new voices.
                constexpr unsigned second=2417;
                const auto when=i+v.delay;
                v.filtered+=.32f*(s-v.filtered);
                auto& early=echoes[(cursor+when)%ringSize];
                auto& late=echoes[(cursor+when+second)%ringSize];
                early[0]+=v.filtered*v.echoLeft;
                early[1]+=v.filtered*v.echoRight;
                late[0]+=v.filtered*v.echoRight*.36f;
                late[1]+=v.filtered*v.echoLeft*.36f;
                echoFrames=std::max(echoFrames,when+second+1);
            }
        }
    }
    if(echoFrames) {
        active=true;
        const unsigned n=std::min(frames,echoFrames);
        const float gain=master*effects;
        for(unsigned i=0;i<n;++i) {
            auto& tap=echoes[(cursor+i)%ringSize];
            stereo[2*i]+=tap[0]*gain;
            stereo[2*i+1]+=tap[1]*gain;
            tap={};
        }
        cursor=(cursor+n)%ringSize;
        echoFrames-=n;
    }
    return active;
}

unsigned Playlist::mix(float* stereo,unsigned frames,bool playing,float gain,Blend blend) {
    if(!gain) fade=0;
    if(!gain || tracks.empty() || (!playing && !fade)) return 0;
    const float step=(playing?1.f:-1.f)/rate;
    const auto level=[&] {
        float scale=fade*gain/32768.f;
        if(blend.length) {
            const float t=float(blend.elapsed++)/blend.length;
            // Square root of smoothstep gives complementary power with
            // gentle edges. Use the same envelope in reverse on the way out.
            const float x=blend.incoming?t:1-t;
            scale*=x*std::sqrt(3-2*x);
        }
        return scale;
    };
    // At 24 kHz stereo each 48 kHz output frame advances by one source
    // sample. Interpolate each channel separately, holding the last frame.
    const unsigned stride=format==FullRate?2:1;
    const auto read=[stride](const Samples& pcm,unsigned pos,unsigned ch) {
        if(stride==2) return float(pcm[2*pos+ch]);
        const unsigned at=(pos&~1u)+ch;
        const float first=pcm[at];
        return (pos&1) && at+2<pcm.size() ? .5f*(first+pcm[at+2]) : first;
    };
    for(unsigned i=0;i<frames;) {
        const auto next=(index+1)%tracks.size();
        const auto& a=tracks[index];
        const auto& b=tracks[next];
        const unsigned duration=unsigned(a.size())/stride;
        const unsigned overlap=std::min({rate*3,duration/4,unsigned(b.size())/stride/4});
        const unsigned start=duration-overlap;
        const unsigned end=std::min(duration,frame+(frames-i));
        // A normal block never enters the equal-power crossfade.
        while(frame<std::min(start,end)) {
            fade=std::clamp(fade+step,0.f,1.f);
            if(!fade) return i;
            const float scale=level();
            for(unsigned ch=0;ch<2;++ch) stereo[2*i+ch]+=read(a,frame,ch)*scale;
            ++frame;
            ++i;
        }
        while(frame<end) {
            fade=std::clamp(fade+step,0.f,1.f);
            if(!fade) return i;
            const unsigned offset=frame-start;
            const float t=float(offset)/overlap;
            const float in=std::sqrt(t),out=std::sqrt(1-t);
            const float scale=level();
            for(unsigned ch=0;ch<2;++ch) {
                const float s=out*read(a,frame,ch)+in*read(b,offset,ch);
                stereo[2*i+ch]+=s*scale;
            }
            ++frame;
            ++i;
        }
        if(frame==duration) {
            index=next;
            frame=overlap;
        }
    }
    return frames;
}

bool MissionScore::empty() const {
    return std::all_of(tracks.begin(),tracks.end(),[](const Playlist& p){return p.tracks.empty();});
}

MissionScore::Level MissionScore::available(Level wanted) const {
    if(!tracks[wanted].tracks.empty()) return wanted;
    if(!tracks[Skirmish].tracks.empty()) return Skirmish;
    return tracks[Calm].tracks.empty()?Battle:Calm;
}

void MissionScore::reset() {
    level=Calm;
    energy=pressure=0;
    elapsed=quiet=0;
    // A restart in the field can still have music playing. Let that
    // transition finish before fading back to the quiet track.
    if(!tracks[current].fade) {
        current=next=available(Calm);
        blend={};
    }
}

void MissionScore::silence() {
    for(auto& song:tracks) song.fade=0;
}

void MissionScore::hear(Cue cue,float volume) {
    float weight;
    switch(cue) {
        case Cue::Slag: case Cue::Discharge: case Cue::Sonic: weight=.85f; break;
        case Cue::Flyby: weight=.28f; break;
        case Cue::Gun: case Cue::Laser: case Cue::Flame: weight=.4f; break;
        case Cue::Shell: case Cue::Rocket: weight=.65f; break;
        case Cue::Heavy: case Cue::Explosion: case Cue::Collapse: weight=1; break;
        default: return;
    }
    // Cap one short window so a single massive volley cannot switch tracks.
    const float nearGain=std::clamp((volume-.18f)/.7f,0.f,1.f);
    energy=std::min(1.f,energy+weight*nearGain);
}

void MissionScore::update() {
    // Four observations per second on the audio clock, independent of
    // rendering cadence and simulation speed. Release needs three quiet
    // seconds below the lower threshold for each step down.
    pressure+=.2f*(energy-pressure);
    energy=0;
    if(level==Calm && pressure>=.25f) level=Skirmish;
    else if(level==Skirmish && pressure>=.65f) level=Battle;
    else if(level!=Calm && pressure<(level==Battle?.38f:.1f)) {
        if(++quiet<12) return;
        level=level==Battle?Skirmish:Calm;
    }
    quiet=0;
}

bool MissionScore::mix(float* stereo,unsigned frames,bool playing,float gain) {
    if(!gain) silence();
    if(!gain || empty() || (!playing && !tracks[current].fade)) return false;
    constexpr unsigned window=rate/4;
    while(frames) {
        if(!blend.length && playing) {
            next=available(level);
            if(!tracks[current].fade) current=next;
            if(next!=current) {
                tracks[next].fade=tracks[current].fade;
                blend={0,next>current?2*rate:4*rate};
            }
        }
        unsigned n=playing?std::min(frames,window-elapsed):frames;
        if(blend.length) n=std::min(n,blend.length-blend.elapsed);
        const auto advanced=tracks[current].mix(stereo,n,playing,gain,blend);
        if(blend.length) {
            tracks[next].mix(stereo,n,playing,gain,{blend.elapsed,blend.length,true});
            blend.elapsed+=advanced;
            if(blend.elapsed==blend.length) {
                current=next;
                blend={};
            }
        }
        if(!playing && !tracks[current].fade) break;
        if(playing && (elapsed+=n)==window) {
            elapsed=0;
            update();
        }
        stereo+=2*n;
        frames-=n;
    }
    return true;
}

bool Mixer::musicActive() const {
    return !muted && master && music && (onTitle?!title.tracks.empty():!score.empty());
}

bool Mixer::mix(float* stereo,unsigned frames) {
    std::fill_n(stereo,2*frames,0.f);
    bool active=false;
    // Bound a block plus the longest two-tap delay to the return ring.
    constexpr unsigned block=2048;
    static_assert(block+unsigned(rate*.23f)+2417<ringSize);
    for(unsigned i=0;i<frames;i+=block)
        if(mixEffects(stereo+2*i,std::min(block,frames-i))) active=true;
    // Both music buses keep their playheads across menu visits.
    const float musicGain=muted?0.f:master*music;
    if(title.mix(stereo,frames,onTitle,musicGain)) active=true;
    if(score.mix(stereo,frames,!onTitle,.65f*musicGain)) active=true;
    if(mixRadio(stereo,frames)) active=true;
    if(active && frames) {
        constexpr float ceiling=30000.f/32768.f;
#ifdef __APPLE__
        const int n=int(2*frames);
        vvtanhf(stereo,stereo,&n);
        for(unsigned i=0;i<2*frames;++i) stereo[i]*=ceiling;
#else
        for(unsigned i=0;i<2*frames;++i) stereo[i]=ceiling*std::tanh(stereo[i]);
#endif
    }
    return active;
}

void Mixer::disconnect(std::uint64_t now) {
    voices={};
    silenceRadio(now);
    clearEchoes();
    nextTime={};
    retryAfter=now+1000;
}

void Mixer::mute(bool value) {
    muted=value;
    if (value) { voices={}; silenceRadio(nowMs()); clearEchoes(); title.fade=0; score.silence(); }
}
} // namespace sound

#ifdef __APPLE__
struct Audio::Impl {
    std::mutex mutex;
    sound::Mixer mixer;
    bool silentBenchmark=false;
    std::uint64_t measuredFrames{};
    AudioQueueRef queue{};
    static constexpr unsigned frames=512, buffers=3;
    // Shared with the callback under the mutex. After a second of silence the
    // callback keeps its buffers here instead of mixing zeros until the exit.
    std::array<AudioQueueBufferRef,buffers> parked{};
    unsigned idle{}, quiet{};
    bool lost{};

    ~Impl() { close(); }
    void close() {
        // Disposal waits for a running callback, so the mutex must be free.
        if(queue) AudioQueueDispose(queue,true);
        queue=nullptr;
        idle=quiet=0;
        lost=false;
    }
    static void fill(void* context,AudioQueueRef output,AudioQueueBufferRef buffer) {
        auto& self=*static_cast<Impl*>(context);
        // The game thread can wake parked buffers alongside the callback.
        // Submit under the same lock so audio reaches the queue in mix order.
        std::lock_guard lock(self.mutex);
        const bool active=self.mixer.mix(static_cast<float*>(buffer->mAudioData),frames);
        if(self.silentBenchmark) {
            if(active) self.measuredFrames+=frames;
            std::fill_n(static_cast<float*>(buffer->mAudioData),2*frames,0.f);
        }
        self.quiet=active?0:self.quiet+1;
        if(self.quiet>sound::rate/frames && self.idle<buffers) {
            self.parked[self.idle++]=buffer;
            return;
        }
        buffer->mAudioDataByteSize=frames*8;
        if(AudioQueueEnqueueBuffer(output,buffer,0,nullptr)) {
            // The output device went away. The next cue opens a new queue.
            self.lost=true;
            self.mixer.disconnect(sound::nowMs());
        }
    }
    void abortOutput() {
        close();
        std::lock_guard lock(mutex);
        mixer.disconnect(sound::nowMs());
    }
    // Called on the game thread. Silent captures and tests never open a device.
    void startOutput() {
        std::unique_lock lock(mutex);
        const auto waiting=parked;
        const auto count=std::exchange(idle,0u);
        const bool reopen=lost;
        quiet=0;
        lock.unlock();
        if(reopen) close();
        if(queue) {
            for(unsigned i=0;i<count;++i) fill(this,queue,waiting[i]);
            return;
        }
        AudioStreamBasicDescription fmt{sound::rate,kAudioFormatLinearPCM,kAudioFormatFlagsNativeFloatPacked,
                                        8,1,8,2,32,0};
        if(AudioQueueNewOutput(&fmt,fill,this,nullptr,nullptr,0,&queue)) {
            abortOutput();
            return;
        }
        for(unsigned i=0;i<buffers;++i) {
            AudioQueueBufferRef buffer{};
            if(AudioQueueAllocateBuffer(queue,frames*8,&buffer)) {
                abortOutput();
                return;
            }
            fill(this,queue,buffer);
        }
        if(AudioQueueStart(queue,nullptr)) abortOutput();
    }
};
#else
namespace {
using Microsoft::WRL::ComPtr;
struct CloseEvent {
    void operator()(HANDLE h) const { CloseHandle(h); }
};
using Event=std::unique_ptr<void,CloseEvent>;

// The audio service owns the buffers. Losing an endpoint cannot strand
// application-owned wave headers in a driver or require a cleanup thread.
struct Stream {
    Event ready{CreateEventW(nullptr,FALSE,FALSE,nullptr)};
    ComPtr<IAudioClient> client;
    ComPtr<IAudioRenderClient> output;
    UINT32 capacity{};

    bool open() {
        ComPtr<IMMDeviceEnumerator> enumerator;
        ComPtr<IMMDevice> device;
        if (!ready || FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,
                                               IID_PPV_ARGS(enumerator.GetAddressOf()))) ||
            FAILED(enumerator->GetDefaultAudioEndpoint(eRender,eConsole,device.GetAddressOf())) ||
            FAILED(device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,
                                    reinterpret_cast<void**>(client.GetAddressOf())))) return false;
        // The mixer always produces 48 kHz stereo. Shared-mode conversion
        // handles e.g. 44.1 kHz headsets and multichannel output endpoints.
        WAVEFORMATEX fmt{WAVE_FORMAT_IEEE_FLOAT,2,sound::rate,sound::rate*8,8,32,0};
        constexpr DWORD flags=AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
                              AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
        return SUCCEEDED(client->Initialize(AUDCLNT_SHAREMODE_SHARED,flags,0,0,&fmt,nullptr)) &&
               SUCCEEDED(client->SetEventHandle(ready.get())) &&
               SUCCEEDED(client->GetBufferSize(&capacity)) && capacity &&
               SUCCEEDED(client->GetService(IID_PPV_ARGS(output.GetAddressOf())));
    }
};
} // namespace

struct Audio::Impl {
    std::mutex mutex;
    sound::Mixer mixer;
    Event wake{CreateEventW(nullptr,FALSE,FALSE,nullptr)};
    bool silentBenchmark=false;
    std::uint64_t measuredFrames{};
    std::jthread worker;

    void startOutput() { if(wake) SetEvent(wake.get()); }

    Impl() {
        if (!wake) return;
        try {
            worker=std::jthread([this](std::stop_token stop) {
                while (!stop.stop_requested() && WaitForSingleObject(wake.get(),INFINITE)==WAIT_OBJECT_0) {
                    if (stop.stop_requested()) return;
                    {
                        std::lock_guard lock(mutex);
                        if (mixer.muted || GetTickCount64()<mixer.retryAfter) continue;
                    }
                    const bool com=SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
                    const bool ok=com && pump(stop);
                    if (com) CoUninitialize();
                    if (!ok) {
                        std::lock_guard lock(mutex);
                        mixer.disconnect(GetTickCount64());
                    }
                }
            });
        } catch (const std::system_error&) {
            // Sound is optional on machines unable to create the worker.
        }
    }

    ~Impl() {
        if (worker.joinable()) {
            worker.request_stop();
            SetEvent(wake.get());
            worker.join();
        }
    }

    bool pump(const std::stop_token& stop) {
        Stream s;
        if (!s.open()) return false;
        const HANDLE events[]{wake.get(),s.ready.get()};
        bool started=false;
        ULONGLONG lastSound=GetTickCount64();
        while (!stop.stop_requested()) {
            UINT32 padding{};
            if (FAILED(s.client->GetCurrentPadding(&padding)) || padding>s.capacity) return false;
            const auto free=s.capacity-padding;
            if (free) {
                BYTE* data=nullptr;
                if (FAILED(s.output->GetBuffer(free,&data))) return false;
                bool active,quiet;
                {
                    std::lock_guard lock(mutex);
                    active=mixer.mix(reinterpret_cast<float*>(data),free);
                    quiet=silentBenchmark;
                    if(active && quiet) measuredFrames+=free;
                }
                if (FAILED(s.output->ReleaseBuffer(free,active && !quiet?0:AUDCLNT_BUFFERFLAGS_SILENT))) return false;
                if (active) lastSound=GetTickCount64();
                else if (GetTickCount64()-lastSound>1000) break;
            }
            if (!started) {
                if (FAILED(s.client->Start())) return false;
                started=true;
            }
            if (WaitForMultipleObjects(2,events,FALSE,2000)>WAIT_OBJECT_0+1) return false;
        }
        if (started) s.client->Stop();
        return true;
    }
};

#endif

Audio::Audio() : impl_(std::make_unique<Impl>()) {}
Audio::~Audio() = default;

void Audio::play(Cue cue,float pan,float volume,Reflection reflection,std::optional<float> endPan) {
    auto& m=*impl_;
#ifndef __APPLE__
    if(!m.worker.joinable()) return;
#endif
    {
        std::lock_guard lock(m.mutex);
        if(!m.mixer.play(cue,pan,volume,sound::nowMs(),reflection,endPan)) return;
    }
    m.startOutput();
}

void Audio::radioBank(const std::filesystem::path& assets) {
    auto bank=sound::loadRadioFiles(assets);
    std::lock_guard lock(impl_->mutex);
    impl_->mixer.radio={};
    impl_->mixer.captions={};
    std::swap(impl_->mixer.bank,bank);
}

void Audio::say(Line line,bool order) {
    auto& m=*impl_;
    {
        std::lock_guard lock(m.mutex);
#ifndef __APPLE__
        if(!m.worker.joinable()) {
            if(!m.mixer.onTitle) m.mixer.captions.show(line,sound::nowMs());
            return;
        }
#endif
        if(!m.mixer.say(line,order,sound::nowMs())) return;
    }
    m.startOutput();
}

std::string_view Audio::subtitle() const {
    std::lock_guard lock(impl_->mutex);
    return subtitleKey(impl_->mixer.captions.visible(sound::nowMs()));
}

void Audio::clearRadio() {
    std::lock_guard lock(impl_->mutex);
    impl_->mixer.radio={};
    impl_->mixer.captions={};
}

static sound::Samples readPcm(const std::filesystem::path& path,unsigned channels,unsigned samplesLimit) {
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    const std::streamoff bytes=file.tellg();
    if(bytes<=0 || bytes>2*samplesLimit || bytes%(channels*2)) return {};
    sound::Samples samples(static_cast<std::size_t>(bytes)/2);
    file.seekg(0);
    if(!file.read(reinterpret_cast<char*>(samples.data()),bytes)) return {};
    return samples;
}

static void addSong(sound::Playlist& list,const std::filesystem::path& assets,const char* name) {
    // Old developer builds may still have the original PCM tracks.
    const unsigned hz=list.format==sound::Playlist::FullRate?sound::rate:sound::rate/2;
    const auto limit=hz*2*180;
    auto song=sound::loadSoundFile(assets/"music"/name,2,hz,limit,hz*2);
    if(song.empty()) song=readPcm(assets/(std::string(name)+".pcm"),2,limit);
    if(song.size()>=hz*2) list.tracks.push_back(std::move(song));
}

sound::MissionScore sound::MissionScore::read(const std::filesystem::path& assets) {
    MissionScore score;
    addSong(score.tracks[Calm],assets,"mission-2");     // Long Winter
    addSong(score.tracks[Skirmish],assets,"mission-1"); // Switchyard
    auto& battle=score.tracks[Battle];
    addSong(battle,assets,"mission-3"); // Voltage
    // Bring the first downbeat of the original Voltage into the two-second
    // rise. Shorter replacement clips and missing songs need no cue point.
    if(!battle.tracks.empty() && battle.tracks.front().size()==115*rate)
        battle.frame=14*rate;
    return score;
}

void Audio::theme(const std::filesystem::path& assets) {
    // Read and decode outside the audio lock.
    sound::Playlist title(sound::Playlist::FullRate);
    for(auto name:{"title","command"}) addSong(title,assets,name);
    auto score=sound::MissionScore::read(assets);
    constexpr unsigned maxClip=sound::rate/2*4;
    sound::Recordings recordings{readPcm(assets/"engine.pcm",1,maxClip),
                                  readPcm(assets/"tracks.pcm",1,maxClip),
                                  readPcm(assets/"hydraulics.pcm",1,maxClip)};
    sound::loadEffects(assets,recordings);
    std::lock_guard lock(impl_->mutex);
    std::swap(impl_->mixer.title,title);
    std::swap(impl_->mixer.score,score);
    std::swap(impl_->mixer.recordings,recordings);
}

void Audio::startMission() {
    {
        std::lock_guard lock(impl_->mutex);
        impl_->mixer.score.reset();
    }
    menu(false);
}

void Audio::menu(bool show) {
    std::unique_lock lock(impl_->mutex);
    auto& m=impl_->mixer;
    m.onTitle=show;
    if(show) { m.radio={}; m.captions={}; m.clearEchoes(); }
    const bool start=m.musicActive();
    lock.unlock();
    if(start) impl_->startOutput();
}

void Audio::levels(int master,int effects,int ui,int ambience,int music,int voices) {
    const auto level=[](int v){return std::clamp(v,0,100)*.01f;};
    std::unique_lock lock(impl_->mutex);
    auto& m=impl_->mixer;
    m.master=level(master); m.effects=level(effects); m.ui=level(ui); m.ambience=level(ambience); m.music=level(music);
    m.speech=level(voices);
    if(!m.master || !m.speech) m.silenceRadio(sound::nowMs());
    if(!m.master || !m.music) { m.title.fade=0; m.score.silence(); }
    const bool start=m.musicActive();
    lock.unlock();
    if(start) impl_->startOutput();
}
void Audio::startSilentBenchmark() {
    std::lock_guard lock(impl_->mutex);
    impl_->silentBenchmark=true;
    impl_->measuredFrames=0;
}
std::uint64_t Audio::benchmarkAudioFrames() const {
    std::lock_guard lock(impl_->mutex);
    return impl_->measuredFrames;
}
void Audio::mute(bool value) {
    std::unique_lock lock(impl_->mutex);
    impl_->mixer.mute(value);
    const bool start=impl_->mixer.musicActive();
    lock.unlock();
    if(start) impl_->startOutput();
}
} // namespace tc
