#include "arms.hpp"

#include <algorithm>
#include <cmath>

namespace coc {
namespace {

constexpr float kRadians = 0.0174532925f;
constexpr float kNeckTurn = 30; // degrees between the head and the chest
// Of a shoulder from the neck, in metres.
constexpr float kBehind = 0.08f, kAside = 0.17f, kBelow = 0.135f;
constexpr float kHiddenBehind = 0.33f; // of the neck too, for the rest of the body
constexpr float kStraightest = 0.995f; // of the length of the arm
constexpr float kNarrowest = 25; // degrees inside a bent elbow
constexpr float kElbowOut = 20; // degrees from straight down, with the hand ahead
constexpr float kNeutralWrist = 90; // degrees the hand has from the forearm, with the thumb up

// The shortest turn from one direction to another.
Quat between(Vec3 from, Vec3 to) {
    const Vec3 axis = cross(from, to);
    const Quat q{axis.x, axis.y, axis.z, 1 + dot(from, to)};
    const float size = std::sqrt(dot(axis, axis) + q.w * q.w);
    if (size < 1e-3f) return {0, 0, 1, 0};
    return {q.x / size, q.y / size, q.z / size, q.w / size};
}

} // namespace

Shoulders shoulders_under(Pose head, Quat body, float units_per_meter) {
    const float facing = heading(head.rotation);
    const float yaw = facing + std::clamp(shortest(heading(body) - facing), -kNeckTurn, kNeckTurn);
    const Quat chest = quat_from_rotator({0, yaw, 0});
    const Vec3 neck = neck_of(head, units_per_meter);
    const auto at = [&](float behind, float side) { return neck + rotate(chest, Vec3{-behind, side * kAside, -kBelow} * units_per_meter); };
    return {{at(kBehind, -1), at(kBehind, 1)}, chest, at(kHiddenBehind, 0)};
}

Arm solve_arm(Vec3 shoulder, Vec3 wrist, Quat hand, float upper, float fore, Quat chest, int side) {
    const float mirror = side == kLeft ? -1.0f : 1.0f;
    const Vec3 ahead = rotate(chest, {1, 0, 0});
    const float away = length(wrist - shoulder);
    const Vec3 to_wrist = away > 1e-3f ? (wrist - shoulder) * (1 / away) : ahead;
    const float least = std::sqrt(upper * upper + fore * fore - 2 * upper * fore * std::cos(kNarrowest * kRadians));
    const float reach = std::clamp(away, least, (upper + fore) * kStraightest);

    // Down and a little out with the hand ahead, and turned along with the arm.
    // Unlike a fixed direction, the arm only passes over it behind the back.
    const Vec3 down = rotate(chest, {0, mirror * std::sin(kElbowOut * kRadians), -std::cos(kElbowOut * kRadians)});
    const Vec3 side_of_elbow = rotate(between(ahead, to_wrist), down);

    Arm arm;
    arm.shoulder = wrist - to_wrist * reach;
    const float along = (upper * upper + reach * reach - fore * fore) / (2 * reach);
    const float off = std::sqrt(std::max(upper * upper - along * along, 0.0f));
    arm.elbow = arm.shoulder + to_wrist * along + side_of_elbow * off;

    const Vec3 hinge = cross(to_wrist, side_of_elbow * -1.0f);
    const Vec3 up_arm = unit(arm.elbow - arm.shoulder), forearm = unit(wrist - arm.elbow);
    arm.upper = quat_from_axes(up_arm, cross(hinge, up_arm));
    arm.fore = quat_from_axes(forearm, cross(hinge, forearm));

    const Quat bend = inverse(arm.fore) * hand;
    const float turn = shortest(2 * std::atan2(bend.x, bend.w) / kRadians + mirror * kNeutralWrist);
    const float half = turn * kTwistShare * kRadians / 2;
    arm.twisted = arm.fore * Quat{std::sin(half), 0, 0, std::cos(half)};
    return arm;
}

} // namespace coc
