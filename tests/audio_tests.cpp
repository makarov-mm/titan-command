#include "mixer.hpp"
#include "sound_files.hpp"
#include "radio.hpp"
#include "i18n.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace {
using namespace tc;
using sound::Mixer;
using sound::MissionScore;

void check(bool valid,const char* why) {
    if (!valid) {
        std::fprintf(stderr,"Audio failure: %s\n",why);
        std::exit(EXIT_FAILURE);
    }
}

void voiceLimit() {
    Mixer mixer;
    std::uint64_t time=0;
    for (size_t i=0;i<mixer.voices.size();++i)
        check(mixer.play(Cue::Explosion,0,1,time+=200),"populate battle channels");
    check(!mixer.play(Cue::Gun,0,1,time),"weapons respect the channel limit");
    for (const auto cue:{Cue::Order,Cue::Select,Cue::Captured,Cue::Victory,Cue::Defeat})
        check(mixer.play(cue,0,1,time),"command or result can displace an explosion");
    check(!mixer.play(Cue::Victory,0,1,time+1),"same-tick duplicate suppression");
    check(std::count_if(mixer.voices.begin(),mixer.voices.end(),[](auto& v){
        return v.cue==Cue::Explosion;
    })==19,"only low priority voices displaced");
    std::array<float,1024> samples{};
    check(mixer.mix(samples.data(),512),"busy stereo mix");
    for (float sample:samples) check(std::isfinite(sample) && std::abs(sample)<=1,"bounded float samples");
}

void channels() {
    {
        Mixer fly;
        check(fly.play(Cue::Flyby,-1.f,1,1,{},1.f),"passing shell");
        const auto n=fly.voices[0].length;
        std::vector<float> signal(2*n);
        check(fly.mix(signal.data(),n),"flyby playback");
        double balance[2]{};
        for(unsigned j=0;j<n;++j)
            balance[j>=n/2]+=std::abs(signal[2*j])-std::abs(signal[2*j+1]);
        check(balance[0]>0 && balance[1]<0,"flyby crosses stereo field");
    }
    std::array<float,1024> samples{};
    for(int i=0;i<int(Cue::Count);++i) {
        Mixer m;
        check(m.play(Cue(i),1,1,0),"cue accepted");
        float peak=0;
        int blocks=0;
        while(m.mix(samples.data(),512)) {
            check(++blocks<500,"finite voice duration");
            for(size_t s=0;s<samples.size();s+=2) {
                check(!samples[s],"right-panned signal");
                const float amplitude=std::abs(samples[s+1]);
                check(std::isfinite(amplitude) && amplitude<=1,"limited signal");
                peak=std::max(peak,amplitude);
            }
        }
        check(peak>.0001f,"audible cue");
    }
    Mixer m;
    m.effects=0;
    check(!m.play(Cue::Rocket,0,1,0) && !m.play(Cue::Ore,0,1,0),"battle volume");
    m.ambience=0;
    check(!m.play(Cue::Surf,0,1,0) && !m.play(Cue::Rain,0,1,0) && m.play(Cue::Order,0,1,0),"ambience independence");
    m.ui=0;
    check(!m.mix(samples.data(),512) && !m.play(Cue::Debit,0,1,0),"UI volume stops ongoing audio");
    m.onTitle=true;
    m.title.tracks={{32767,-32768,4000,2000}};
    check(m.mix(samples.data(),3) && m.title.frame==1 && samples[0]>0 && samples[1]<0 &&
        samples[4]>samples[0],"fading stereo loop wraps");
    m.master=0;
    check(!m.mix(samples.data(),3) && m.title.frame==1,"master volume stops music");
    m.master=1;
    m.music=0;
    check(!m.mix(samples.data(),3),"dedicated music level");
    m.music=1;
    m.mute(true);
    check(!m.mix(samples.data(),3),"mute includes soundtrack");
    m.mute(false);
    for(int i=0;i<100;++i) check(m.mix(samples.data(),512),"title loop");
    check(m.title.fade==1,"full title level");
    for(int bus=0;bus<3;++bus) {
        auto silent=m;
        if(bus==0) silent.mute(true);
        if(bus==1) silent.music=0;
        if(bus==2) silent.master=0;
        silent.onTitle=false;
        silent.mix(samples.data(),512);
        silent.mute(false);
        silent.master=silent.music=1;
        check(!silent.mix(samples.data(),512) && !silent.title.fade,"no stale title audio after silence");
    }
    m.onTitle=false;
    for(int i=0;i<100;++i) m.mix(samples.data(),512);
    check(m.title.fade==0 && !m.mix(samples.data(),512),"match fades out menu loop");
}

