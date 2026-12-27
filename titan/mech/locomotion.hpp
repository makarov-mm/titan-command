#pragma once
#include "mech/foundry.hpp"

namespace titan::mech {

void driveGeometry(Tool& tool, Link part);
void locomotion(RigPose& pose, int model, const RigInput& v);

// The wheel pitch radius and the step of its eighteen shoes also set the
// length of the straight run. One complete lap closes without a fractional pad.
inline constexpr float SprocketRadius = 1.05f;
inline constexpr int Teeth = 18;
inline constexpr float Pitch = 2.f * kPi<float> * SprocketRadius / Teeth;
inline constexpr float HalfRun = 8.5f * Pitch;
inline constexpr float TrackGauge = 2.5f * SprocketRadius;
inline constexpr float AxleHeight = 1.25f;
inline constexpr Vec3 CuffTop{0,-1.06f,-.83f};
inline constexpr Vec3 CuffBottom{0,.74f,-1.35f};
}  // namespace titan::mech
