#pragma once
#include "battle.hpp"

namespace tc {
// Only the active viewer's scouted details are embedded in Battle. Each
// other commander needs independent memory when their orders are applied.
struct SeatMemory {
    std::vector<int> otherOre;
    std::vector<unsigned char> gone;
    std::array<unsigned char,citySiteCount> stages{};
};
} // namespace tc