void audioBlocks() {
    // A block can start or end inside a crossfade. Splitting it anywhere
    // must produce the same samples and leave the same playback cursor.
    for(auto format:{sound::Playlist::FullRate,sound::Playlist::HalfRate}) {
        sound::Playlist a(format);
        a.fade=1;
        a.tracks={{-32768,32767,5000,-5000,44,55,77,18,3,6,9,12},
                  {800,900,-950,40,360,0,55,33,1,-1,22,44,77,80,10,20}};
        auto b=a;
        std::array<float,514> whole{},piece{};
        a.mix(whole.data(),257,true,.65f);
        for(int i=0;i<257;++i) b.mix(piece.data()+2*i,1,true,.65f);
        check(whole==piece && a.frame==b.frame && a.index==b.index,"crossfade depends on buffer size");
    }
    Mixer m;
    m.onTitle=true;
    m.title.fade=1;
    auto& track=m.title.tracks.emplace_back(2048);
    for(int i=0;i<2048;++i) track[i]=int16_t(i*32-32768);
    std::array<float,1024> out;
    check(m.mix(out.data(),512),"limiter input");
    for(int i=0;i<1024;++i)
        check(std::abs(out[i]-(30000.f/32768.f)*std::tanh(track[i]/32768.f))<1.e-6f,"limiter changed level");
}

void missionMusic() {
    Mixer m;
    constexpr unsigned size=sound::rate;
    m.title.tracks={{1300,1300}};
    m.onTitle=true;
    // Disjoint stereo channels let us recover the power of both songs
    // through the limiter. Use a negative signal for the third song.
    auto& s=m.score;
    auto& calm=s.tracks[MissionScore::Calm];
    auto& skirmish=s.tracks[MissionScore::Skirmish];
    auto& battle=s.tracks[MissionScore::Battle];
    for(auto& song:s.tracks) song.tracks.emplace_back(24*size,std::int16_t{-13000});
    for(unsigned i=0;i<24*size;i+=2) {
        calm.tracks[0][i]=skirmish.tracks[0][i+1]=13000;
        calm.tracks[0][i+1]=skirmish.tracks[0][i]=0;
    }
    std::vector<float> out(2*size);
    check(m.musicActive() && m.mix(out.data(),size) && !calm.frame,"no mission music behind title");
    m.onTitle=false;
    m.title.fade=0;
    check(m.musicActive() && m.mix(out.data(),size) && out[size]>0 && !out[size+1],"mission starts calm");
    m.effects=m.ui=m.ambience=0;
    std::uint64_t time=0;
    auto play=[&](unsigned quarters,Cue cue=Cue::Count,float volume=.88f) {
        for(unsigned i=0;i<quarters;++i) {
            if(cue!=Cue::Count) m.play(cue,0,volume,time);
            check(m.mix(out.data(),size/4),"continuous music");
            time+=250;
        }
    };
    play(4,Cue::Wind);
    play(4,Cue::Order);
    play(8,Cue::Heavy,.1f);
    check(s.pressure==0 && !skirmish.frame,"ignore ambience, interface and distant fire");
    for(int i=0;i<50;++i) m.play(Cue::Explosion,0,1,time);
    play(1);
    check(s.pressure>0 && s.level==MissionScore::Calm,"one volley stays calm");
    play(12);
    play(9,Cue::Gun);
    const auto power=[&](float v) {
        const float gain=std::atanh(v*32768/30000)*32768/(.65f*13000);
        return gain*gain;
    };
    const auto left=power(out[size/2-2]),right=power(out[size/2-1]);
    check(std::abs(left-.5f)<.001f && std::abs(right-.5f)<.001f,"equal-power combat crossfade");
    play(4,Cue::Gun);
    check(s.current==MissionScore::Skirmish && !battle.frame,"sustained fire with effects at zero");
    const auto parked=calm.frame;
    play(12,Cue::Heavy);
    check(s.current==MissionScore::Battle && out[0]<0 && out[1]<0 && calm.frame==parked,
          "intense combat advances only the chosen song");
    play(6);
    check(s.level==MissionScore::Battle && !s.blend.length,"brief lull holds battle music");
    m.mute(true);
    const auto at=battle.frame;
    check(!m.musicActive() && !m.mix(out.data(),size) && at==battle.frame,"mute freezes mission music");
    m.mute(false);
    m.music=0;
    check(!m.mix(out.data(),512) && battle.frame==at,"music preference silences missions");
    m.music=1;
    check(m.mix(out.data(),512) && battle.frame==at+512,"mission resumes");
    m.onTitle=true;
    check(m.mix(out.data(),size) && !battle.fade && m.title.fade==1,"return from match to menu");
    const auto position=battle.frame;
    const auto pressure=s.pressure;
    play(8,Cue::Heavy);
    check(battle.frame==position && s.pressure==pressure && !s.energy,"title freezes mission state");
    m.onTitle=false;
    play(12);
    check(s.next==MissionScore::Skirmish && s.blend.length==4*size,"slower release through skirmish");
    play(32);
    check(s.current==MissionScore::Calm && calm.frame>parked && out[0]>0 && out[1]==0,
          "quiet field returns to the parked song");
    play(18,Cue::Heavy);
    s.reset();
    check(s.level==MissionScore::Calm && !s.pressure && !s.energy,"new battle clears old pressure");
    play(16);
    check(s.current==MissionScore::Calm,"restart fades back to calm");
}

