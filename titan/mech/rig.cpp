#include "mech/skeleton.hpp"
#include "mech/locomotion.hpp"

namespace titan {

RigPose animateRig(int model, const RigInput& v) {
    using namespace mech;
    RigPose pose;
    auto& m = pose.parts;
    locomotion(pose, model, v);

    // Independent traverse keeps the firing axis on the reticle when the
    // carriage slews under the platform. Only the hull follows the roll.
    const float fall = smoothstep(.44f, 1.27f, v.death);
    const float active = 1.f - smoothstep(.01f,.51f,v.death);
    const float gait = v.kit.drive==2 ? 0.f : smoothstep(0.f,1.9f,length(v.velocity))*active;
    const float deckKick = saturate((v.recoil + v.recoilRight)*.5f)*active;
    const float jolt = saturate(v.heavyRecoil)*active;
    const float hit = saturate(v.hurt)*active;
    const float lean = -.035f*gait + .015f*deckKick + .064f*hit + .053f*jolt - .56f*fall;
    const float roll = -.032f*titan::syncmath::sin(v.phase)*gait - .067f*hit + .17f*fall;
    const Vec3 origin = transformPoint(m[Pelvis], {0, 1.13f, 0});
    const Mat4 level = T(origin)*ry(-v.yaw);
    const Mat4 deck = level * rz(roll) * rx(lean);
    m[Chest] = deck;
    m[Head] = deck * T(SensorCenter) * rx(.34f*v.pitch*active);
    const auto hide = [&](int id) { pose.visible &= ~(1ull << id); };
    const bool artillery = v.kit.secondary == 1;
    for (int i=0;i<2;++i) {
        const float side=i ? 1.f : -1.f;
        const bool laser=(i ? v.kit.right : v.kit.left) == 1;
        const float kick=saturate(i ? v.recoilRight : v.recoil)*active;
        const Vec3 pin=transformPoint(deck,{GunOffset*side,1.45f,-.29f});
        const float elevation = v.pitch*active + .063f*hit - .4f*fall;
        const Mat4 mount = T(pin) * ry(-v.yaw) * rx(elevation);
        m[PrimaryL+i] = mount;
        // Six bores line up again after one sixth of a turn. Left and right
        // assemblies spin in opposite directions to cancel torque.
        m[DrumL+i] = mount * T(Z*(.28f*kick)) * rz(side*kick*(kPi<float>/3));
        m[LaserL+i] = mount * T(Z*(.061f*kick));
        hide((laser ? DrumL : LaserL)+i);
        (i ? pose.gun : pose.gunLeft) = laser ?
            transformPoint(m[LaserL+i],LaserTip) : transformPoint(m[DrumL+i],GunTip);
    }
    const Vec3 trunnion = transformPoint(deck,RackPivot);
    const float pitch = artillery ? std::clamp(v.elevation,-.05f,1.42f) :
                        .12f + std::clamp(.65f*v.pitch,-.116f,.26f);
    m[Rack] = T(trunnion) * ry(-v.yaw) * rx(pitch*active - .34f*fall);
    m[Pods] = m[Rack];
    m[Breech] = m[Rack];
    m[Tube] = m[Rack] * T(Z*(.88f*jolt));
    if (artillery) {
        hide(Pods);
        pose.missile = transformPoint(m[Tube],ShellTip);
    } else {
        hide(Breech);
        hide(Tube);
        pose.missile = transformPoint(m[Pods],RocketTip);
    }
    return pose;
}
}  // namespace titan
