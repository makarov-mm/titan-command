#pragma once

#include "battle.hpp"
#include "core/random.hpp"

namespace tc {
// Offsets are measured in the slewing head's frame. The gun points along -Z
// before elevation. Both the renderer and the simulation use these hardpoints.
inline constexpr Vec3 batteryPivot(Structure type) {
    if (type==Structure::Missile) return {0,5.86f,-.25f};
    if (type==Structure::Cannon) return {0,5.1f,-1.33f};
    if (type==Structure::RotaryBattery) return {0,5.24f,-.36f};
    if (type==Structure::Flak) return {0,4.28f,-.45f};
    if (type==Structure::LaserTower) return {0,6.18f,-.21f};
    return {0,5.f,-1.34f};
}

inline constexpr float batteryRestPitch(Structure type) {
    if (type==Structure::Flak) return .34f;
    if (type==Structure::RotaryBattery) return .29f;
    if (type==Structure::LaserTower) return .18f;
    return type==Structure::Missile?.52f:type==Structure::Cannon?.14f:0.f;
}

inline constexpr Vec3 barrelTip(Structure type,float side,float x=0,float y=0) {
    if (type==Structure::FlameTurret) return {0.f,0.f,-4.65f};
    if (type==Structure::Missile) return {side*1.91f+x*.57f,y*.57f,-2.66f};
    if (type==Structure::Cannon) return {0,0,-7.81f};
    if (type==Structure::RotaryBattery) return {side*1.66f,0,-3.52f};
    if (type==Structure::Flak) return {0,0,-3.96f};
    if (type==Structure::LaserTower) return {0,0,-3.17f};
    return {side*1.04f,0,-3.87f};
}

inline titan::Mat4 barrelPose(Structure type,float pitch,float recoil) {
    // Machine guns return to battery within one burst interval.
    const bool rapid=type==Structure::Turret || type==Structure::RotaryBattery;
    const float kick=rapid?std::max(0.f,(recoil-.6f)*2.5f):recoil;
    const float stroke=rapid?.33f:type==Structure::Cannon?.84f:type==Structure::Flak?.59f:.12f;
    return toMat4(titan::Quat::axisAngle({1,0,0},pitch),batteryPivot(type))*
           titan::Mat4::translation({0,0,stroke*kick*kick});
}

inline Vec3 batteryMuzzle(const Building& b,int tick) {
    const auto tube=titan::hash32(b.id,tick);
    const auto tip=barrelTip(b.type,tube&1?1.f:-1.f,tube&2?1.f:-1.f,tube&4?1.f:-1.f);
    const auto head=toMat4(titan::Quat::axisAngle({0,1,0},-b.yaw),b.pos);
    return transformPoint(head*barrelPose(b.type,b.pitch,b.recoil),tip);
}
} // namespace tc
