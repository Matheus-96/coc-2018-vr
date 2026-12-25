#include "panel.hpp"

#include <algorithm>
#include <cmath>

namespace coc {
namespace {

constexpr float kFade = 0.2f; // seconds, from clear to black
constexpr float kApproach = 4; // of what is left of the way, per second
constexpr float kFastest = 120, kSlowest = 8; // degrees per second
constexpr float kArrived = 1; // degrees
constexpr float kLongestFrame = 0.05f; // the game stops for seconds while it loads

} // namespace

CameraPose seen_from(CameraPose camera, const Tracking& from, const Tracking& to) {
    const Quat turn = rotation_to_unreal(to.offset * inverse(from.offset));
    const Vec3 moved = position_to_unreal(rotate(from.offset, to.origin - from.origin), from.units_per_meter);
    return {camera.position + rotate(camera.rotation, moved), camera.rotation * inverse(turn)};
}

float PanelFollow::update(float angle, float allowed, float seconds) {
    const float away = std::fabs(angle);
    if (allowed <= 0 || away <= kArrived) moving_ = false;
    else if (away > allowed) moving_ = true;
    if (!moving_) return 0;
    const float step = std::clamp(away * kApproach, kSlowest, kFastest) * std::min(seconds, kLongestFrame);
    return std::copysign(std::min(step, away), angle);
}

Tracking turned_to(Pose headset, const Tracking& panel, float angle, float turn) {
    if (turn == 0 || angle == 0) return panel;
    Tracking result = panel;
    result.offset = rotation_to_openxr(quat_from_rotator({0, -turn, 0})) * panel.offset;
    Vec3 way = recentred(headset, panel).origin - panel.origin;
    way.y = 0;
    result.origin = panel.origin + way * std::clamp(turn / angle, 0.0f, 1.0f);
    return result;
}

Tracking kept_near(Pose headset, const Tracking& panel, float allowed, float seconds) {
    Vec3 way = recentred(headset, panel).origin - panel.origin;
    way.y = 0;
    const float away = length(way);
    if (away <= allowed) return panel;
    Tracking result = panel;
    result.origin = panel.origin + way * ((away - allowed) / away * std::min(1.0f, kApproach * std::min(seconds, kLongestFrame)));
    return result;
}

float PanelBackground::update(bool open, float darkness, float seconds) {
    const float wanted = open ? darkness : 0, step = seconds / kFade;
    return strength_ = std::clamp(wanted, strength_ - step, strength_ + step);
}

} // namespace coc
