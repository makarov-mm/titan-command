#pragma once
#include "battle.hpp"

namespace tc {
// The boat rolls under a stabilized turret. Recoil and elevation affect only
// the gun cradle, so the projectile and the visible muzzle share a transform.
struct GunboatPose { titan::Mat4 hull, mount, barrels; };
inline constexpr float gunSpacing=.46f, gunLength=3.28f;

inline GunboatPose gunboatPose(const Unit& u,float time) {
    using namespace titan;
    const float clock=time+.19f*u.id;
    const float speed=smoothstep(.04f,2.f,length(u.velocity));
    const auto origin=u.pos+Vec3{0,.095f*titan::syncmath::sin(clock*2.5f)-.16f,0};
    const auto hull=toMat4(Quat::axisAngle({0,1,0},-u.baseYaw),origin)*
                    toMat4(Quat::axisAngle({1,0,0},.035f*speed+.018f*titan::syncmath::sin(clock*2.15f)),{})*
                    toMat4(Quat::axisAngle({0,0,1},.035f*titan::syncmath::sin(clock*1.73f)),{});
    const auto mount=toMat4(Quat::axisAngle({0,1,0},-u.yaw),transformPoint(hull,{0,2.59f,-2.65f}));
    const auto barrels=mount*toMat4(Quat::axisAngle({1,0,0},u.pitch),{0,.54f,0})*
                       Mat4::translation({0,0,u.recoil*.19f});
    return {hull,mount,barrels};
}
inline Vec3 gunboatMuzzle(const Unit& u,float time) {
    const auto barrels=gunboatPose(u,time).barrels;
    const float side=(u.id+int(time*2))&1 ? 1.f : -1.f;
    return transformPoint(barrels,{gunSpacing*side,0,-gunLength});
}
} // namespace tc
