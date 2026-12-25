#include "overlay.hpp"

#include <algorithm>
#include <cmath>

namespace coc {
namespace {

constexpr float kRadiansPerDegree = 0.0174532925f;
constexpr float kCatchesUp = 3; // of the way to the head, per second
constexpr float kLongestFrame = 0.05f;

Quat about_y(float angle) { return {0, std::sin(angle / 2), 0, std::cos(angle / 2)}; }
Quat about_x(float angle) { return {std::sin(angle / 2), 0, 0, std::cos(angle / 2)}; }

} // namespace

Pose SubtitlePlace::update(Pose head, float distance, float below, float allowed, float seconds) {
    const float facing_yaw = heading(rotation_to_unreal(head.rotation));
    if (!placed_) {
        placed_ = true;
        yaw_ = facing_yaw;
        base_ = head.position;
        follow_.stop();
    } else {
        yaw_ = shortest(yaw_ + follow_.update(shortest(facing_yaw - yaw_), allowed, seconds));
        base_ = base_ + (head.position - base_) * std::min(1.0f, kCatchesUp * std::min(seconds, kLongestFrame));
    }
    // In OpenXR a positive turn about +y goes to the left.
    const Quat turn = about_y(-yaw_ * kRadiansPerDegree);
    const float down = below * kRadiansPerDegree;
    const Vec3 ahead{0, -std::sin(down) * distance, -std::cos(down) * distance};
    return {base_ + rotate(turn, ahead), turn * about_x(-down)};
}

Vec3 stage_from_world(CameraPose camera, Vec3 world, const Tracking& tracking) {
    const Vec3 room = rotate(inverse(camera.rotation), world - camera.position);
    return tracking.origin + rotate(inverse(tracking.offset), position_to_openxr(room, tracking.units_per_meter));
}

Quat facing(Vec3 from, Vec3 to) {
    const Vec3 way = to - from;
    const float yaw = std::atan2(way.x, way.z);
    const float pitch = std::atan2(way.y, std::hypot(way.x, way.z));
    return about_y(yaw) * about_x(-pitch);
}

} // namespace coc
