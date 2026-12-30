#pragma once
#include "layout.hpp"

namespace titan {
// Inner battlefields share terrain with their parent districts. Keep their
// build sites and objective approaches clear when generating the landscape.
inline constexpr std::array<Vec3,2> cutStarts{{
    {-210,0,180},{210,0,-170}
}};
inline constexpr std::array<Vec3,5> cutDrills{{
    {-140,0,0},{0,0,150},{-20,0,0},{0,0,-150},{100,0,0}
}};
inline constexpr std::array<Vec3,8> cutOres{{
    {-120,0,190},{120,0,-160},{-190,0,100},{210,0,-50},{-220,0,-160},{200,0,180},{-120,0,-80},{50,0,80}
}};
inline constexpr std::array<Vec3,4> basinStarts{{
    {200,0,330},{270,0,-310},{-340,0,320},{-350,0,-310}
}};
inline constexpr std::array<Vec3,5> basinDrills{{
    {-200,0,0},{0,0,200},{-40,0,0},{10,0,-200},{240,0,0}
}};
inline constexpr std::array<Vec3,12> basinOres{{
    {110,0,340},{170,0,-300},{-290,0,350},{-260,0,-260},{150,0,200},{260,0,-190},{-300,0,200},{-350,0,-190},{-80,0,100},{100,0,-100},{-170,0,-30},{130,0,40}
}};
} // namespace titan
