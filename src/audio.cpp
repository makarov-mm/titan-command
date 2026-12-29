#include "mixer.hpp"

#ifdef __APPLE__
#include <AudioToolbox/AudioToolbox.h>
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
    { .21f,.14f,55 }, { .9f,.19f,1600 }, { .58f,.16f,170 }
};
static_assert(std::size(profiles) == unsigned(Cue::Count));

// Chassis resonance and filtered noise follow the weapon design of Titan
// Rivals. The command deck uses relay clicks, scanner sweeps and servos.
float Voice::sample() {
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
        s=(noise*1.6f+sin(1700*t))*exp(-74*t)+(.91f*sin(252*t+4.4f*sin(35*t))+5.1f*low)*exp(-5*t);
        if(t>.143f) s+=(low*2.f+.065f*noise)*exp(-5*(t-.143f));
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
    case Cue::Treads:
        s=(.32f*sin(348*t+3*low)+1.85f*low+(.56f*noise+sin(892*t))*pulse(92*t,37))*
          std::sin(3.141593f*frame/length);
        break;
    case Cue::Rotor:
        s=(2.66f*low+.25f*sin(646*t+sin(25*t))+.15f*sin(3550*t+2*sin(6*t)))*
          (.63f+.37f*sin(161*t))*std::sin(3.141593f*frame/length);
        break;
    case Cue::Ore:
        s=(.31f*noise+2.3f*low)*exp(-4.75f*t)+
          (.33f*sin(15200*t)+.18f*sin(21324*t)+.34f*noise)*pulse(69*t+3*sin(24*t),9.f)*exp(-4*t);
        break;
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
        break;
    case Cue::Laser:
        s = (.95f*sin(7500*t/(1+5*t)+2*sin(810*t)) + .12f*noise)*exp(-18*t);
        break;
    case Cue::Shell:
        s = (5.8f*low + .68f*sin(285*t+6*sin(49*t)))*exp(-6*t) + noise*exp(-25*t);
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
    return s * rise * tail;
}

static int priority(Cue cue) {
    if (cue==Cue::Victory || cue==Cue::Defeat) return 3;
    if (cue==Cue::Captured || cue==Cue::Warning) return 2;
    if (cue>=Cue::Surf && cue<=Cue::Hangar) return -2;
    if (cue>=Cue::Weld && cue<=Cue::Ore) return -1;
    if (cue>=Cue::Rocket && cue<=Cue::Collapse) return 0;
    return cue>=Cue::Gun && cue<=Cue::Explosion ? 0 : 1;
}

bool Mixer::play(Cue cue,float pan,float volume,std::uint64_t now) {
    const unsigned i=unsigned(cue);
    if (i>=std::size(profiles) || !std::isfinite(pan) || !(volume>0) ||
        muted || now<retryAfter || now<nextTime[i]) return false;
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
    nextTime[i]=now+p.gapMs;
    return true;
}

RadioBank RadioBank::read(std::istream& file) {
    // TCR1, rate, count, one length in samples per line, then mono s16le.
    static_assert(std::endian::native==std::endian::little);
    constexpr unsigned count=unsigned(Line::Count);
    constexpr unsigned headerSize=12+4*count;
    const std::streamoff bytes=file.seekg(0,std::ios::end).tellg();
    if(bytes<=headerSize || bytes>64*1024*1024 || bytes%2) return {};
    file.seekg(0);
    char magic[4];
    std::array<std::uint32_t,2+count> header{};
    if(!file.read(magic,4) || std::string_view(magic,4)!="TCR1" ||
       !file.read(reinterpret_cast<char*>(header.data()),sizeof(header)) ||
       header[0]!=rate/2 || header[1]!=count) return {};
    const auto samples=unsigned((bytes-headerSize)/2);
    RadioBank result;
    for(unsigned i=0;i<count;++i) {
        const auto n=header[i+2];
        if(!n || n>samples-result.offsets[i]) return {};
        result.offsets[i+1]=result.offsets[i]+n;
    }
    if(result.offsets.back()!=samples) return {};
    result.pcm.resize(samples);
    if(!file.read(reinterpret_cast<char*>(result.pcm.data()),bytes-headerSize)) return {};
    return result;
}

