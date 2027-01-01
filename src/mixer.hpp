#pragma once
#include "audio.hpp"
#include <array>
#include <cstdint>
#include <iosfwd>
#include <vector>

namespace tc::sound {
// No device calls here. The worker and tests drive the same clocked mixer.
inline constexpr unsigned rate=48000;
using Samples=std::vector<std::int16_t>;
struct Recordings {
    Samples engine, tracks, hydraulic;
    // A nonempty clip fully replaces the corresponding procedural cue.
    std::array<Samples,unsigned(Cue::Count)> effects{};
};
void loadEffects(const std::filesystem::path& assets,Recordings& recordings);

struct Voice {
    Cue cue{};
    float left{}, right{}, pitch{}, low{};
    unsigned frame{}, length{}, seed{};
    unsigned delay{};
    float echoLeft{}, echoRight{}, filtered{};
    unsigned offset{};
    float rainBand{}, drop{}, phase{}, frequency{};
    float leftStep{},rightStep{};
    float sample(const Recordings& recordings);
};

struct Blend {
    unsigned elapsed{},length{};
    bool incoming{};
};

struct Playlist {
    // Interleaved s16le stereo at 48 kHz (title) or 24 kHz (mission).
    enum Format { FullRate, HalfRate };
    explicit Playlist(Format f) : format(f) {}
    Format format;
    std::vector<Samples> tracks;
    std::size_t index{};
    unsigned frame{};
    float fade{};
    // Number of frames advanced, which may be shorter than a buffer when
    // this bus fades to silence.
    unsigned mix(float* stereo,unsigned frames,bool playing,float gain,Blend blend={});
};

struct MissionScore {
    // Keep a separate playhead for each intensity, even if a recording is missing.
    enum Level { Calm, Skirmish, Battle, Count };
    std::array<Playlist,Count> tracks{Playlist(Playlist::HalfRate),Playlist(Playlist::HalfRate),
                                      Playlist(Playlist::HalfRate)};
    Level level=Calm, current=Calm, next=Calm;
    Blend blend;
    float energy{},pressure{};
    unsigned elapsed{},quiet{};
    static MissionScore read(const std::filesystem::path& assets);
    bool empty() const;
    void reset();
    void silence();
    void hear(Cue cue,float volume);
    bool mix(float* stereo,unsigned frames,bool playing,float gain);
private:
    Level available(Level wanted) const;
    void update();
};

struct RadioBank {
    // Consecutive mono clips at half the output rate, indexed by Line.
    std::array<unsigned,unsigned(Line::Count)+1> offsets{};
    std::vector<std::int16_t> pcm;
    static RadioBank read(std::istream& file);
};

// The audio clock runs independently of pause, fast-forward and simulation ticks.
// Keep only one message on screen and one deferred construction report.
struct RadioCaptions {
    Line visible(std::uint64_t now) const;
    void show(Line line,std::uint64_t now,unsigned clipMs=0);
private:
    Line current=Line::Count,building=Line::Count;
    std::uint64_t until{};
};

struct Mixer {
    std::array<Voice,24> voices{};
    std::array<std::uint64_t,unsigned(Cue::Count)> nextTime{};
    std::uint64_t retryAfter{};
    unsigned random=317;
    bool muted{};
    float master=1, effects=1, ui=1, ambience=1, music=1;
    bool onTitle{};
    Playlist title{Playlist::FullRate};
    MissionScore score;
    Recordings recordings;
    bool musicActive() const;

    // A single short stereo return shared by all guns. Never resized in playback.
    static constexpr unsigned ringSize=16384;
    std::vector<std::array<float,2>> echoes=std::vector<std::array<float,2>>(ringSize);
    unsigned cursor{}, echoFrames{};

    RadioBank bank;
    RadioCaptions captions;
    void startLine(Line line,std::uint64_t now);
    void silenceRadio(std::uint64_t now);
    float speech=.85f;
    struct {
        Line current=Line::Count, pending=Line::Count;
        Line alert=Line::Count, construction=Line::Count;
        unsigned frame{}, gap{};
        float duck{};
        unsigned seed=9443;
        float hiss{};
    } radio;

    bool play(Cue cue,float pan,float volume,std::uint64_t now,Reflection reflection={},
              std::optional<float> endPan={});
    bool say(Line line,bool order,std::uint64_t now);
    bool mixRadio(float* stereo,unsigned frames);
    bool mixEffects(float* stereo,unsigned frames);
    void clearEchoes();
    bool mix(float* stereo,unsigned frames);
    void disconnect(std::uint64_t now);
    void mute(bool value);
};
} // namespace tc::sound
