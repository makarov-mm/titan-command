#include "audio.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <new>
#include <system_error>
#include <thread>

#pragma comment(lib, "winmm.lib")

namespace tc {
namespace {

constexpr unsigned rate = 48000;
using Block = std::array<std::int16_t, 256 * 2>;

struct Profile {
    float seconds, level;
    unsigned gapMs;
};

// Suppress duplicate transients when a formation fires on the same tick.
constexpr Profile profiles[] = {
    { .08f, .14f, 35 }, { .13f, .16f, 45 }, { .19f, .15f, 90 }, // Select, Order, Invalid
    { .12f, .16f, 45 }, { .29f, .18f, 90 },                      // Queue, Ready
    { .26f, .13f, 55 }, { .29f, .11f, 84 }, { .85f, .18f, 135 }, // Gun, Laser, Shell
    { 1.4f, .21f, 170 }, { .44f, .19f, 180 },                    // Explosion, Captured
    { .83f, .21f, 600 }, { 1.2f, .22f, 600 }                     // Victory, Defeat
};
static_assert(std::size(profiles) == unsigned(Cue::Defeat) + 1);

struct Voice {
    Cue cue{};
    float left{}, right{}, pitch{}, low{};
    unsigned frame{}, length{}, seed{};

    // Chassis resonance and filtered noise follow the weapon design of Titan
    // Rivals. The command deck uses relay clicks, scanner sweeps and servos.
    float sample() {
        const float t = float(frame) * pitch / float(rate);
        seed = 1664525u * seed + 1013904223u;
        const float noise = float(seed >> 8) * (2.f / 16777216.f) - 1.f;
        low += .037f * (noise - low);
        const float rise = std::min(1.f, float(frame) / 35.f);
        const float tail = std::min(1.f, float(length - frame) / 320.f);
        ++frame;
        using std::sin;
        using std::exp;
        const float click = (.6f * noise + sin(4800*t)) * exp(-160*t);
        float s{};
        switch (cue) {
        case Cue::Select:   s = click + .52f*sin(7900*t)*exp(-59*t); break;
        case Cue::Order:    s = click + .6f*sin(t*(4700+13300*t))*exp(-31*t); break;
        case Cue::Invalid:  s = (.12f*noise + .72f*sin(1280*t + 1.5f*sin(227*t)))*exp(-14*t); break;
        case Cue::Queue:    s = click + (3*low + .53f*sin(1700*t))*exp(-40*t); break;
        case Cue::Ready:    s = click + (.62f*sin(8100*t/(1+3*t)) + .15f*noise)*exp(-13*t); break;
        case Cue::Gun:
            s = (4*low + .94f*sin(380*t+5*sin(58*t)))*exp(-22*t) + noise*exp(-67*t);
            break;
        case Cue::Laser:
            s = (.95f*sin(7500*t/(1+5*t)+2*sin(810*t)) + .12f*noise)*exp(-18*t);
            break;
        case Cue::Shell:
            s = (5.8f*low + .68f*sin(285*t+6*sin(49*t)))*exp(-6*t) + noise*exp(-25*t);
            break;
        case Cue::Explosion:
            s = (5.1f*low + .68f*sin(235*t+2*sin(83*t)))*exp(-3.3f*t) + noise*exp(-26*t);
            break;
        case Cue::Captured:
            s = click + (.48f*sin(t*(1650+7200*t) + .75f*sin(316*t)) + low)*exp(-9*t);
            break;
        case Cue::Victory:
            s = (4*low + .62f*sin(463*t/(1+2*t)))*exp(-7*t)
                + (.39f*sin(t*(1250+4880*t)) + .14f*noise)*t*15*exp(-8*t);
            break;
        case Cue::Defeat:
            s = (3.2f*low + .62f*sin(1760*t/(1+2*t) + 1.2f*sin(125*t)))*exp(-3.4f*t);
            break;
        }
        return s * rise * tail;
    }
};

// Keep the event and all memory visible to WinMM in one allocation. A
// delayed driver reset must never leave it pointing into a destroyed game.
struct Stream {
    HWAVEOUT device{};
    HANDLE done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    std::array<Block, 3> blocks{};
    std::array<WAVEHDR, 3> headers{};
    ~Stream() { if (done) CloseHandle(done); }

    bool close() {
        if (!device || waveOutReset(device) == MMSYSERR_INVALHANDLE) return true;
        for (auto& h : headers)
            if ((h.dwFlags & WHDR_PREPARED) && waveOutUnprepareHeader(device, &h, sizeof(h)) != MMSYSERR_NOERROR)
                return false;
        const auto result = waveOutClose(device);
        return result == MMSYSERR_NOERROR || result == MMSYSERR_INVALHANDLE;
    }
    static DWORD WINAPI finish(void* arg) {
        std::unique_ptr<Stream> pending(static_cast<Stream*>(arg));
        while (!pending->close()) Sleep(250);
        return 0;
    }
};

} // namespace

struct Audio::Impl {
    std::mutex mutex;
    std::array<Voice, 24> voices{};
    ULONGLONG nextTime[std::size(profiles)]{};
    ULONGLONG retryAfter{};
    unsigned random{317};
    bool muted{};
    HANDLE wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    std::jthread worker;

