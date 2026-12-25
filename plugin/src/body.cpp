#include "body.hpp"

#include <algorithm>
#include <cmath>

namespace coc {
namespace {

constexpr float kDegreesPerRadian = 57.2957795f;
constexpr float kDeadZone = 30.0f; // of the body, when the head turns
constexpr float kBehind = 90.0f; // of the head, where the game left the body looking elsewhere
constexpr float kTurn = 360.0f; // of the body when walking, in degrees per second
constexpr float kWalkable = 0.71f; // of the normal of a floor, as in Unreal

Vec3 flat(Vec3 v) { return {v.x, v.y, 0}; }

} // namespace

Pose room_from_headset(Pose headset, const Tracking& tracking) {
    return {position_to_unreal(rotate(tracking.offset, headset.position - tracking.origin), tracking.units_per_meter),
            rotation_to_unreal(tracking.offset * headset.rotation)};
}

Vec3 origin_shift(Vec3 room, const Tracking& tracking) {
    return rotate(inverse(tracking.offset), position_to_openxr(room * -1.0f, tracking.units_per_meter));
}

float heading(Quat rotation) {
    const Vec3 forward = rotate(rotation, {1, 0, 0});
    const Vec3 up = rotate(rotation, {0, 0, 1});
    // Close to the vertical, where the top of the head points says it better.
    const float vertical = std::clamp((std::fabs(forward.z) - 0.8f) / 0.15f, 0.0f, 1.0f);
    const Vec3 ahead = forward + up * (-forward.z * vertical);
    return std::atan2(ahead.y, ahead.x) * kDegreesPerRadian;
}

Vec3 neck_of(Pose head, float units_per_meter) {
    return head.position + rotate(head.rotation, Vec3{-kNeckBehind, 0, -kNeckBelow} * units_per_meter);
}

Tracking recentred(Pose headset, Tracking tracking) {
    tracking.offset = rotation_to_openxr(quat_from_rotator({0, -heading(rotation_to_unreal(headset.rotation)), 0}));
    tracking.origin = headset.position;
    const Vec3 neck = flat(neck_of(room_from_headset(headset, tracking), tracking.units_per_meter));
    tracking.origin = tracking.origin + origin_shift(neck * -1.0f, tracking);
    return tracking;
}

Vec3 slide(Vec3 left, Vec3 normal) {
    if (normal.z < kWalkable) {
        normal = flat(normal);
        const float size = length(normal);
        if (size < 1e-3f) return {};
        normal = normal * (1 / size);
    }
    return left - normal * dot(left, normal);
}

Vec3 turned_about_the_eyes(Vec3 head, Vec3 old_camera, Vec3 camera, float yaw, float turn) {
    const Quat before = quat_from_rotator({0, yaw, 0}), after = quat_from_rotator({0, yaw + turn, 0});
    return rotate(inverse(after), old_camera - camera + rotate(before, head));
}

Vec3 beyond_reach(Vec3 eyes) {
    eyes = flat(eyes);
    const float distance = length(eyes);
    return distance > kReach ? eyes * (1 - kReach / distance) : Vec3{};
}

Vec3 Lean::offset(Vec3 camera, float yaw, bool leaning) {
    const Quat world = quat_from_rotator({0, yaw, 0});
    if (!leaning) rest_ = flat(rotate(inverse(world), camera));
    return flat(camera) - rotate(world, rest_);
}

void Body::start(float camera_yaw, Rotator control, float head_yaw) {
    *this = {};
    started_ = true;
    room_yaw_ = shortest(camera_yaw - head_yaw);
    camera_yaw_ = camera_yaw;
    control_yaw_ = control.yaw;
}

Rotator Body::follow(Rotator control, Quat head, float turn, bool walking, float seconds) {
    // What turns the character while it follows the head does not turn the player.
    const bool taken = !following_ && !keep_ && std::fabs(shortest(control.yaw - control_yaw_)) > kDeadZone;
    if (taken && std::fabs(shortest(control.yaw - room_yaw_ - heading(head))) > kBehind) room_yaw_ = shortest(control.yaw - heading(head));
    following_ = true;
    keep_ = false;
    room_yaw_ = shortest(room_yaw_ + turn);

    const float ahead = room_yaw_ + heading(head);
    const float aside = shortest(control.yaw + turn - ahead);
    float kept = std::clamp(aside, -kDeadZone, kDeadZone);
    if (walking) kept -= std::clamp(kept, -kTurn * seconds, kTurn * seconds);
    if (align_) kept = 0;
    align_ = false;
    control_yaw_ = shortest(ahead + kept);
    return {rotator_from_quat(head).pitch, control_yaw_, 0};
}

float Body::view_yaw(Play play, float camera_yaw) {
    const float turned = shortest(camera_yaw - camera_yaw_);
    const bool taken = !keep_ && play == Play::held && play_ == Play::other && std::fabs(turned) > kDeadZone;
    if (taken) room_yaw_ = shortest(room_yaw_ + turned);
    if (taken || play == Play::free) camera_yaw_ = camera_yaw;
    play_ = play;
    return play == Play::other ? shortest(room_yaw_ + turned) : room_yaw_;
}

void Body::recentre(Play play, float old_head_yaw) {
    if (play == Play::other) room_yaw_ = camera_yaw_ = control_yaw_;
    else room_yaw_ = shortest(room_yaw_ + old_head_yaw);
    align_ = true;
}

} // namespace coc
