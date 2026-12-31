#include "vorbis.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#include <mach-o/dyld.h>
#endif

#define OV_EXCLUDE_STATIC_CALLBACKS
#include <vorbis/vorbisfile.h>

namespace tc::sound {
namespace {
// Load only the library belonging to this executable. Never search the
// working directory or select a system installation with a different ABI.
class VorbisFile {
#ifdef _WIN32
    HMODULE handle_{};
#else
    void* handle_{};
#endif
    template<class T> void bind(T& fn, const char* name) {
#ifdef _WIN32
        fn = std::bit_cast<T>(GetProcAddress(handle_, name));
#else
        fn = std::bit_cast<T>(dlsym(handle_, name));
#endif
    }
public:
    decltype(&ov_open_callbacks) open{};
    decltype(&ov_clear) clear{};
    decltype(&ov_streams) streams{};
    decltype(&ov_info) info{};
    decltype(&ov_pcm_total) frames{};
    decltype(&ov_read) read{};

    std::string_view status = "Warning: cannot locate executable for Vorbis. Using fallback audio.";

    VorbisFile() {
#ifdef _WIN32
        std::wstring name(32768, L'\0');
        const DWORD size = GetModuleFileNameW(nullptr, name.data(), DWORD(name.size()));
        if (!size || size >= name.size()) return;
        name.resize(size);
        const auto path = std::filesystem::path(name).parent_path() / L"assets/lib/vorbisfile.dll";
#else
        std::uint32_t size = 0;
        _NSGetExecutablePath(nullptr, &size);
        if (!size) return;
        std::vector<char> name(size);
        if (_NSGetExecutablePath(name.data(), &size)) return;
        std::error_code error;
        auto dir = std::filesystem::canonical(name.data(), error).parent_path();
        if (error) return;
        if (dir.filename() == "MacOS" && dir.parent_path().filename() == "Contents")
            dir = dir.parent_path() / "Resources";
        const auto path = dir / "assets/lib/libvorbisfile.dylib";
#endif
        if (!path.is_absolute()) return;
        std::error_code ec;
        status = "Warning: Vorbis library missing from assets/lib. Using fallback audio.";
        if (!std::filesystem::is_regular_file(path, ec)) return;
        status = "Warning: cannot load Vorbis library in assets/lib (damaged or wrong architecture). Using fallback audio.";
#ifdef _WIN32
        DWORD previous{};
        const BOOL changed = SetThreadErrorMode(SEM_FAILCRITICALERRORS, &previous);
        handle_ = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (changed) SetThreadErrorMode(previous, nullptr);
#else
        handle_ = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
#endif
        if (!handle_) return;
        bind(open, "ov_open_callbacks");
        bind(clear, "ov_clear");
        bind(streams, "ov_streams");
        bind(info, "ov_info");
        bind(frames, "ov_pcm_total");
        bind(read, "ov_read");
        status = *this ? "Audio: Xiph.Org Vorbis decoder loaded from assets/lib."
                       : "Warning: incompatible Vorbis library in assets/lib (missing exports). Using fallback audio.";
    }
    VorbisFile(const VorbisFile&) = delete;
    VorbisFile& operator=(const VorbisFile&) = delete;
    ~VorbisFile() {
        if (!handle_) return;
#ifdef _WIN32
        FreeLibrary(handle_);
#else
        dlclose(handle_);
#endif
    }
    explicit operator bool() const { return open && clear && streams && info && frames && read; }
};

// The caller owns the compressed bytes. No FILE* or heap allocation crosses
// the DLL boundary, even when both modules have their own static CRT.
struct Source {
    std::span<const std::uint8_t> bytes;
    std::size_t pos{};
    static std::size_t read(void* out, std::size_t size, std::size_t count, void* context) {
        auto& src = *static_cast<Source*>(context);
        if (!size) return 0;
        count = std::min(count, (src.bytes.size() - src.pos) / size);
        if (count) std::memcpy(out, src.bytes.data() + src.pos, size * count);
        src.pos += size * count;
        return count;
    }
    static int seek(void* context, ogg_int64_t offset, int mode) {
        auto& src = *static_cast<Source*>(context);
        const auto end = ogg_int64_t(src.bytes.size());
        const auto base = mode == SEEK_SET ? 0 : mode == SEEK_CUR ? ogg_int64_t(src.pos) : mode == SEEK_END ? end : -1;
        if (base < 0 || offset < -base || offset > end - base) return -1;
        src.pos = std::size_t(base + offset);
        return 0;
    }
    static long tell(void* context) { return long(static_cast<Source*>(context)->pos); }
};

// Vorbisfile may recover past damaged pages. Refuse incomplete or damaged
// replacements before they become short loops or partial radio lines.
using Bytes = std::span<const std::uint8_t>;
constexpr auto oggCrc=[] {
    std::array<std::uint32_t,256> table{};
    for(unsigned i=0;i<table.size();++i) {
        auto crc=i<<24;
        for(int bit=0;bit<8;++bit) crc=(crc<<1)^((crc>>31)*0x04c11db7u);
        table[i]=crc;
    }
    return table;
}();

template<class T=std::uint32_t> T field(Bytes bytes,std::size_t at) {
    T value;
    std::memcpy(&value,bytes.data()+at,sizeof value);
    return value;
}

unsigned oggFrames(Bytes data,unsigned maxFrames) {
    if(data.size()<27) return 0;
    const auto serial=field(data,14);
    unsigned page=0;
    while(data.size()>=27) {
        const auto flags=data[5];
        if(std::memcmp(data.data(),"OggS",4) || data[4] || (flags&~7u) || bool(flags&2)!=(page==0) ||
           field(data,14)!=serial || field(data,18)!=page++) return 0;
        const unsigned tableEnd=27+data[26];
        if(tableEnd>data.size()) return 0;
        unsigned n=tableEnd;
        for(unsigned i=27;i<tableEnd;++i) n+=data[i];
        if(n>data.size()) return 0;
        unsigned crc=0;
        for(unsigned i=0;i<n;++i)
            crc=(crc<<8)^oggCrc[(crc>>24)^(i>=22 && i<26 ? 0 : data[i])];
        if(crc!=field(data,22)) return 0;
        if(flags&4) {
            const auto frames=field<std::uint64_t>(data,6);
            return n==data.size() && frames<=maxFrames ? unsigned(frames) : 0;
        }
        data=data.subspan(n);
    }
    return 0;
}

const VorbisFile& decoder() {
    static const VorbisFile api;
    return api;
}
}

bool vorbisAvailable() { return bool(decoder()); }

std::string_view vorbisStatus() { return decoder().status; }

Samples decodeVorbis(Bytes bytes,unsigned channels,unsigned hz,unsigned maxSamples) {
    if ((channels != 1 && channels != 2) || !hz || maxSamples > 32*1024*1024 ||
        bytes.size() > std::size_t(maxSamples)*2 + 1024*1024) return {};
    const auto frames = oggFrames(bytes, maxSamples / channels);
    if (!frames) return {};
    const auto& api = decoder();
    if (!api) return {};
    Source source{bytes};
    OggVorbis_File file{};
    const ov_callbacks callbacks{Source::read, Source::seek, nullptr, Source::tell};
    if (api.open(&source, &file, nullptr, 0, callbacks) != 0) return {};
    std::unique_ptr<OggVorbis_File, decltype(api.clear)> guard(&file, api.clear);
    if (api.streams(&file) != 1) return {};
    const auto* format = api.info(&file, 0);
    if (!format || format->channels != int(channels) || format->rate != long(hz) ||
        api.frames(&file, 0) != frames) return {};
    Samples pcm(std::size_t(frames) * channels);
    auto dest = std::as_writable_bytes(std::span(pcm));
    while (!dest.empty()) {
        const auto got = api.read(&file, reinterpret_cast<char*>(dest.data()), int(dest.size()),
                                  std::endian::native == std::endian::big, 2, 1, nullptr);
        if (got <= 0 || std::size_t(got) > dest.size() || got % (2 * int(channels))) return {};
        dest = dest.subspan(std::size_t(got));
    }
    // Require actual end of stream, including when a bad granule position
    // understates the length of the last packet.
    std::int16_t extra[2]{};
    if (api.read(&file, reinterpret_cast<char*>(extra), sizeof extra, 0, 2, 1, nullptr) != 0) return {};
    return pcm;
}
} // namespace tc::sound