void scoreFallback() {
    std::vector<float> out(2*sound::rate);
    for(unsigned mask=0;mask<8;++mask) {
        Mixer m;
        auto& s=m.score;
        for(unsigned i=0;i<3;++i)
            if(mask&(1u<<i)) s.tracks[i].tracks.emplace_back(sound::rate,std::int16_t{5000});
        check(m.musicActive()==bool(mask),"missing music and device startup");
        for(unsigned i=0;i<3;++i) {
            s.silence();
            s.level=MissionScore::Level(i);
            check(m.mix(out.data(),sound::rate)==bool(mask),"missing mission tracks");
            if(!mask) continue;
            check(out[0]>0 && out.back()>0 && !s.tracks[s.current].tracks.empty(),"fallback never goes silent");
            if(mask&(1u<<i)) check(s.current==s.level,"missing track preserves other intensity assignments");
        }
    }
    MissionScore a;
    for(auto& song:a.tracks) song.tracks={{500,300,-200,20,800,-100,1,-1}};
    a.tracks[0].fade=1;
    a.level=MissionScore::Skirmish;
    auto b=a;
    std::fill(out.begin(),out.end(),0.f);
    std::vector<float> split(out.size());
    a.mix(out.data(),sound::rate,true,1);
    for(unsigned i=0;i<sound::rate;i+=127)
        b.mix(split.data()+2*i,std::min(127u,sound::rate-i),true,1);
    check(out==split && a.blend.elapsed==b.blend.elapsed && a.pressure==b.pressure,
          "combat fades and loop overlaps are independent of device buffer size");
    for(auto& song:a.tracks) song.fade=.125f;
    b=a;
    a.mix(out.data(),sound::rate,false,1);
    for(unsigned i=0;i<sound::rate;i+=127)
        b.mix(split.data()+2*i,std::min(127u,sound::rate-i),false,1);
    check(out==split && a.blend.elapsed==b.blend.elapsed && a.current==b.current,
          "menu fade parks an unfinished transition at its last audible frame");
}

