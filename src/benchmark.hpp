#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace tc {
// Filled synchronously by the flip-model swapchain. A successful Present
// queues work and cannot by itself establish when that image reached a monitor.
struct BenchmarkSample {
    bool display{},memory{},dxgi{},occluded{},valid{};
    std::uint32_t image{},refresh{},sync{};
    std::int64_t qpc{};
    std::uint64_t localBytes=UINT64_MAX;
};

// Fixed memory even during an overnight run. 0.1 ms bins up to 2 s,
// with an exact maximum for longer stalls.
struct FrameTimes {
    std::vector<unsigned> bins=std::vector<unsigned>(20001);
    unsigned count{};
    double sum{},maximum{};
    void add(double ms) {
        if(!(ms>0.) || !std::isfinite(ms)) return;
        ++bins[std::size_t(std::min(20000.,std::round(ms*10.)))];
        ++count;
        sum+=ms;
        maximum=std::max(maximum,ms);
    }
    double percentile(unsigned p) const {
        const auto rank=(std::uint64_t(count)*p+99)/100;
        std::uint64_t n{};
        for(std::size_t i=0;i<bins.size();++i)
            if((n+=bins[i])>=rank) return double(i)/10.;
        return 0.;
    }
    double fps() const { return sum>0.?1000.*count/sum:0.; }
};

struct DisplayCadence {
    // SyncQPCTime timestamps SyncRefreshCount. It does not necessarily
    // timestamp PresentRefreshCount. Match the refresh indices explicitly
    // and never invent a timestamp for a refresh DXGI didn't sample.
    struct Clock {std::uint32_t sync{};std::int64_t qpc{};};
    std::array<Clock,64> clocks{};
    struct Present {std::uint32_t image{},refresh{};};
    std::array<Present,64> pending{};
    unsigned head{},tail{};
    Present last{},matched{};
    std::int64_t lastQpc{};
    bool tracking{},available{};
    unsigned observed{},unobserved{},missedRefresh{},occluded{},disjoint{},unmatched{};
    FrameTimes intervals;
    void reset() {
        clocks.fill({});
        head=tail=0;
        tracking=false;
        lastQpc=0;
    }
    void poll(const BenchmarkSample& s,std::int64_t hz) {
        if(!s.dxgi || hz<=0) return;
        available=true;
        if(!s.valid || s.occluded || s.qpc<=0) {
            if(s.occluded) ++occluded;
            else ++disjoint;
            reset();
            return;
        }
        // Handle a reset in addition to DXGI_ERROR_FRAME_STATISTICS_DISJOINT.
        if(tracking && (s.image<last.image || s.refresh<last.refresh)) {
            ++disjoint;
            reset();
        }
        clocks[s.sync%clocks.size()]={s.sync,s.qpc};
        if(!tracking || s.image!=last.image) {
            if(tracking) {
                const auto delta=s.image-last.image;
                if(delta>1) unobserved+=delta-1; // A polling gap need not be a dropped image.
                if(delta==1 && s.refresh>last.refresh) missedRefresh+=s.refresh-last.refresh-1;
            }
            last={s.image,s.refresh};
            tracking=true;
            ++observed;
            if(tail-head==pending.size()) { ++head; ++unmatched; }
            pending[tail++%pending.size()]=last;
        }
        while(head!=tail) {
            const auto p=pending[head%pending.size()];
            if(p.refresh>s.sync) break;
            ++head;
            const auto& c=clocks[p.refresh%clocks.size()];
            if(c.sync!=p.refresh || !c.qpc) { ++unmatched; continue; }
            if(lastQpc && p.image==matched.image+1 && p.refresh>matched.refresh && c.qpc>lastQpc)
                intervals.add(1000.*double(c.qpc-lastQpc)/double(hz));
            lastQpc=c.qpc;
            matched=p;
        }
    }
};
} // namespace tc
