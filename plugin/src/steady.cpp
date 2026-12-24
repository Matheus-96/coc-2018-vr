#include "steady.hpp"

#include <algorithm>
#include <cmath>

namespace coc {
namespace {

// Half of the sway measured in the game, with some room. See docs/perfil.md.
constexpr float kSideways = 3.0f, kUpwards = 1.5f; // units
constexpr float kAngle = 1.0f; // degrees

float pull(float kept, float wanted, float leash) { return std::clamp(kept, wanted - leash, wanted + leash); }

// The same angle, between -180 and 180 degrees.
float shortest(float angle) { return std::remainder(angle, 360.0f); }

float pull_angle(float kept, float wanted) {
    const float error = shortest(kept - wanted);
    return wanted + std::clamp(error, -kAngle, kAngle);
}

} // namespace

View SteadyView::steady(View camera, View anchor) {
    const Quat aim = quat_from_rotator({0, anchor.rotation.yaw, 0});
    const Vec3 offset = rotate(inverse(aim), camera.position - anchor.position);
    const Rotator turn{shortest(camera.rotation.pitch - anchor.rotation.pitch), shortest(camera.rotation.yaw - anchor.rotation.yaw),
                       shortest(camera.rotation.roll - anchor.rotation.roll)};
    if (!started_) {
        started_ = true;
        offset_ = offset;
        turn_ = turn;
    }
    offset_ = {pull(offset_.x, offset.x, kSideways), pull(offset_.y, offset.y, kSideways), pull(offset_.z, offset.z, kUpwards)};
    turn_ = {pull_angle(turn_.pitch, turn.pitch), pull_angle(turn_.yaw, turn.yaw), pull_angle(turn_.roll, turn.roll)};
    return {anchor.position + rotate(aim, offset_),
            {anchor.rotation.pitch + turn_.pitch, anchor.rotation.yaw + turn_.yaw, anchor.rotation.roll + turn_.roll}};
}

} // namespace coc
