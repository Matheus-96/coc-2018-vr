// Joins the hands to the body: where the shoulders are, and the elbow that takes
// each arm from there to its wrist. See docs/bracos.md.
//
// All of it in one space, with Unreal's axes: Z is up.
#pragma once

#include "body.hpp"
#include "math.hpp"

#include <array>

namespace coc {

inline constexpr int kLeft = 0, kRight = 1; // of anything there are two of
inline constexpr float kTwistShare = 0.8f; // of the turn of the wrist, that the forearm takes

struct Shoulders {
    std::array<Vec3, 2> at;
    Quat chest; // forward, right and up
    Vec3 body; // where to hide the rest of the body: behind the back
    float size = 1; // of the arms
};

// Under the head. The chest faces as the body does, as far as a neck can turn.
Shoulders shoulders_under(Pose head, Quat body, float units_per_meter);

// The bones point with their X at the next one and bend around their Z, from X
// to Y, in both arms.
struct Arm {
    Vec3 shoulder, elbow;
    Quat upper, fore;
    Quat twisted; // the forearm, at the wrist
};

// The wrist is always where it was asked for, and no bone changes its length: a
// shoulder too far from it, or too close, gives way.
Arm solve_arm(Vec3 shoulder, Vec3 wrist, Quat hand, float upper, float fore, Quat chest, int side);

} // namespace coc
