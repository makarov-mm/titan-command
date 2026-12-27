#pragma once
#include "battle.hpp"
#include <unordered_map>
namespace tc {
class Exhibition {
public:
    explicit Exhibition(Arena sector);
    void advance(float seconds);
    Battle battle;
    Vec3 focus{};
    int serial[2]{};
private:
    std::unordered_map<int,int> born;
    float accumulator{};
    void step();
    void march(Unit&,float lane);
    void reinforce(int team,float back);
};
}