void machineryAndEchoes() {
    std::vector<float> out(sound::rate*2);
    Mixer room;
    check(room.play(Cue::Gun,-1,1,1,{.04f,1,.28f}),"rifle at left, building at right");
    check(room.mix(out.data(),sound::rate),"room sample");
    float reflected=0;
    for(unsigned i=0;i<sound::rate;++i) {
        if(i<1920) check(!out[2*i+1],"reflection cannot arrive before the round trip");
        else reflected=std::max(reflected,std::abs(out[2*i+1]));
    }
    check(reflected>.001f && !room.mix(out.data(),512),"audible return and bounded tail");
    check(room.play(Cue::Heavy,0,1,1000,{.23f,-1,.3f}) && room.mix(out.data(),4096) &&
          room.echoFrames>0,"echo ring has pending returns");
    room.mute(true);
    room.mute(false);
    check(!room.echoFrames && !room.mix(out.data(),512),"mute cancels returns");
    for(auto cue:{Cue::Engine,Cue::Treads,Cue::Hydraulic}) {
        Mixer a,b;
        auto& f=b.recordings;
        f.engine=f.tracks=f.hydraulic={8192,9000,3500,1000};
        check(a.play(cue,0,1,10) && b.play(cue,0,1,10),"machinery buses");
        std::array<float,4096> dry{};
        check(a.mix(dry.data(),2048) && b.mix(out.data(),2048) &&
              !std::equal(dry.begin(),dry.end(),out.begin()),"recording layers over fallback");
        check(b.mix(out.data(),sound::rate) && !b.mix(out.data(),512),"finite mechanical clip");
    }
}

void subtitles() {
    check(hasTranslation("Radio subtitles"),"subtitle option is translatable");
    for(unsigned i=0;i<unsigned(Line::Count);++i) {
        const auto key=subtitleKey(Line(i));
        if(i>=unsigned(Line::BuildHQ) && i<=unsigned(Line::MissionLoss))
            check(!key.empty(),"all command post reports have subtitles");
        if(!key.empty()) check(hasTranslation(key),"localized radio subtitle");
    }
    check(subtitleKey(Line::CrewYes).empty() && subtitleKey(Line::Count).empty(),
          "routine acknowledgements never displace a warning");

    // No audio device or installed clips are needed for a silent local game.
    Audio audio;
    audio.mute(true);
    audio.say(Line::BuildFactory,false);
    check(audio.subtitle()=="Factory ready.","muted construction report");
    audio.say(Line::GridLow,false);
    audio.say(Line::CrewHere);
    check(audio.subtitle()=="Low power","silent grid report survives routine responses");
    audio.clearRadio();
    check(audio.subtitle().empty(),"new match clears all subtitles");
    audio.say(Line::BaseHit,false);
    audio.menu(true);
    audio.say(Line::BuildPower,false);
    check(audio.subtitle().empty(),"title scene stays silent");

    Mixer m;
    check(!m.say(Line::BuildHQ,false,100) && m.captions.visible(100)==Line::BuildHQ,
          "missing clip still carries its subtitle");
    m.say(Line::GridLow,false,150);
    m.say(Line::GridUp,false,200);
    m.say(Line::BuildRefinery,false,300);
    m.say(Line::FundsLow,false,350);
    check(m.captions.visible(2699)==Line::GridUp && m.captions.visible(2700)==Line::BuildMany &&
          m.captions.visible(5200)==Line::Count,"recovery supersedes outage, then grouped construction expires");
    m.captions.show(Line::BaseHit,5400,4200);
    check(m.captions.visible(9599)==Line::BaseHit && m.captions.visible(9600)==Line::Count,
          "long replacement clips retain the subtitle to the end");
}

