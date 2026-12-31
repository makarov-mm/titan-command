#include "sound_files.hpp"
#include "vorbis.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <span>

namespace tc::sound {
namespace {
using Bytes=std::span<const unsigned char>;
static_assert(std::endian::native==std::endian::little);

std::vector<unsigned char> readFile(const std::filesystem::path& path,unsigned maxSamples) {
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    const std::streamoff bytes=file.tellg();
    // Allow room for codec headers, metadata and padding.
    if(bytes<=0 || bytes>std::int64_t(maxSamples)*2+1024*1024) return {};
    std::vector<unsigned char> data(static_cast<std::size_t>(bytes));
    file.seekg(0);
    if(!file.read(reinterpret_cast<char*>(data.data()),bytes)) return {};
    return data;
}

template<class T=std::uint32_t> T field(Bytes bytes,std::size_t at) {
    T value;
    std::memcpy(&value,bytes.data()+at,sizeof value);
    return value;
}

Samples wave(Bytes data,unsigned channels,unsigned hz,unsigned limit) {
    if(data.size()<12 || std::memcmp(data.data(),"RIFF",4) ||
       field(data,4)!=data.size()-8 || std::memcmp(data.data()+8,"WAVE",4)) return {};
    Bytes samples;
    bool format=false;
    for(data=data.subspan(12);!data.empty();) {
        if(data.size()<8) return {};
        const auto n=field(data,4);
        if(std::size_t(n)+(n&1)>data.size()-8) return {};
        if(!std::memcmp(data.data(),"fmt ",4)) {
            if(format || n<16 || field<std::uint16_t>(data,8)!=1 || field<std::uint16_t>(data,10)!=channels ||
               field(data,12)!=hz || field(data,16)!=hz*channels*2 ||
               field<std::uint16_t>(data,20)!=channels*2 || field<std::uint16_t>(data,22)!=16) return {};
            format=true;
        } else if(!std::memcmp(data.data(),"data",4)) {
            if(!samples.empty() || !n || n%(2*channels) || n/2>limit) return {};
            samples=data.subspan(8,n);
        }
        data=data.subspan(8+n+(n&1)); // RIFF chunks align to even offsets.
    }
    if(!format || samples.empty()) return {};
    Samples pcm(samples.size()/2);
    std::memcpy(pcm.data(),samples.data(),samples.size());
    return pcm;
}

} // namespace

Samples loadSoundFile(const std::filesystem::path& stem,unsigned channels,unsigned hz,
                      unsigned maxSamples,unsigned minSamples) {
    if((channels!=1 && channels!=2) || !hz || maxSamples>32*1024*1024 || minSamples>maxSamples) return {};
    auto path=stem;
    path+=".wav";
    auto pcm=wave(readFile(path,maxSamples),channels,hz,maxSamples);
    if(pcm.size()>=minSamples) return pcm;
    if(!vorbisAvailable()) return {};
    path.replace_extension(".ogg");
    pcm=decodeVorbis(readFile(path,maxSamples),channels,hz,maxSamples);
    if(pcm.size()<minSamples) return {};
    return pcm;
}

RadioBank loadRadioFiles(const std::filesystem::path& assets) {
    static_assert(lineNames.size()==unsigned(Line::Count));
    constexpr unsigned maxSamples=rate/2*10;
    constexpr unsigned bankLimit=32*1024*1024;
    const auto directory=assets/"radio"/"de";
    RadioBank bank,legacy;
    bool triedLegacy=false;
    for(unsigned i=0;i<lineNames.size();++i) {
        auto line=loadSoundFile(directory/lineNames[i],1,rate/2,maxSamples);
        if(line.empty() && !triedLegacy) {
            triedLegacy=true;
            std::ifstream file(assets/"radio-de.pcm",std::ios::binary);
            if(file) legacy=RadioBank::read(file);
        }
        std::span<const std::int16_t> clip=line;
        if(clip.empty() && !legacy.pcm.empty())
            clip=std::span(legacy.pcm).subspan(legacy.offsets[i],legacy.offsets[i+1]-legacy.offsets[i]);
        if(clip.size()<=bankLimit-bank.pcm.size())
            bank.pcm.insert(bank.pcm.end(),clip.begin(),clip.end());
        // Missing lines have equal adjacent offsets. They must never shift
        // the index of the next recording or be sent to a playback cursor.
        bank.offsets[i+1]=unsigned(bank.pcm.size());
    }
    return bank;
}
} // namespace tc::sound
