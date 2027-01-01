#pragma once
#include "profile.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>

namespace tc {
// Only change settings that take effect immediately on every backend.
// Measurements never change the user's saved choice of API, RT or frame cap.
struct QualitySettings {
    bool shadows, reflections, effects;
    static QualitySettings read(const Preferences& p) {
        return {p.shadows,p.reflections,p.fullEffects};
    }
    void apply(Preferences& p) const {
        p.shadows=shadows;
        p.reflections=reflections;
        p.fullEffects=effects;
    }
    bool operator==(const QualitySettings&) const = default;
};

struct QualityTest {
    using Clock=std::chrono::steady_clock;
    enum class State { Idle, Testing, Review, Applied };
    State state=State::Idle;
    bool running() const { return state==State::Testing; }
    bool open() const { return state!=State::Idle; }
    static constexpr QualitySettings presets[]={{true,true,true},{true,true,false},{false,false,false}};
    static constexpr int count=int(std::size(presets)), warmup=12, samples=72;
    static constexpr int total=count*(warmup+samples);
    struct Result { double fps{},p90{}; };
    std::array<Result,count> results{};
    QualitySettings previous{};
    int pass{},frames{},target=60,recommended{};
    int width{},height{};
    Clock::time_point last{};
    std::array<double,samples> intervals{};
    double elapsed{};
    bool restart{};
    int lighting=-1;
    // A renderer may fall back to raster without rebuilding the device.
    // The entire comparison needs to use a single lighting path.
    void observeLighting(bool rt) {
        if(lighting>=0 && lighting!=int(rt)) interrupt();
        lighting=int(rt);
    }
    int progress() const { return 100*(pass*(warmup+samples)+frames)/total; }
    void begin(const Preferences& p) {
        *this={};
        state=State::Testing;
        previous=QualitySettings::read(p);
        if(p.fpsLimit>0) target=std::min(60,p.fpsLimit);
        restart=true;
    }
    // A synchronized swapchain can pace at exactly 60 or 30 Hz. Allow a
    // small amount of scheduler jitter when evaluating those intervals.
    static bool meets(Result r,int hz) {
        return r.fps>=.97*hz && r.p90<=1050.0/hz;
    }
    int choose() const {
        for(int i=0;i<count;++i) if(meets(results[i],target)) return i;
        // Below target, account for sustained throughput as well as stalls.
        // Keep the higher detail level if the difference is within 3%.
        const auto cost=[](Result r) { return .6*(1000./r.fps)+.4*r.p90; };
        int best=0;
        for(int i=1;i<count;++i)
            if(cost(results[i])<cost(results[best])*.97) best=i;
        return best;
    }
    // Called after presentation. No wall-clock time in the simulation.
    bool presented(Clock::time_point now) {
        if(!running() || restart) return false;
        const double ms=std::chrono::duration<double,std::milli>(now-last).count();
        last=now;
        if(++frames<=warmup) return false;
        if(!std::isfinite(ms) || ms<=0) { restart=true; return false; }
        const int n=frames-warmup;
        intervals[n-1]=ms;
        elapsed+=ms;
        // Bound very slow runs (including software rendering).
        if(n<samples && (n<12 || elapsed<3000.)) return false;
        std::sort(intervals.begin(),intervals.begin()+n);
        results[pass]={1000.*n/elapsed,intervals[(n*9+9)/10-1]};
        frames=0;
        elapsed=0;
        if(++pass==count) {
            recommended=choose();
            state=State::Review;
        } else restart=true;
        return true;
    }
    void interrupt() {
        if(running()) restart=true;
    }
};
} // namespace tc