void radio() {
    constexpr unsigned count=unsigned(Line::Count);
    static_assert(count>=4);
    // Two samples for interpolation, a negative line, short positive lines
    // and one long silent line to isolate how speech affects other sounds.
    std::string bytes="TCR1";
    auto put=[&](auto v){bytes.append(reinterpret_cast<const char*>(&v),sizeof(v));};
    put(std::uint32_t(24000));
    put(std::uint32_t(count));
    for(unsigned i=0;i<count;++i) put(std::uint32_t(i==0?2:i+1==count?48000:1));
    put(std::int16_t(4096));
    put(std::int16_t(12288));
    put(std::int16_t(-32768));
    for(unsigned i=2;i+1<count;++i) put(std::int16_t(22000));
    bytes.append(48000*2,'\0');
    auto read=[](const std::string& data) {
        std::istringstream file(data);
        return sound::RadioBank::read(file);
    };
    for(auto at:{0,4,8,12}) {
        auto bad=bytes;
        bad[at]^=1;
        check(read(bad).pcm.empty(),"reject invalid bank magic, rate, count and lengths");
    }
    check(read("").pcm.empty() && read(bytes.substr(0,bytes.size()-2)).pcm.empty() &&
          read(bytes+"!").pcm.empty(),"reject truncated or misaligned radio samples");
    Mixer m;
    check(!m.say(Line(0),true,1),"missing bank leaves speech disabled");
    m.bank=read(bytes);
    m.effects=m.ui=m.ambience=m.music=0;
    check(!m.say(Line::Count,true,1) && m.say(Line(0),false,1),"radio independent of effects");
    check(!m.say(Line(0),true,1) && !m.say(Line(1),false,1),"discard duplicates and ambient chatter");
    check(m.say(Line(1),true,2) && m.say(Line(2),true,3),"replace pending acknowledgement");
    std::vector<float> out(sound::rate/5);
    check(m.mix(out.data(),4) && out[0]>0 && out[0]<out[2] && out[2]<out[4] && out[4]==out[6],
          "interpolate the current clip only");
    for(int i=0;i<8;i+=2) check(out[i]==out[i+1],"radio centered");
    check(m.mix(out.data(),sound::rate/10) && std::all_of(out.begin(),out.end(),[](float v){return v==0;}),
          "short gap between replies");
    check(m.mix(out.data(),2) && out[0]>0 && !m.mix(out.data(),512),"only the most recent order follows");
    m.radio={};
    check(m.say(Line(0),true,1) && m.say(Line(1),true,1) &&
          m.say(Line::BuildWall,false,1) && m.say(Line::BuildWall,false,1) &&
          m.radio.construction==Line::BuildWall,"group simultaneous wall segments");
    check(m.say(Line::BuildFactory,false,1) && m.say(Line::GridLow,false,1) &&
          !m.say(Line::FundsLow,false,1) && m.say(Line::GridUp,false,1) &&
          !m.say(Line(2),true,1),"grid recovery supersedes a queued outage");
    check(m.captions.visible(1)==Line::Count,"queued alert waits for the current speaker");
    auto lost=m;
    lost.disconnect(100);
    check(lost.captions.visible(100)==Line::GridUp && lost.captions.visible(2600)==Line::BuildMany,
          "endpoint loss preserves waiting command reports without audio");
    check(m.mix(out.data(),4) && m.mix(out.data(),sound::rate/10) &&
          m.radio.current==Line::GridUp && m.captions.visible(1)==Line::GridUp,
          "grid report and subtitle begin together after the current phrase");
    check(m.mix(out.data(),2) && m.mix(out.data(),sound::rate/10) &&
          m.radio.current==Line::BuildMany && m.captions.visible(1)==Line::BuildMany,
          "construction and its subtitle survive other reports");
    check(m.mix(out.data(),2) && !m.mix(out.data(),512),"no stale orders after alerts");
    m.radio={};
    m.effects=1;
    check(m.play(Cue::Explosion,0,1,1),"effect before ducking");
    auto dry=m;
    check(m.say(Line(count-1),false,1) && !m.say(Line(0),true,1),"expire orders that would play too late");
    std::array<float,2048> baseline{};
    check(m.mix(out.data(),1024) && dry.mix(baseline.data(),1024),"mix speech over combat");
    float quiet=0,loud=0;
    for(int i=1200;i<2048;++i) { quiet+=std::abs(out[i]); loud+=std::abs(baseline[i]); }
    check(quiet>0 && quiet<.9f*loud,"smooth reduction of combat noise under speech");
    m.effects=0;
    m.radio={};
    for(int bus=0;bus<5;++bus) {
        auto test=m;
        check(test.say(Line(0),true,0) && test.say(Line(1),true,0),"prepare active and pending reply");
        check(test.say(Line::BuildHQ,false,0) && test.say(Line::GridLow,false,0),"queue base news");
        if(bus==0) test.mute(true);
        if(bus==1) test.master=0;
        if(bus==2) test.speech=0;
        if(bus==3) test.onTitle=true;
        if(bus==4) test.disconnect(0);
        check(!test.mix(out.data(),512) && !test.say(Line(0),true,999),"silence stops radio");
        test.onTitle=false;
        test.master=test.speech=1;
        test.mute(false);
        check(!test.mix(out.data(),512) && test.say(Line(0),true,1000),"recover without stale replies");
    }
}

