#pragma once
#include "backend.hpp"

namespace tc {
// Windows traces inline in the scene pass. Its pixel budget controls
// both shading and ray queries. HUD and swapchain stay native.
class AdaptiveResolution {
    static constexpr unsigned budgets[]{518400,640000,900000,1250000,1650000,2100000,2800000};
    static constexpr unsigned initial=3;
    unsigned level=initial, measured{},slow{},fast{};
    post::Extent display{1,1};
    int minimum=60;
public:
    bool setMinimum(int percent) {
        percent=std::clamp(percent,40,100);
        if(minimum==percent) return false;
        const auto before=world();
        minimum=percent;
        clearSamples();
        const auto after=world();
        return before.width!=after.width || before.height!=after.height;
    }
    void clearSamples() { measured=slow=fast=0; }
    void reset(unsigned width,unsigned height) {
        display={width,height};
        level=initial;
        clearSamples();
    }
    post::Extent world() const {
        const double scale=std::clamp(std::sqrt(budgets[level]/(double(display.width)*display.height)),minimum*.01,1.);
        const auto size=[&](unsigned n) {return std::max(1u,unsigned(std::lround(scale*n)));};
        return {size(display.width),size(display.height)};
    }
    unsigned shadow() const { return level<initial?shadowSize/2:shadowSize; }
    // Measure GPU work only. Require sustained headroom for an increase
    // and ignore isolated misses instead of accumulating them indefinitely.
    bool sample(double ms) {
        if(!std::isfinite(ms) || ms<=0.) return false;
        slow+=ms>15.4;
        fast+=ms<10.8;
        ++measured;
        const bool overloaded=slow>=3 && slow*6>=measured;
        if(measured<90 && !overloaded) return false;
        const auto before=world();
        const auto previousShadow=shadow();
        if(overloaded) level-=std::min(level,ms>25.?2u:1u);
        else if(fast>=83 && level+1<std::size(budgets) &&
                (before.width<display.width || before.height<display.height || level<initial)) ++level;
        clearSamples();
        const auto next=world();
        return before.width!=next.width || before.height!=next.height || previousShadow!=shadow();
    }
};
} // namespace tc