    Impl() {
        if (!wake) return;
        try {
            worker = std::jthread([this](std::stop_token stop) {
                while (!stop.stop_requested() && WaitForSingleObject(wake, INFINITE) == WAIT_OBJECT_0) {
                    if (stop.stop_requested()) return;
                    std::unique_ptr<Stream> stream(new (std::nothrow) Stream);
                    if (!stream) return;
                    pump(*stream, stop);
                    if (!stream->close()) {
                        auto* pending = stream.release();
                        if (!QueueUserWorkItem(Stream::finish, pending, WT_EXECUTELONGFUNCTION)) Stream::finish(pending);
                        return;
                    }
                    // A missing device can return. Discard its stale battle sounds.
                    std::lock_guard lock(mutex);
                    voices = {};
                    retryAfter = GetTickCount64() + 1000;
                }
            });
        } catch (const std::system_error&) {
            // Sound is optional on machines unable to create the worker.
        }
    }

    ~Impl() {
        if (worker.joinable()) {
            worker.request_stop();
            SetEvent(wake);
            worker.join();
        }
        if (wake) CloseHandle(wake);
    }

    bool mix(Block& block) {
        std::lock_guard lock(mutex);
        std::array<float, Block{}.size()> mixdown{};
        bool active = false;
        for (auto& v : voices) {
            if (v.frame >= v.length) continue;
            active = true;
            for (std::size_t i = 0; i < block.size() && v.frame < v.length; i += 2) {
                const float s = v.sample();
                mixdown[i] += s * v.left;
                mixdown[i + 1] += s * v.right;
            }
        }
        if (active)
            for (std::size_t i = 0; i < block.size(); ++i)
                block[i] = std::int16_t(30000 * std::tanh(mixdown[i]));
        return active;
    }

    void pump(Stream& s, const std::stop_token& stop) {
        WAVEFORMATEX format{WAVE_FORMAT_PCM, 2, rate, rate * 4, 4, 16, 0};
        if (!s.done || waveOutOpen(&s.device, WAVE_MAPPER, &format, reinterpret_cast<DWORD_PTR>(s.done),
                                  0, CALLBACK_EVENT) != MMSYSERR_NOERROR) return;
        const HANDLE events[]{wake, s.done};
        std::size_t next = 0;
        while (!stop.stop_requested()) {
            auto& h = s.headers[next];
            if (!(h.dwFlags & WHDR_PREPARED)) {
                h.lpData = reinterpret_cast<char*>(s.blocks[next].data());
                h.dwBufferLength = sizeof(Block);
                if (waveOutPrepareHeader(s.device, &h, sizeof(h)) != MMSYSERR_NOERROR) return;
            }
            const auto deadline = GetTickCount64() + 2000;
            while (h.dwFlags & WHDR_INQUEUE) {
                const auto now = GetTickCount64();
                if (now >= deadline || stop.stop_requested()) return;
                if (WaitForMultipleObjects(2, events, FALSE, DWORD(deadline - now)) > WAIT_OBJECT_0 + 1) return;
            }
            if (stop.stop_requested()) return;
            if (!mix(s.blocks[next])) {
                if (WaitForSingleObject(wake, INFINITE) != WAIT_OBJECT_0) return;
                continue;
            }
            if (waveOutWrite(s.device, &h, sizeof(h)) != MMSYSERR_NOERROR) return;
            next = (next + 1) % s.blocks.size();
        }
    }
};

Audio::Audio() : impl_(std::make_unique<Impl>()) {}
Audio::~Audio() = default;

void Audio::play(Cue cue, float pan, float volume) {
    auto& m = *impl_;
    const unsigned i = unsigned(cue);
    if (i >= std::size(profiles) || !std::isfinite(pan) || !(volume > 0) || !m.worker.joinable()) return;
    std::lock_guard lock(m.mutex);
    const auto now = GetTickCount64();
    if (m.muted || now < m.retryAfter || now < m.nextTime[i]) return;
    const Profile& p = profiles[i];
    pan = std::clamp(pan, -1.f, 1.f);
    const float gain = p.level * std::min(volume, 1.f);
    for (auto& v : m.voices) {
        if (v.frame < v.length) continue;
        m.random = 1664525u * m.random + 1013904223u;
        const bool weapon = cue >= Cue::Gun && cue <= Cue::Explosion;
        const float pitch = weapon ? .93f + .14f * float(m.random >> 16) / 65535.f : 1.f;
        v = {cue, gain * std::sqrt(1-pan), gain * std::sqrt(1+pan), pitch, 0, 0, unsigned(rate*p.seconds), m.random};
        m.nextTime[i] = now + p.gapMs;
        SetEvent(m.wake);
        break;
    }
}

void Audio::mute(bool value) {
    std::lock_guard lock(impl_->mutex);
    impl_->muted = value;
    if (value) impl_->voices = {};
}

} // namespace tc
