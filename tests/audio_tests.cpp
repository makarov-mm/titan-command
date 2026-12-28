#include "mixer.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tc;
using sound::Mixer;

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
    check(!m.play(Cue::Surf,0,1,0) && m.play(Cue::Order,0,1,0),"ambience independence");
    m.ui=0;
    check(!m.mix(samples.data(),512) && !m.play(Cue::Debit,0,1,0),"UI volume stops ongoing audio");
    m.onTitle=true;
    m.track={32767,-32768,4000,2000};
    check(m.mix(samples.data(),3) && m.playhead==2 && samples[0]>0 && samples[1]<0 &&
        samples[4]>samples[0],"fading stereo loop wraps");
    m.master=0;
    check(!m.mix(samples.data(),3) && m.playhead==2,"master volume stops music");
    m.master=1;
    m.music=0;
    check(!m.mix(samples.data(),3),"dedicated music level");
    m.music=1;
    m.mute(true);
    check(!m.mix(samples.data(),3),"mute includes soundtrack");
    m.mute(false);
    for(int i=0;i<100;++i) check(m.mix(samples.data(),512),"title loop");
    check(m.fade==1,"full title level");
    for(int bus=0;bus<3;++bus) {
        auto silent=m;
        if(bus==0) silent.mute(true);
        if(bus==1) silent.music=0;
        if(bus==2) silent.master=0;
        silent.onTitle=false;
        silent.mix(samples.data(),512);
        silent.mute(false);
        silent.master=silent.music=1;
        check(!silent.mix(samples.data(),512) && !silent.fade,"no stale title audio after silence");
    }
    m.onTitle=false;
    for(int i=0;i<100;++i) m.mix(samples.data(),512);
    check(m.fade==0 && !m.mix(samples.data(),512),"match fades out menu loop");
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

int main() {
    voiceLimit();
    channels();
    recovery();
    std::puts("Audio priority, stereo mixing, device loss and retry timing passed.");
}
