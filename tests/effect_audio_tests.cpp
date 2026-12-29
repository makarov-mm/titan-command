#include "mixer.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace {
using namespace tc;
namespace fs=std::filesystem;
using sound::Mixer;

void check(bool valid,const char* why) {
    if(!valid) throw std::runtime_error(why);
}

// Place a harmless WAV in a private temporary directory, never in the player's assets.
struct TestFiles {
    fs::path path=fs::temp_directory_path()/("titan-audio-"+std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    TestFiles() {
        check(fs::create_directory(path),"create temporary folder");
        fs::create_directory(path/"effects");
    }
    ~TestFiles() {
        std::error_code ec;
        for(auto name:{"Ready.wav","Ready.ogg"}) fs::remove(path/"effects"/name,ec);
        fs::remove(path/"effects",ec);
        fs::remove(path,ec);
    }
};

void testReplacement() {
    TestFiles temp;
    Mixer m;
    auto& clips=m.recordings.effects;
    for(auto& c:clips) c={1,2};
    const auto path=temp.path/"effects"/"Ready.wav";
    {
        std::ofstream out(path,std::ios::binary);
        auto u32=[&](unsigned x){out.write(reinterpret_cast<const char*>(&x),4);};
        out.write("RIFF",4);
        u32(36+4800);
        out.write("WAVEfmt ",8);
        u32(16);
        u32(0x00010001); // PCM mono
        u32(24000);
        u32(48000);
        u32(0x00100002); // two bytes per frame, 16 bits
        out.write("data",4);
        u32(4800);
        for(unsigned i=0;i<1200;++i) u32(0x20000000);
    }
    sound::loadEffects(temp.path,m.recordings);
    check(clips[unsigned(Cue::Ready)].size()==2400 && clips[unsigned(Cue::Select)].empty(),
          "load the replacement, clearing other stale clips");
    check(m.play(Cue::Ready,-1,1,1),"replacement uses the UI bus");
    check(m.voices[0].length==4800,"use actual sample duration");
    std::vector<float> out(2*4800);
    check(m.mix(out.data(),4800),"replacement plays");
    check(out[0]==0 && out[2]>0 && out[4]>out[2] && out[2]==out[6],"interpolate mono at 24 kHz");
    for(unsigned i=1;i<out.size();i+=2) check(out[i]==0,"preserve left pan");
    check(!m.mix(out.data(),16),"one-shot clip never wraps");
    std::ofstream(path,std::ios::binary)<<"truncated";
    std::ofstream(temp.path/"effects"/"Ready.ogg",std::ios::binary)<<"invalid";
    sound::loadEffects(temp.path,m.recordings);
    check(clips[unsigned(Cue::Ready)].empty(),"reject corrupt overrides");
    check(m.play(Cue::Ready,1,1,1000) && m.mix(out.data(),1024) && out[3]!=0,
          "missing sample leaves the procedural sound in place");
}

void testBattle(const fs::path& assets) {
    Mixer m;
    sound::loadEffects(assets,m.recordings);
    for(Cue cue:{Cue::Gun,Cue::Shell,Cue::Heavy,Cue::Explosion}) {
        const auto& pcm=m.recordings.effects[unsigned(cue)];
        check(pcm.size()>2400 && pcm.size()<=8*24000,"packaged field recording");
        check(m.play(cue,-1,1,1000,{.05f,1,.25f}),"start sampled gun or blast");
        const auto frames=m.voices[0].length;
        check(frames>pcm.size() && frames<pcm.size()*3,"vary clip playback with pitch");
        std::vector<float> out(2*(frames+sound::rate));
        check(m.mix(out.data(),frames+sound::rate),"mix sampled sound");
        float direct=0,echo=0;
        for(std::size_t i=0;i<out.size();i+=2) {
            direct=std::max(direct,std::abs(out[i]));
            echo=std::max(echo,std::abs(out[i+1]));
            if(i<4800) check(out[i+1]==0,"echo cannot arrive before the wall reflection");
        }
        check(direct>.025f && echo>.0005f && echo<direct,"audible shot and quieter reflection");
        check(!m.mix(out.data(),256),"bounded return tail");
    }
}
} // namespace

int main(int argc,char** argv) try {
    check(argc==2,"pass the assets directory");
    testReplacement();
    testBattle(argv[1]);
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"Effect playback failure: %s\n",e.what());
    return 1;
}
