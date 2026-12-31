#include "sound_files.hpp"
#include "vorbis.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace {
using namespace tc;
using namespace tc::sound;
namespace fs=std::filesystem;

void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}

void fallback(const fs::path& assets,std::string_view fault) {
    const auto reason=fault=="missing"?"missing":fault=="broken"?"cannot load":"incompatible";
    check(!vorbisAvailable() && vorbisStatus().starts_with("Warning") &&
          vorbisStatus().find(reason)!=std::string_view::npos,"unexpected library status");
    Mixer mixer;
    loadEffects(assets,mixer.recordings);
    check(mixer.recordings.effects[unsigned(Cue::Gun)].empty(),"unexpected sampled gun");
    check(loadRadioFiles(assets).pcm.empty(),"speech should be unavailable");
    check(loadSoundFile(assets/"music"/"command",2,rate,360*rate).empty(),"unexpected menu music");
    std::array<float,2048> out{};
    check(mixer.play(Cue::Gun,0,1,1) && mixer.mix(out.data(),1024) &&
          std::any_of(out.begin(),out.end(),[](float v){return std::abs(v)>.001f;}),
          "procedural audio did not survive a missing codec");
}

void damaged(const fs::path& assets) {
    std::ifstream file(assets/"effects"/"Gun.ogg",std::ios::binary);
    std::vector<std::uint8_t> data(std::istreambuf_iterator<char>{file},{});
    const auto valid=decodeVorbis(data,1,24000,192000);
    check(!valid.empty(),"missing test clip");
    check(decodeVorbis(data,2,24000,192000).empty(),"unexpected channel conversion");
    check(decodeVorbis(data,1,48000,192000).empty(),"unexpected sample rate conversion");
    check(decodeVorbis(data,1,24000,unsigned(valid.size()-1)).empty(),"ignored PCM limit");
    data.back()^=1;
    check(decodeVorbis(data,1,24000,192000).empty(),"ignored page checksum");
    data.pop_back();
    check(decodeVorbis(data,1,24000,192000).empty(),"accepted partial last page");
    data.clear();
    check(decodeVorbis(data,1,24000,192000).empty(),"accepted empty clip");
}

// Check the actual two title and three mission transitions, including each
// wrap. Compare the join with the incoming song's own adjacent samples so
// an existing percussion transient isn't mistaken for a playback click.
void transitions(Playlist& list) {
    const unsigned stride=list.format==Playlist::FullRate?2:1;
    float residual=0;
    for(std::size_t i=0;i<list.tracks.size();++i) {
        const auto next=(i+1)%list.tracks.size();
        const auto& song=list.tracks[next];
        const auto duration=unsigned(list.tracks[i].size())/stride;
        const unsigned overlap=std::min({rate*3,duration/4,unsigned(song.size())/stride/4});
        check(overlap>=rate,"short music crossfade");
        list.index=i;
        list.frame=duration-1;
        list.fade=1;
        std::array<float,4> join{};
        check(list.mix(join.data(),2,true,1) && list.index==next &&
              list.frame==overlap+1,"playlist skipped or repeated a frame");
        for(unsigned ch=0;ch<2;++ch) {
            const auto at=overlap*stride+ch;
            const float current=song[at]/32768.f;
            const float previous=stride==2?song[at-2]/32768.f:(song[at-2]+song[at])/65536.f;
            check(join[2+ch]==current,"wrong stereo sample after crossfade");
            residual=std::max(residual,std::abs(join[ch]-previous));
        }
    }
    std::cout<<list.tracks.size()<<" transitions, maximum extra step "<<residual<<" FS\n";
    check(residual<.003f,"large discontinuity at music wrap");
}

void recordings(const fs::path& root) {
    Playlist title(Playlist::FullRate),mission(Playlist::HalfRate);
    for(const std::string_view name:{"title","command","mission-1","mission-2","mission-3"}) {
        const bool menu=!name.starts_with("mission");
        auto& list=menu?title:mission;
        const unsigned hz=menu?rate:rate/2;
        auto pcm=loadSoundFile(root/"music"/name,2,hz,360*hz,hz*2);
        check(!pcm.empty() && pcm.size()%2==0,"missing stereo recording");
        list.tracks.push_back(std::move(pcm));
    }
    transitions(title);
    transitions(mission);
    for(auto line:lineNames)
        check(!loadSoundFile(root/"radio"/"de"/line,1,24000,240000).empty(),"missing radio recording");
    for(auto effect:{"Gun","Shell","Heavy","Explosion"})
        check(!loadSoundFile(root/"effects"/effect,1,24000,192000).empty(),"missing effect");
    std::cout<<lineNames.size()<<" radio lines, 4 effects and 5 songs decoded\n";
}
}

int main(int argc,char** argv) try {
    check(argc==2 || argc==3,"expected assets path and optional failure mode");
    std::cout<<vorbisStatus()<<'\n';
    if(argc==3) fallback(argv[1],argv[2]);
    else {
        check(vorbisAvailable(),"cannot load the packaged decoder");
        damaged(argv[1]);
        recordings(argv[1]);
    }
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
