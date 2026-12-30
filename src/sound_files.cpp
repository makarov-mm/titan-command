#include "sound_files.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <memory>
#include <span>

// Keep stb in one translation unit. Open files through std::filesystem so
// Windows installations and custom sound packs can use Unicode paths.
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#define STB_VORBIS_NO_COMMENTS
#define STB_VORBIS_MAX_CHANNELS 2
#ifdef _MSC_VER
#pragma warning(push,0)
#endif
#include "../third_party/stb_vorbis.c"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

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

// stb accepts incomplete streams. Check the Ogg page boundaries, checksums and
// final sample count first so a damaged override never plays a partial line.
unsigned oggFrames(Bytes data,unsigned maxFrames) {
    if(data.size()<27) return 0;
    crc32_init();
    const auto serial=field(data,14);
    unsigned page=0;
    while(data.size()>=27) {
        const auto flags=data[5];
        if(std::memcmp(data.data(),"OggS",4) || data[4] || bool(flags&2)!=(page==0) ||
           field(data,14)!=serial || field(data,18)!=page++) return 0;
        const unsigned tableEnd=27+data[26];
        if(tableEnd>data.size()) return 0;
        unsigned n=tableEnd;
        for(unsigned i=27;i<tableEnd;++i) n+=data[i];
        if(n>data.size()) return 0;
        unsigned crc=0;
        for(unsigned i=0;i<n;++i) crc=crc32_update(crc,i>=22 && i<26 ? 0 : data[i]);
        if(crc!=field(data,22)) return 0;
        if(flags&4) {
            const auto frames=field<std::uint64_t>(data,6);
            return n==data.size() && frames<=maxFrames ? unsigned(frames) : 0;
        }
        data=data.subspan(n);
    }
    return 0;
}

Samples vorbis(Bytes data,unsigned channels,unsigned hz,unsigned limit) {
    const auto frames=oggFrames(data,limit/channels);
    if(!frames) return {};
    // Put the decoder's tables and scratch space under a separate hard limit.
    constexpr int scratchBytes=8*1024*1024;
    auto scratch=std::make_unique_for_overwrite<char[]>(scratchBytes);
    const stb_vorbis_alloc alloc{scratch.get(),scratchBytes};
    std::unique_ptr<stb_vorbis,decltype(&stb_vorbis_close)> stream(
        stb_vorbis_open_memory(data.data(),int(data.size()),nullptr,&alloc),stb_vorbis_close);
    if(!stream) return {};
    const auto info=stb_vorbis_get_info(stream.get());
    if(info.channels!=int(channels) || info.sample_rate!=hz) return {};
    Samples pcm(frames*channels);
    const auto got=stb_vorbis_get_samples_short_interleaved(stream.get(),int(channels),pcm.data(),int(pcm.size()));
    if(got!=int(frames) || stb_vorbis_get_error(stream.get())!=VORBIS__no_error) return {};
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
    path.replace_extension(".ogg");
    pcm=vorbis(readFile(path,maxSamples),channels,hz,maxSamples);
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
