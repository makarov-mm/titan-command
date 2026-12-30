#include "mech/locomotion.hpp"
#include "arena/terrain.hpp"

namespace titan::mech {
namespace {
constexpr float tau = 2 * kPi<float>;

struct Step {
    Vec3 sole;
    float tilt;
};

// On the supporting half-cycle the foot goes backwards at chassis speed.
// Ease the return through an arc with zero vertical speed at contact.
Step stride(int index, float phase, Vec3 dir, float distancePerCycle, float gait, float crouch, bool heavy) {
    const float s = index ? 1.f : -1.f;
    const float t = wrap(phase / tau + index * .5f, 1.f);
    const float swing = saturate(2 * t - 1);
    const float plant = .25f - t + smoothstep(0.f, 1.f, swing);
    const float lift = sq(titan::syncmath::sin(kPi<float> * swing)) * gait;
    const float side = smoothstep(.34f, .95f, std::abs(dir.x));
    float dx = dir.x * plant * distancePerCycle;
    if (s * dx < 0.f) dx = s * std::max(-.47f, dx * s);
    const float lead = (.46f * (1.f - gait) + 1.02f * side) * s;
    const float width = Spread + (heavy ? .38f : 0.f);
    Vec3 p{width * s + dx + .15f * lift * s, (heavy ? .78f : 1.09f) * lift,
           dir.z * plant * distancePerCycle + lead - .26f};
    const float a = lift * titan::syncmath::cos(kPi<float> * swing) * dir.z * .37f;
    p.y += 1.45f * std::abs(a);
    return {lerp(p, {(width + .64f) * s, 0, .66f}, crouch), a * (1.f - crouch)};
}

// Project the running gear onto a local tangent while keeping the turret level.
Mat4 slopeFrame(Vec3 n) {
    const Vec3 right=normalize(cross(n,Z));
    return Mat4::fromBasis(right,n,cross(right,n),{});
}

Mat4 footFrame(int i, Step step,const RigInput& v,const Mat4& basis) {
    Mat4 tilt;
    if (hasTerrain(v.arena)) {
        const Vec3 p=transformPoint(basis,step.sole);
        step.sole.y+=groundHeight(v.arena,p)-v.pos.y;
        const Vec3 n=groundNormal(v.arena,p);
        tilt=slopeFrame({dot(basis.col[0].xyz(),n),n.y,dot(basis.col[2].xyz(),n)});
    }
    return T(step.sole) * tilt * ry(i ? -.096f : .096f) * rx(step.tilt);
}

void solveLeg(RigPose& pose, int foot, const Mat4& basis, const Vec3& ankle, bool heavy) {
    const float s = foot ? 1.f : -1.f;
    auto& m = pose.parts;
    const Vec3 right = transformVector(basis, X);
    const Vec3 hip = transformPoint(m[Pelvis], X * (s * HipOffset));
    const Mat4& sole = m[ShoeL + foot];
    (foot ? pose.rightFoot : pose.leftFoot) = transformPoint(sole, {});
    // A rear-facing rocker folds away from the hull. The pole only picks
    // the plane; both beams retain their manufactured lengths.
    const Vec3 axis = normalize(ankle - hip);
    const Vec3 pole = transformVector(basis, {(heavy ? .38f : .17f) * s, 0, 1});
    const Vec3 bend = normalize(rejectFrom(pole, axis));
    const float d = std::clamp(distance(ankle, hip), .24f, Femur + Tibia - .001f);
    const float along = .5f * (d + (sq(Femur) - sq(Tibia)) / d);
    const Vec3 knee = hip + axis * along + bend * std::sqrt(std::max(0.f, sq(Femur) - sq(along)));
    const Vec3 hinge = normalize(cross(bend, axis));
    const Mat4 thigh = linkFrame(hip, knee, hinge);
    const Mat4 shin = linkFrame(knee, ankle, hinge);
    m[ThighL + foot] = m[HeavyThighL + foot] = thigh;
    m[ShinL + foot] = m[HeavyShinL + foot] = shin;
    m[HeavyShoeL + foot] = sole;
    const Vec3 top = transformPoint(thigh, RamTop(s)), bottom = transformPoint(shin, RamBottom(s));
    const Vec3 socket = transformPoint(shin, CuffTop), cleat = transformPoint(sole, CuffBottom);
    m[CaseL + foot] = linkFrame(top, bottom, right);
    m[PlungerL + foot] = linkFrame(bottom, top, right);
    const Vec3 collar = (top + bottom)*.5f + normalize(top - bottom)*SleeveHalf;
    m[SleeveL + foot] = linkFrame(collar, bottom, right);
    m[HeelL + foot] = linkFrame(socket, cleat, right);
    m[RodL + foot] = linkFrame(cleat, socket, right);
}

void roll(RigPose& pose, const RigInput& v) {
    auto& m = pose.parts;
    const Vec3 n=groundNormal(v.arena,v.pos,3.5f);
    const auto base = T(v.pos) * ry(-v.baseYaw) * slopeFrame(transformVector(ry(v.baseYaw),n));
    m[Crawler] = base;
    m[Pelvis] = base * T(Y*3.15f);
    pose.leftFoot = transformPoint(base,-X*TrackGauge);
    pose.rightFoot = transformPoint(base,X*TrackGauge);
    for (int i=0; i<2; ++i) {
        const float side = i ? 1.f : -1.f;
        // The base turns independently of the turret. Differential steering
        // advances the outer belt and reverses the inner one on a pivot turn.
        const float angle = v.phase - side * v.baseYaw * (TrackGauge / SprocketRadius);
        const float offset = wrapDelta(angle*SprocketRadius, 0.f, Pitch);
        const Mat4 lane = base * T(X*(side*TrackGauge));
        m[BeltL+i] = lane * T(Z*offset);
        const Mat4 wheel = rx(-angle);
        m[IdlerL+i] = lane * T(Y*AxleHeight - Z*HalfRun) * wheel;
        m[DriveL+i] = lane * T(Y*AxleHeight + Z*HalfRun) * wheel;
        m[RollerL+i] = lane * T(Y*.91f) * rx(-2.f*angle);
    }
}
} // namespace

void locomotion(RigPose& pose, int model, const RigInput& v) {
    const bool tracked = v.kit.drive == 2, heavy = v.kit.drive == 1;
    // The slewing bearing is shared by all three bases. Heavy armor is
    // attached to the same chassis links and follows their solved poses.
    for (int i=ThighL; i<Chest; ++i) {
        const bool active = i>=Crawler ? tracked : i>=HeavyThighL ? heavy : !tracked;
        if (!active) pose.visible &= ~(1ull << i);
    }
    if (tracked) { roll(pose,v); return; }

    const Vec3 local = transformVector(ry(v.yaw), {v.velocity.x, 0, v.velocity.z});
    const float speed = length(local);
    const float sink = smoothstep(.12f, .92f, v.death);
    const float active = 1.f - smoothstep(.02f, .64f, v.death);
    const float gait = smoothstep(0.f, 1.85f, speed) * active;
    const float cycle = 11.f * std::min(1.f, .50f + speed / 22.f) * gait;
    const Vec3 direction = normalize(local, -Z);
    const float twist = -1.02f * direction.x * smoothstep(-.70f, .12f, -direction.z) * gait;
    const Vec3 groundDir = transformVector(ry(-twist), direction) * gait;
    const Mat4 basis = T(v.pos) * ry(twist - v.yaw);
    const float weight = titan::syncmath::sin(v.phase) * gait, swing = titan::syncmath::cos(v.phase) * gait;
    const float bounce = -titan::syncmath::sin(2 * v.phase + .94f) * gait;
    const float hit = saturate(v.hurt) * active;
    const float breathe = titan::syncmath::sin(v.time * 2.3f + float(model)) * active;
    const float drop = smoothstep(11.f, 21.f, speed) * active;
    const float jolt = titan::syncmath::sin(18.f*(v.death-.9f))*smoothstep(.83f,.97f,v.death)*(1.f-smoothstep(.97f,1.38f,v.death));
    const float ride = (heavy ? 5.86f : 6.17f) + .035f*breathe + (heavy ? .108f : .145f)*bounce;
    Vec3 pivot{-.22f * weight, ride - .14f*gait - .27f*drop - .18f*hit - .11f*v.heavyRecoil, 0.f};
    pivot.y = lerp(pivot.y, 3.11f + .14f * jolt, sink);

    // Keep both beams at full length when a long lateral step demands
    // that the yoke drop a little lower than the normal weight-transfer arc.
    const Mat4 belt = ry(swing * .115f) * rz(weight * .039f);
    std::array<Vec3,2> ankles;
    for (int i=0; i<2; ++i) {
        const auto step = stride(i, v.phase, groundDir, cycle, gait, sink, heavy);
        const Mat4 foot = footFrame(i,step,v,basis);
        pose.parts[ShoeL+i] = basis * foot;
        const Vec3 ankle = transformPoint(foot, Y * Ankle);
        ankles[i] = transformPoint(basis,ankle);
        const Vec3 hip = transformPoint(belt, X * (i ? HipOffset : -HipOffset));
        const Vec3 delta = ankle - hip - pivot;
        const float reach = std::sqrt(std::max(0.f, sq(Femur + Tibia - .022f) - sq(delta.x) - sq(delta.z)));
        pivot.y = std::min(pivot.y, ankle.y - hip.y + reach);
    }
    pose.parts[Pelvis] = basis * T(pivot) * belt;
    for (int i=0;i<2;++i) solveLeg(pose,i,basis,ankles[i],heavy);
}

} // namespace titan::mech
