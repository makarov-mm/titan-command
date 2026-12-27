#pragma once

#include "layout.hpp"

namespace titan {

struct WorldData;
void buildArena(WorldData& world, Arena arena = Arena::Pier);

// Largest safe fraction of the chase camera boom at the arena boundary.
float arenaCameraLimit(Vec3 root, Vec3 offset, Arena arena = Arena::Pier);

} // namespace titan