static constexpr unsigned radioGap=rate/10;
bool Mixer::say(Line line,bool order,std::uint64_t now) {
    if(muted || onTitle || !master || !speech || now<retryAfter ||
       unsigned(line)>=unsigned(Line::Count) || bank.pcm.empty()) return false;
    if(radio.current==Line::Count && !radio.gap) {
        radio.current=line;
        return true;
    }
    // Finish the phrase already on air. Only the latest explicit command
    // may follow it, and only if it can start within 1.25 seconds.
    if(!order) return false;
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
        radio={};
        return false;
    }
    bool active=radio.pending!=Line::Count;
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
            if(++radio.frame==2*(end-bank.offsets[id])) {
                radio.current=Line::Count;
                radio.frame=0;
                radio.gap=radioGap;
            }
            radio.duck=std::min(1.f,radio.duck+80.f/rate);
        } else {
            if(radio.gap && !--radio.gap) radio.current=std::exchange(radio.pending,Line::Count);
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

bool Mixer::mix(float* stereo,unsigned frames) {
    std::fill_n(stereo,2*frames,0.f);
    bool active=false;
    for (auto& v:voices) {
        if (v.frame>=v.length) continue;
        const int pr=priority(v.cue);
        const float gain=master*(pr==-2?ambience:pr<=0?effects:ui);
        if(!gain) { v.frame=v.length; continue; }
        active=true;
        for (unsigned i=0;i<frames && v.frame<v.length;++i) {
            const float s=v.sample()*gain;
            stereo[2*i]+=s*v.left;
            stereo[2*i+1]+=s*v.right;
        }
    }
    if(mixRadio(stereo,frames)) active=true;
    // The title loop has a separate stereo bus. Leaving the front end
    // releases it over one second, preserving the playhead for Resume.
    if(muted || master<=0 || music<=0) fade=0;
    else if ((onTitle || fade>0) && track.size()>=2) {
        active=true;
        const float delta=(onTitle?1.f:-1.f)/rate;
        for(unsigned i=0;i<frames;++i) {
            fade=std::clamp(fade+delta,0.f,1.f);
            if(!fade) break;
            const float gain=fade*master*music/32768.f;
            stereo[2*i]+=gain*track[playhead++];
            stereo[2*i+1]+=gain*track[playhead++];
            if(playhead+1>=track.size()) playhead=0;
        }
    }
    if (active)
        for (unsigned i=0;i<2*frames;++i) stereo[i]=(30000.f/32768.f)*std::tanh(stereo[i]);
    return active;
}

void Mixer::disconnect(std::uint64_t now) {
    voices={};
    radio={};
    nextTime={};
    retryAfter=now+1000;
}

void Mixer::mute(bool value) {
    muted=value;
    if (value) { voices={}; radio={}; fade=0; }
}
} // namespace sound

#ifdef __APPLE__
struct Audio::Impl {
    std::mutex mutex;
    sound::Mixer mixer;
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
        {
            std::lock_guard lock(self.mutex);
            const bool active=self.mixer.mix(static_cast<float*>(buffer->mAudioData),frames);
            self.quiet=active?0:self.quiet+1;
            if(self.quiet>sound::rate/frames && self.idle<buffers) {
                self.parked[self.idle++]=buffer;
                return;
            }
        }
        buffer->mAudioDataByteSize=frames*8;
        if(AudioQueueEnqueueBuffer(output,buffer,0,nullptr)) {
            // The output device went away. The next cue opens a new queue.
            std::lock_guard lock(self.mutex);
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
                bool active;
                {
                    std::lock_guard lock(mutex);
                    active=mixer.mix(reinterpret_cast<float*>(data),free);
                }
                if (FAILED(s.output->ReleaseBuffer(free,active?0:AUDCLNT_BUFFERFLAGS_SILENT))) return false;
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

void Audio::play(Cue cue,float pan,float volume) {
    auto& m=*impl_;
#ifndef __APPLE__
    if(!m.worker.joinable()) return;
#endif
    {
        std::lock_guard lock(m.mutex);
        if(!m.mixer.play(cue,pan,volume,sound::nowMs())) return;
    }
    m.startOutput();
}

void Audio::radioBank(const std::filesystem::path& path) {
    std::ifstream file(path,std::ios::binary);
    auto bank=sound::RadioBank::read(file);
    std::lock_guard lock(impl_->mutex);
    impl_->mixer.radio={};
    std::swap(impl_->mixer.bank,bank);
}

void Audio::say(Line line,bool order) {
    auto& m=*impl_;
#ifndef __APPLE__
    if(!m.worker.joinable()) return;
#endif
    {
        std::lock_guard lock(m.mutex);
        if(!m.mixer.say(line,order,sound::nowMs())) return;
    }
    m.startOutput();
}

void Audio::clearRadio() {
    std::lock_guard lock(impl_->mutex);
    impl_->mixer.radio={};
}

void Audio::theme(const std::filesystem::path& path) {
    // Packaged stereo s16le at the native mix rate. A missing optional
    // asset must not prevent the client from starting.
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    const std::streamoff bytes=file.tellg();
    if(bytes<=0 || bytes>64*1024*1024 || bytes%4) return;
    std::vector<std::int16_t> samples(static_cast<std::size_t>(bytes)/2);
    file.seekg(0);
    if(!file.read(reinterpret_cast<char*>(samples.data()),bytes)) return;
    std::lock_guard lock(impl_->mutex);
    impl_->mixer.track.swap(samples);
    impl_->mixer.playhead=0;
}

void Audio::menu(bool show) {
    std::unique_lock lock(impl_->mutex);
    auto& m=impl_->mixer;
    m.onTitle=show;
    if(show) m.radio={};
    const bool start=show && !m.muted && m.master && m.music && !m.track.empty();
    lock.unlock();
    if(start) impl_->startOutput();
}

void Audio::levels(int master,int effects,int ui,int ambience,int music,int voices) {
    const auto level=[](int v){return std::clamp(v,0,100)*.01f;};
    std::unique_lock lock(impl_->mutex);
    auto& m=impl_->mixer;
    m.master=level(master); m.effects=level(effects); m.ui=level(ui); m.ambience=level(ambience); m.music=level(music);
    m.speech=level(voices);
    if(!m.master || !m.speech) m.radio={};
    if(!m.master || !m.music) m.fade=0;
    const bool start=m.onTitle && !m.muted && m.master && m.music;
    lock.unlock();
    if(start) impl_->startOutput();
}
void Audio::mute(bool value) {
    std::unique_lock lock(impl_->mutex);
    impl_->mixer.mute(value);
    const bool start=!value && impl_->mixer.onTitle;
    lock.unlock();
    if(start) impl_->startOutput();
}
} // namespace tc
