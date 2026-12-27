#pragma once
#include "mech/rig.hpp"

namespace titan::mech {

// Film-space nomenclature is avoided here: L is always the machine's own left.
// Pairs must stay adjacent. The two halves of each ram have opposite pivots.
enum Link : int {
    Pelvis, ThighL, ThighR, ShinL, ShinR, ShoeL, ShoeR,
    CaseL, CaseR, PlungerL, PlungerR, HeelL, HeelR, RodL, RodR,
    SleeveL, SleeveR, HeavyThighL, HeavyThighR, HeavyShinL, HeavyShinR,
    HeavyShoeL, HeavyShoeR, Crawler, BeltL, BeltR, IdlerL, IdlerR,
    DriveL, DriveR, RollerL, RollerR,
    // Above the slew ring. Head is the internal sensor array in the glacis.
    Chest, Head, PrimaryL, PrimaryR, DrumL, DrumR, LaserL, LaserR,
    Rack, Pods, Breech, Tube, Count
};
static_assert(Count <= MechModel::maxParts);

constexpr Vec3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};
constexpr float Femur = 3.13f, Tibia = 3.36f, Ankle = 1.08f;
constexpr float HipOffset = 1.77f, Spread = 2.12f;
constexpr float GunOffset = 4.12f;
constexpr float SleeveHalf = .56f;
constexpr Vec3 SensorCenter{0, 1.61f, -2.62f};
constexpr Vec3 RackPivot{0, 4.41f, .42f};
constexpr Vec3 GunTip{0, 0, -4.46f};
constexpr Vec3 LaserTip{0, 0, -4.18f};
constexpr Vec3 RocketTip{0, 0, -1.60f};
constexpr Vec3 ShellTip{0, 0, -7.42f};
constexpr Vec3 HeelTop{0, -1.14f, .53f}, HeelBottom{0, .56f, 1.02f};
constexpr Vec3 RamTop(float s) { return {s * .856f, -1.17f, -.16f}; }
constexpr Vec3 RamBottom(float s) { return {s * .856f, -1.15f, -.13f}; }

inline Mat4 T(Vec3 v) { return Mat4::translation(v); }
inline Mat4 rx(float a) { return toMat4(Quat::axisAngle(X, a), {}); }
inline Mat4 ry(float a) { return toMat4(Quat::axisAngle(Y, a), {}); }
inline Mat4 rz(float a) { return toMat4(Quat::axisAngle(Z, a), {}); }

// Store the axes of a link explicitly to guarantee a rigid transform even at
// full reach. Its local +Y runs from the distal joint towards the parent.
inline Mat4 linkFrame(const Vec3& top, const Vec3& end, const Vec3& right) {
    const Vec3 y = normalize(top - end);
    const Vec3 z = normalize(cross(right, y), Z);
    return Mat4::fromBasis(cross(y, z), y, z, top);
}

}  // namespace titan::mech
