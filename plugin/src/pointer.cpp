#include "pointer.hpp"

#include <cmath>
#include <cstdlib>

namespace coc {
namespace {

constexpr float kRadiansPerDegree = 0.0174532925f;
constexpr int kStill = 6; // pixels of tremor that do not move it
constexpr int kWide = 40; // pixels, for the hand to take over from the stick
constexpr int kWaking = 3; // frames
constexpr float kPulled = 0.6f, kLetGo = 0.3f; // of the trigger

bool apart(Pixel a, Pixel b, int by) { return std::abs(a.x - b.x) > by || std::abs(a.y - b.y) > by; }

} // namespace

std::optional<PanelPoint> hit_panel(const PanelShape& panel, Vec3 from, Vec3 direction) {
    const float width = panel.height * panel.aspect;
    float along, across; // how far along the ray, and from the left of the panel
    if (panel.curve <= 0) {
        if (direction.z > -1e-4f) return std::nullopt;
        along = (-panel.distance - from.z) / direction.z;
        across = (from.x + direction.x * along) / width + 0.5f;
    } else {
        // A part of a cylinder that stands up, as long around as the width, with
        // its middle at the distance. The hand is inside it.
        const float angle = panel.curve * kRadiansPerDegree;
        const float radius = width / angle, axis = radius - panel.distance;
        const float x = from.x, z = from.z - axis;
        const float a = direction.x * direction.x + direction.z * direction.z;
        const float b = x * direction.x + z * direction.z;
        const float c = x * x + z * z - radius * radius;
        const float discriminant = b * b - a * c;
        if (a < 1e-6f || discriminant < 0) return std::nullopt;
        along = (-b + std::sqrt(discriminant)) / a;
        across = std::atan2(x + direction.x * along, -(z + direction.z * along)) / angle + 0.5f;
    }
    const float down = 0.5f - (from.y + direction.y * along) / panel.height;
    constexpr float edge = 1e-3f;
    if (along <= 0 || across < -edge || across > 1 + edge || down < -edge || down > 1 + edge) return std::nullopt;
    return PanelPoint{across, down};
}

Pointer::Output Pointer::update(std::optional<Pixel> at, float trigger, bool other) {
    Output out;
    if (other) awake_ = false;
    if (other || !rest_) rest_ = at;
    if (!at) {
        out.release = pressed_;
        out.at = sent_.value_or(Pixel{});
        pressed_ = ready_ = false;
        return out;
    }
    if (trigger <= kLetGo) {
        out.release = pressed_;
        pressed_ = false;
        ready_ = true;
    }
    out.at = sent_.value_or(*at);
    const bool pull = !pressed_ && ready_ && trigger >= kPulled;
    if (!awake_) {
        if (pressed_ || out.release || (!pull && !apart(*at, *rest_, kWide))) return out;
        awake_ = out.wake = out.move = true;
        wait_ = kWaking;
        sent_ = out.at = *at;
        return out;
    }
    // What the game was told while it woke up may be lost, so the place is told
    // again before a click.
    if (wait_ > 0) {
        if (--wait_ == 0) out.move = true, sent_ = out.at = *at;
        return out;
    }
    out.press = pull;
    if (pull) pressed_ = true, ready_ = false;
    // Still while the trigger is down, so that a click is not a drag.
    out.move = pull || (!pressed_ && !out.release && (!sent_ || apart(*at, *sent_, kStill)));
    if (out.move) sent_ = out.at = *at;
    return out;
}

} // namespace coc