void dispatch() {
    for(int i=0;i<int(Structure::Count);++i) {
        const auto line=Radio::construction(Structure(i));
        check(factionSite(Structure(i))?line==Line::BuildMany:line>=Line::BuildHQ && line<Line::BuildMany,
              "all structures report completion");
    }
    Radio crew;
    Unit tank;
    tank.role=Role::Tank;
    tank.id=99;
    tank.hp=440; tank.maxHp=1000; tank.range=32; tank.hurt=.5f;
    tank.path={{32,0,0}};
    check(crew.reply(tank,Call::Move,1)==Line::CrewPullBack,"damaged crew pulling back");
    Battle battle;
    battle.reset(Arena::Pier);
    Radio crisis;
    battle.units={tank};
    battle.units.front().hp=200;
    check(crisis.observe(battle,1)==Line::CrewPenetration && crisis.observe(battle,13)==Line::Count,
          "one emergency exchange on entering critical health");
    battle.units.front().hp=700;
    crisis.observe(battle,15);
    battle.units.front().hp=190;
    check(crisis.observe(battle,18)==Line::CrewEvade,"different reply after repair");
    tank.hp=850;
    battle.units={tank};
    battle.units[0].lastKillTick=battle.ticks=120;
    check(crew.observe(battle,8)==Line::CrewKill,"confirmed crew kill");
    battle.ticks+=6;
    check(crew.observe(battle,12)==Line::Count,"do not repeat kill");
    for(int x:{-20,20,30}) {
        auto enemy=tank; enemy.team=1; enemy.id=100+x;
        enemy.pos={float(x),0,0}; battle.units.push_back(enemy);
    }
    battle.updateSight();
    battle.ticks+=6;
    check(crew.observe(battle,16)==Line::CrewRing,"visible hostiles on both sides");
    Radio base;
    check(base.dispatch(Line::BaseHit,1)==Line::BaseHit && base.dispatch(Line::BaseHit,21)==Line::Count &&
          base.dispatch(Line::BaseHit,24)==Line::BaseHit,"repeated enemy fire throttled");
    check(base.dispatch(Line::StorageFull,24)==Line::StorageFull &&
          base.dispatch(Line::StorageFull,43)==Line::Count,"full storage does not repeat on every delivery");
    check(base.dispatch(Line::FundsLow,45)==Line::FundsLow &&
          base.dispatch(Line::FundsLow,49)==Line::Count,"rejected purchases throttled");
    Radio r;
    Unit u;
    u.id=12;
    u.hp=u.maxHp=400;
    u.role=Role::Rifleman;
    check(r.reply(u,Call::Select,0)==Line::InfHere,"initial selection");
    for(int i=1;i<=3;++i)
        check(r.reply(u,Call::Select,.15f*i)==Line::Count,"rapid click suppression");
    check(r.reply(u,Call::Select,.65f)==Line::InfMore,"one impatient reply");
    for(int i=0;i<8;++i)
        check(r.reply(u,Call::Select,1.9f+.12f*i)!=Line::InfMore,"no joke spam");
    auto march=r.reply(u,Call::Move,3);
    check(march!=Line::Count && r.reply(u,Call::Move,3.05f)==Line::Count &&
          r.reply(u,Call::Move,4)!=march,"debounced and varied movement responses");
    check(r.reply(u,Call::Ready,4.1f)==Line::Count,"production cannot drown orders");
    u.role=Role::LaserBot;
    check(r.reply(u,Call::Select,6)==Line::BotLaser && r.reply(u,Call::Attack,7)==Line::BotAttack,
          "robot infantry uses its own voice");
    u.role=Role::Custom;
    u.design.drive=2;
    check(r.reply(u,Call::Service,8)==Line::BotFix,"walking blueprint uses robot channel");
    u.design.drive=1;
    check(r.reply(u,Call::Service,9)==Line::CrewFix,"tracked blueprint uses vehicle crew");
    u.role=Role::Submarine;
    check(r.reply(u,Call::Attack,10)==Line::CrewTorpedo,"naval weapon call");
    u.role=Role::Medic;
    check(r.reply(u,Call::Heal,11)==Line::MedAid,"medical help");
    u.team=1;
    check(r.reply(u,Call::Select,13)==Line::Count,"never voice an enemy");

    Battle b;
    b.reset(Arena::Pier);
    b.autoplay={};
    b.units={u};
    auto& pilot=b.units.front();
    pilot.role=Role::Carrier;
    pilot.rescueTarget=42;
    auto poll=[&](int seconds) {
        b.ticks=seconds*tickRate;
        return r.observe(b,float(seconds));
    };
    check(poll(20)==Line::Count,"enemy rescue stays private");
    pilot.team=0;
    check(poll(22)==Line::AirSOS && poll(25)==Line::Count,"one call per rescue flight");
    pilot.passengers.emplace_back();
    pilot.repairPad=b.buildings.front().id;
    pilot.pos=b.buildings.front().pos+Vec3{13,27,0};
    check(poll(27)==Line::AirLift && poll(31)==Line::Count,"sling pickup");
    check(poll(33)==Line::AirWait,"a sustained hover near the pad reports a hold");
    pilot.passengers.clear();
    pilot.repairPad=pilot.rescueTarget=-1;
    check(poll(36)==Line::AirDown && poll(39)==Line::Count,"vehicle delivered");
    pilot.role=Role::Harvester;
    pilot.hurt=1;
    pilot.hp=75;
    check(poll(42)==Line::TechHelp && poll(61)==Line::Count,"damage threshold only once");
    pilot.richCargo=pilot.cargo=1;
    check(poll(65)==Line::TechRich,"first rich ore");
    pilot.cargo=cargoCapacity;
    check(poll(95)==Line::TechFull && poll(128)==Line::Count,"one report per full load");
    pilot.role=Role::Bomber;
    pilot.bombs=3;
    poll(130);
    pilot.bombs=2;
    check(poll(133)==Line::AirBomb,"bomb release");
    pilot.bombs=0;
    poll(134);
    pilot.bombs=3;
    poll(150);
    pilot.bombs=0;
    check(poll(152)==Line::AirReload,"return to rearm on the next sortie");
    b.autoplay[0]=true;
    pilot.role=Role::Carrier;
    pilot.passengers.emplace_back();
    check(poll(170)==Line::Count,"autopilot silence");
}

