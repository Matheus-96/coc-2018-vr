#include "panel.hpp"

#include <algorithm>

namespace coc {
namespace {

constexpr float kFade = 0.2f; // seconds, from clear to black

} // namespace

CameraPose seen_from(CameraPose camera, const Tracking& from, const Tracking& to) {
    const Quat turn = rotation_to_unreal(to.offset * inverse(from.offset));
    const Vec3 moved = position_to_unreal(rotate(from.offset, to.origin - from.origin), from.units_per_meter);
    return {camera.position + rotate(camera.rotation, moved), camera.rotation * inverse(turn)};
}

float PanelBackground::update(bool open, float darkness, float seconds) {
    const float wanted = open ? darkness : 0, step = seconds / kFade;
    return strength_ = std::clamp(wanted, strength_ - step, strength_ + step);
}

} // namespace coc
