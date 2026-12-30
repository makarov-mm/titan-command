// Optional headless Windows benchmark. See docs/stress.md for the workload.
#include "battle.hpp"

#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <optional>
#include <string_view>
#include <vector>

namespace {
using namespace tc;
using Clock=std::chrono::steady_clock;
using Milliseconds=std::chrono::duration<double,std::milli>;
constexpr double mib=1024.*1024.;

struct Options {
    int arena=int(Arena::Industrial);
    int rounds{},seconds{},roundSeconds=360,limitMiB{};
};

void usage() {
    std::fprintf(stderr,
        "simulation_stress [--arena industrial|all|CODE] [--rounds N | --seconds N]\n"
        "                  [--round-seconds 360] [--max-private-mib N]\n"
        "Times are in wall seconds except --round-seconds (game time). CSV goes to stdout.\n"
        "Arena codes:");
    for(auto code:titan::arenaCodes) std::fprintf(stderr," %s",code.data());
    std::fputc('\n',stderr);
}

bool options(int argc,char** argv,Options& o) {
    for(int i=1;i<argc;i+=2) {
        if(i+1==argc) return false;
        const std::string_view key=argv[i],value=argv[i+1];
        if(key=="--arena") {
            const auto& codes=titan::arenaCodes;
            const auto it=std::find(codes.begin(),codes.end(),value);
            if(it==codes.end() && value!="all") return false;
            o.arena=it==codes.end()?-1:int(it-codes.begin());
            continue;
        }
        int n{};
        const auto end=value.data()+value.size();
        const auto result=std::from_chars(value.data(),end,n);
        if(result.ec!=std::errc{} || result.ptr!=end || n<1) return false;
        if(key=="--rounds") o.rounds=n;
        else if(key=="--seconds") o.seconds=n;
        else if(key=="--round-seconds" && n<=3600) o.roundSeconds=n;
        else if(key=="--max-private-mib") o.limitMiB=n;
        else return false;
    }
    if(!o.rounds && !o.seconds) o.rounds=o.arena<0?titan::arenaCount:1;
    return !o.rounds || !o.seconds;
}

Skirmish workload() {
    auto s=preset(8);
    s.difficulty.fill(Difficulty::Hard);
    for(int i=0;i<s.players;++i) {
        s.doctrine[i]=Doctrine(i%3);
        s.tactic[i]=Tactic(i%int(Tactic::Count));
    }
    return s;
}

struct Memory {
    double committed{},roundPeak{},working{},processPeak{};
    DWORD handles{};

    bool sample(int limitMiB) {
        PROCESS_MEMORY_COUNTERS_EX info{};
        const auto process=GetCurrentProcess();
        if(!GetProcessMemoryInfo(process,reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&info),sizeof(info)) ||
           !GetProcessHandleCount(process,&handles)) {
            std::fprintf(stderr,"Windows process counters failed (%lu).\n",GetLastError());
            return false;
        }
        committed=double(info.PrivateUsage)/mib;
        roundPeak=std::max(roundPeak,committed);
        working=double(info.WorkingSetSize)/mib;
        processPeak=double(info.PeakWorkingSetSize)/mib;
        if(limitMiB && committed>limitMiB) {
            std::fprintf(stderr,"Private commit %.2f MiB exceeds %d MiB.\n",committed,limitMiB);
            return false;
        }
        return true;
    }
};

// A cheap repeatability check. Protocol tests separately compare turn fingerprints.
struct Result {
    int ticks,winner,kills,built;
    std::size_t units,buildings;
    bool operator==(const Result&) const = default;
};

int run(const Options& o) {
    const auto rules=workload();
    const int limit=o.roundSeconds*tickRate;
    std::array<std::optional<Result>,titan::arenaCount> previous{};
    Battle b;
    std::vector<double> samples;
    samples.reserve(limit);
    std::cout<<"round,arena,wall_s,complete,ticks,reset_ms,steps_ms,mean_ms,p95_ms,p99_ms,worst_ms,"
                "late_ticks,peak_units,peak_buildings,peak_effects,units,buildings,built,kills,winner,"
                "private_mib,round_peak_private_mib,working_mib,process_peak_working_mib,handles\n"
             <<std::fixed<<std::setprecision(4)<<std::flush;
    const auto start=Clock::now();
    const auto deadline=o.seconds?start+std::chrono::seconds(o.seconds):Clock::time_point::max();
    for(std::int64_t round=0;(!o.rounds || round<o.rounds) && Clock::now()<deadline;++round) {
        const int index=o.arena<0?int(round%titan::arenaCount):o.arena;
        const auto before=Clock::now();
        b.reset(Arena(index),rules);
        b.autoplay.fill(true);
        const double reset=Milliseconds(Clock::now()-before).count();
        if(b.settings.players!=8) {
            std::fprintf(stderr,"Expected an eight-player map.\n");
            return 1;
        }
        Memory mem;
        if(!mem.sample(o.limitMiB)) return 1;
        samples.clear();
        double total=0;
        int late=0;
        auto units=b.units.size(),buildings=b.buildings.size(),effects=b.effects.size();
        while(b.ticks<limit && b.winner<0) {
            const auto begin=Clock::now();
            b.step();
            const auto end=Clock::now();
            const double elapsed=Milliseconds(end-begin).count();
            samples.push_back(elapsed);
            total+=elapsed;
            late+=elapsed>1000./tickRate;
            units=std::max(units,b.units.size());
            buildings=std::max(buildings,b.buildings.size());
            effects=std::max(effects,b.effects.size());
            if(end>=deadline) break;
            if(b.ticks%(5*tickRate)==0 && !mem.sample(o.limitMiB)) return 1;
        }
        if(samples.empty() || !mem.sample(o.limitMiB)) return 1;
        Result result{b.ticks,b.winner,0,0,b.units.size(),b.buildings.size()};
        for(const auto& stats:b.stats) {
            result.kills+=stats.kills;
            result.built+=stats.built;
        }
        const bool complete=b.ticks==limit || b.winner>=0;
        std::sort(samples.begin(),samples.end());
        const auto percentile=[&](unsigned p) {return samples[(samples.size()*p-1)/100];};
        const double wall=std::chrono::duration<double>(Clock::now()-start).count();
        std::cout<<round+1<<','<<titan::arenaCodes[index]<<','<<wall<<','<<complete<<','<<b.ticks
                 <<','<<reset<<','<<total<<','<<total/double(samples.size())
                 <<','<<percentile(95)<<','<<percentile(99)<<','<<samples.back()<<','<<late
                 <<','<<units<<','<<buildings<<','<<effects<<','<<result.units<<','<<result.buildings
                 <<','<<result.built<<','<<result.kills<<','<<result.winner<<','<<mem.committed
                 <<','<<mem.roundPeak<<','<<mem.working<<','<<mem.processPeak<<','<<mem.handles
                 <<'\n'<<std::flush;
        if(!std::cout) {
            std::fprintf(stderr,"Cannot write benchmark CSV.\n");
            return 1;
        }
        if(!complete) break;
        if(previous[index] && *previous[index]!=result) {
            std::fprintf(stderr,"Repeated %s round ended with different totals.\n",titan::arenaCodes[index].data());
            return 1;
        }
        previous[index]=result;
    }
    return 0;
}
} // namespace

int main(int argc,char** argv) {
    if(argc==2 && std::string_view(argv[1])=="--help") {usage();return 0;}
    Options o;
    if(!options(argc,argv,o)) {usage();return 2;}
    return run(o);
}
