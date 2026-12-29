#pragma once
#include "audio.hpp"
#include <array>
#include <cstdint>
#include <iosfwd>
#include <vector>

namespace tc::sound {
// No device calls here. The worker and tests drive the same clocked mixer.
inline constexpr unsigned rate=48000;
struct Voice {
    Cue cue{};
    float left{}, right{}, pitch{}, low{};
    unsigned frame{}, length{}, seed{};
    float sample();
};

struct RadioBank {
    // Consecutive mono clips at half the output rate, indexed by Line.
    std::array<unsigned,unsigned(Line::Count)+1> offsets{};
    std::vector<std::int16_t> pcm;
    static RadioBank read(std::istream& file);
};

struct Mixer {
    std::array<Voice,24> voices{};
    std::array<std::uint64_t,unsigned(Cue::Count)> nextTime{};
    std::uint64_t retryAfter{};
    unsigned random=317;
    bool muted{};
    float master=1, effects=1, ui=1, ambience=1, music=1;
    std::vector<std::int16_t> track;
    std::size_t playhead{};
    float fade{};
    bool onTitle{};

    RadioBank bank;
    float speech=.85f;
    struct {
        Line current=Line::Count, pending=Line::Count;
        unsigned frame{}, gap{};
        float duck{};
    } radio;

    bool play(Cue cue,float pan,float volume,std::uint64_t now);
    bool say(Line line,bool order,std::uint64_t now);
    bool mixRadio(float* stereo,unsigned frames);
    bool mix(float* stereo,unsigned frames);
    void disconnect(std::uint64_t now);
    void mute(bool value);
};
} // namespace tc::sound
