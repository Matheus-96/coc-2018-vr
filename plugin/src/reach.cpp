#include "reach.hpp"

#include <algorithm>
#include <cmath>

namespace coc {
namespace {

constexpr float kSlack = 3; // units
constexpr float kAim = 12; // degrees

} // namespace

float angle_to(Vec3 from, Vec3 direction, Vec3 thing) {
    const Vec3 way = thing - from;
    const float size = length(way) * length(direction);
    return size > 1e-4f ? std::acos(std::clamp(dot(way, direction) / size, -1.0f, 1.0f)) * 57.2957795f : 0;
}

void Reach::update(std::span<const Thing> things) {
    const Thing* closest = nullptr;
    const Thing* aimed = nullptr;
    for (const Thing& thing : things) {
        const float reach = (thing.document ? kReachDocument : kReachThing) + (thing.id == at_ ? kSlack : 0);
        if (thing.distance <= reach && (!closest || thing.distance < closest->distance)) closest = &thing;
        if (thing.in_range && thing.angle <= kAim && (!aimed || thing.angle < aimed->angle)) aimed = &thing;
    }
    const void* const now = closest ? closest->id : nullptr;
    arrived_ = now && now != at_;
    at_ = now;
    aimed_ = aimed ? aimed->id : nullptr;
}

void Grip::update(bool down, const void* target, bool allowed) {
    const bool pressed = down && !down_ && allowed;
    missed_ = pressed && !target;
    if (pressed && target) {
        holds_ = target;
        taken_ = true;
    }
    if (!down || !allowed) holds_ = nullptr;
    if (!down) taken_ = false;
    down_ = down;
}

} // namespace coc
