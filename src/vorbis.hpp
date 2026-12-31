#pragma once

#include "mixer.hpp"
#include <span>
#include <string_view>

namespace tc::sound {
// Call at startup or while loading assets, never from a playback callback.
bool vorbisAvailable();
std::string_view vorbisStatus();
Samples decodeVorbis(std::span<const std::uint8_t> bytes,unsigned channels,unsigned hz,unsigned maxSamples);
} // namespace tc::sound
