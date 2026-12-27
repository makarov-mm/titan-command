#pragma once

#include <memory>

namespace tc {

enum class Cue { Select, Order, Invalid, Queue, Ready, Gun, Laser, Shell, Explosion, Captured, Victory, Defeat };

// Pan runs from -1 (left) to +1 (right). Volume and mute affect only this mixer.
class Audio {
public:
    Audio();
    ~Audio();
    void play(Cue cue, float pan = 0, float volume = 1);
    void mute(bool value);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace tc
