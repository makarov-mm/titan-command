#pragma once

#include "battle.hpp"
#include "radio_lines.hpp"
#include <span>
#include <unordered_map>

namespace tc {
enum class Call { Select, Move, Attack, AttackMove, Stop, Gather, Repair, Capture, Heal,
                  Rebuild, Garrison, Board, Unload, Deploy, Pack, Mine, Service, Refit,
                  Ready, Hurt, Repeat, Count };
enum class Report { Rescue, Emergency, Damage, Production, Mining, Sortie, Objective, Encircled, Kill, Count };

// Presentation state only. The simulation never consults speech timers or choices.
class Radio {
public:
    Line reply(const Unit& u,Call call,float now);
    Line report(Line line,Report event,float now);
    Line observe(const Battle& battle,float now);
    static Line construction(Structure site);
    Line dispatch(Line line,float now);
    bool outage{},storageFull{};
    Line last() const { return lastLine; }
private:
    struct Watch {
        bool surrounded{},critical{},emergency{},loaded{},holding{},rich{},full{},announceReload{};
        int bombs{},seen{},pad=-1,nearPadSince{};
    };
    std::unordered_map<int,Watch> watches;
    std::array<float,int(Report::Count)> nextReport{};
    std::array<std::array<unsigned,int(Call::Count)>,6> variant{};
    unsigned emergencyCycle{},rescueCycle{},ringCycle{},killCycle{};
    float nextFunds{},nextStorage{},nextAlarm{};
    Line lastLine=Line::Count;
    float nextInput{},nextSelect{},quietUntil{},lastSelect=-10.f,nextJoke{};
    int repeated{},lastId=-1;
    Line pick(const Unit& u,Call call);
};
} // namespace tc
