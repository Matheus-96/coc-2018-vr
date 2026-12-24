#include "turning.hpp"

#include <algorithm>
#include <cmath>

namespace coc {
namespace {

constexpr float kPushed = 0.7f, kReleased = 0.4f; // for a step
constexpr float kLongestFrame = 0.1f; // seconds

} // namespace

float Turning::update(float stick, const Settings& settings, float seconds) {
    const float size = std::fabs(stick);
    const int side = stick < 0 ? -1 : 1;
    if (settings.turn == Turn::snap) {
        if (size < kReleased) side_ = 0;
        if (size < kPushed || side_ == kUnknown || side_ == side) return 0;
        side_ = side;
        return settings.turn_angle * static_cast<float>(side);
    }
    if (size < kStickCentre) return 0;
    const float push = std::min((size - kStickCentre) / (1 - kStickCentre), 1.0f);
    return settings.turn_speed * push * static_cast<float>(side) * std::min(seconds, kLongestFrame);
}

} // namespace coc
