#pragma once

#include "mixer.hpp"

namespace tc::sound {
// A PCM16 WAV override takes precedence over the same stem with .ogg.
// Limits count interleaved samples, including both channels of a stereo file.
Samples loadSoundFile(const std::filesystem::path& stem,unsigned channels,unsigned hz,
                      unsigned maxSamples,unsigned minSamples=1);
RadioBank loadRadioFiles(const std::filesystem::path& assets);
} // namespace tc::sound
