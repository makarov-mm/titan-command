#pragma once

#include "radio_lines.hpp"
#include <memory>
#include <cstdint>
#include <optional>
#include <filesystem>

namespace tc {

enum class Cue { Select, Order, Invalid, Queue, Ready, Gun, Laser, Shell, Flame, Explosion, Captured, Victory, Defeat,
                 Rocket, Heavy, Collapse, Weld, Treads, Rotor, Ore, Surf, Wind, Hangar, Debit, Warning, Deploy,
                 Engine, Hydraulic, Suspension, Rain, Flyby, Count };

// Relative delay and direction of the strongest audible facade.
struct Reflection {
    float delay{}, pan{}, gain{};
};

// Pan runs from -1 (left) to +1 (right). Volume and mute affect only this mixer.
class Audio {
public:
    Audio();
    ~Audio();
    void play(Cue cue, float pan = 0, float volume = 1, Reflection reflection = {},
              std::optional<float> endPan = {});
    void mute(bool value);
#ifdef _WIN32
    // Keep the normal mixer and WASAPI cadence without playing a long test aloud.
    void startSilentBenchmark();
    std::uint64_t benchmarkAudioFrames() const;
#endif
    void levels(int master,int effects,int ui,int ambience,int music,int voices=85);
    void radioBank(const std::filesystem::path& path);
    void say(Line line,bool order=true);
    // Empty between reports. Translate the returned key in the current UI language.
    std::string_view subtitle() const;
    void clearRadio();
    void theme(const std::filesystem::path& path);
    void startMission();
    void menu(bool show);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace tc