void packagedRadio(const char* path) {
    Mixer m;
    m.bank=sound::loadRadioFiles(path);
    for(auto name:{"command","title","mission-1","mission-2","mission-3"}) {
        const unsigned rate=name[0]=='m'?24000:48000;
        const auto track=sound::loadSoundFile(std::filesystem::path(path)/"music"/name,2,rate,360*rate);
        check(track.size()>=2*rate,"packaged music");
    }
    check(!m.bank.pcm.empty(),"packaged German speech bank");
    std::array<float,1024> out{};
    for(unsigned id=0;id<unsigned(Line::Count);++id) {
        m.radio={};
        check(m.say(Line(id),true,0),"packaged radio line");
        float peak=0;
        while(m.mix(out.data(),512))
            for(float v:out) peak=std::max(peak,std::abs(v));
        check(peak>.01f && peak<1,"audible, limited radio line");
    }
}

void recovery() {
    Mixer mixer;
    std::array<float,1024> samples{};
    check(mixer.play(Cue::Order,-1,1,0) && mixer.mix(samples.data(),512),"left channel");
    bool audible=false;
    for (size_t i=0;i<samples.size();i+=2) {
        audible|=samples[i]!=0;
        check(!samples[i+1],"hard pan");
    }
    check(audible,"non-silent output");
    mixer.disconnect(500);
    check(!mixer.mix(samples.data(),512) && !mixer.play(Cue::Captured,0,1,1499),"failed endpoint drains sounds and backs off");
    check(mixer.play(Cue::Captured,0,1,1500),"new cues can reopen the endpoint");
    mixer.mute(true);
    check(!mixer.play(Cue::Select,0,1,1600) && !mixer.mix(samples.data(),512),"mute clears pending sounds");
    mixer.mute(false);
    check(mixer.play(Cue::Select,0,1,1700) && mixer.mix(samples.data(),512),"resume after mute");
}
} // namespace

int main(int argc,char** argv) {
    voiceLimit();
    channels();
    audioBlocks();
    missionMusic();
    scoreFallback();
    machineryAndEchoes();
    subtitles();
    radio();
    dispatch();
    if(argc>1) packagedRadio(argv[1]);
    recovery();
    std::puts("Audio priority, speech, stereo mixing, device loss and retry timing passed.");
}
