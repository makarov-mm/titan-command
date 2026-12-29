#pragma once

#include "battle.hpp"
#include <cstdint>
#include <span>

namespace tc::archive {
using Bytes=std::vector<std::uint8_t>;
inline constexpr std::size_t maxBytes=32u*1024*1024;

// One complete, pointer-free simulation snapshot. Failure leaves both outputs intact.
Bytes encode(const Battle& battle,const SectorMap& map);
bool decode(std::span<const std::uint8_t> data,Battle& out,SectorMap& map);

struct Session {
    bool recording{},playing{},paused{},dirty{},stepping{},ended{};
    int speed=1,nextFrame{},lastFrame=-1;
    std::size_t cursor{},lastOffset{};
    Bytes film,restore;
    std::filesystem::path playback,checkpoint,returnMapFile;
    bool returnHome{},returnPause{},returnResult{},resumeMatch{},returnStaging{};
};
} // namespace tc::archive
