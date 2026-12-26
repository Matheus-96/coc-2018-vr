#include "fall.hpp"

#include <algorithm>
#include <cmath>

namespace coc {
namespace {

constexpr float kGravity = 9.8f; // metres per second, per second
constexpr float kFastest = 15; // metres per second
constexpr float kBounce = 0.25f, kGrip = 0.6f; // of the speed, left after a hit
constexpr float kFloor = 0.7f; // of the normal that points up, for it to stay there
constexpr float kSlow = 0.35f; // metres per second, that is as good as stopped
constexpr float kSkin = 0.1f; // units off the surface, so that the next cast does not start in it
constexpr float kLongestStep = 0.05f; // seconds
constexpr float kLiesDown = 12; // of the turn that is missing, per second
constexpr float kLying = 0.999f; // cosine

// Part of the shortest turn from one direction to another.
Quat towards(Vec3 from, Vec3 to, float part) {
    const float angle = std::acos(std::clamp(dot(from, to), -1.0f, 1.0f)) * part;
    const Vec3 axis = unit(cross(from, to));
    if (dot(axis, axis) < 0.5f) return {};
    const float s = std::sin(angle / 2);
    return {axis.x * s, axis.y * s, axis.z * s, std::cos(angle / 2)};
}

} // namespace

void Fall::start(Pose at, Vec3 velocity, const Solid& solid, Vec3 chest, const Cast& cast) {
    solid_ = solid;
    rotation_ = at.rotation;
    velocity_ = velocity;
    centre_ = at.position + rotate(rotation_, solid.centre);
    touched_ = rests_ = false;
    if (const auto wall = cast(chest, centre_, solid.radius)) {
        centre_ = wall->centre + wall->normal * kSkin;
        velocity_ = {};
    }
}

void Fall::step(float seconds, float units_per_meter, const Cast& cast) {
    if (rests_ || seconds <= 0) return;
    seconds = std::min(seconds, kLongestStep);
    velocity_.z -= kGravity * units_per_meter * seconds;
    if (const float speed = length(velocity_), most = kFastest * units_per_meter; speed > most) velocity_ = velocity_ * (most / speed);

    const Vec3 to = centre_ + velocity_ * seconds;
    const auto hit = cast(centre_, to, solid_.radius);
    bool stopped = false;
    if (hit) {
        centre_ = hit->centre + hit->normal * kSkin;
        const float into = dot(velocity_, hit->normal);
        if (into < 0) {
            const Vec3 along = velocity_ - hit->normal * into;
            velocity_ = along * kGrip - hit->normal * (into * kBounce);
        }
        touched_ = true;
        stopped = hit->normal.z > kFloor && length(velocity_) < kSlow * units_per_meter;
    } else {
        centre_ = to;
    }
    if (!touched_) return;
    // From the first hit on, it goes on turning until it lies on a side.
    Vec3 side = rotate(rotation_, solid_.side);
    if (side.z < 0) side = side * -1.0f;
    const bool lies = side.z >= kLying;
    if (!lies) rotation_ = towards(side, {0, 0, 1}, std::min(kLiesDown * seconds, 1.0f)) * rotation_;
    rests_ = stopped && lies;
}

Pose Fall::pose() const { return {centre_ - rotate(rotation_, solid_.centre), rotation_}; }

} // namespace coc
