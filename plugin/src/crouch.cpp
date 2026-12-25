#include "crouch.hpp"

#include <algorithm>

namespace coc {
namespace {

constexpr float kRise = 0.75f; // of the depth, that still is a crouch. Keeps it from flickering
constexpr float kBlend = 0.3f; // seconds, from one way of crouching to the other
constexpr float kStandsUp = 1.0f; // seconds that the game takes to raise the camera, with room
constexpr float kDip = 0.15f; // metres that the head may still go down, crouched with the button
constexpr float kClear = 0.12f; // metres from the eyes to the ceiling
constexpr float kSpeed = 3.0f; // metres per second, of the eyes getting away from it

float approach(float from, float to, float step) { return from + std::clamp(to - from, -step, step); }

} // namespace

void Crouch::start(bool crouched) {
    *this = {};
    latched_ = told_ = crouched;
    sunk_ = active_ = crouched ? 1.0f : 0.0f;
}

bool Crouch::update(float lowered, float depth, bool asked, bool pressed) {
    if (pressed) pressed_for_ = 0;
    if (asked != told_) {
        if (asked) latched_ = true;
        else if (latched_) latched_ = false;
        else latched_ = pressed_for_ < kForgotten; // to stay down after the body gets up
        pressed_for_ = kForgotten;
    }
    low_ = depth > 0 && lowered > (low_ ? depth * kRise : depth);
    told_ = low_ || latched_;
    return told_;
}

void Crouch::tick(bool crouched, float camera, float ceiling, float units_per_meter, float seconds) {
    units_ = units_per_meter;
    pressed_for_ += seconds;
    up_for_ = crouched ? 0 : up_for_ + seconds;
    if (up_for_ >= kStandsUp) active_ = approach(active_, 0, seconds / kBlend);
    else active_ = resting_ ? approach(active_, 1, seconds / kBlend) : 1;
    if (active_ == 0 || active_ == 1) resting_ = false;
    if (active_ == 0) standing_ = camera;
    sunk_ = approach(sunk_, latched_ ? 1.0f : 0.0f, seconds / kBlend);
    const float limit = ceiling - kClear * units_;
    // From nowhere to the ceiling, and away from it, without a jump.
    const float highest = standing_ + units_;
    limit_ = approach(std::min(limit_, highest), std::min(limit, highest), kSpeed * units_ * seconds);
}

void Crouch::rest(float seconds) {
    resting_ = true;
    active_ = approach(active_, 0, seconds / kBlend);
    limit_ = kNoCeiling;
}

float Crouch::lift(EyeHeights now) const {
    if (active_ == 0) return 0;
    const float real = standing_ + now.head;
    // Down with the button, the head moves freely around the lower camera. Below
    // that the eyes wait until the body gets as low, instead of adding the two.
    const float sunk = std::min(real, now.camera + std::max(now.head, -kDip * units_));
    const float wanted = std::min(real + (sunk - real) * sunk_, limit_);
    return active_ * (wanted - now.camera - now.head);
}

} // namespace coc
