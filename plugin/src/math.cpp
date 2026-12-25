#include "math.hpp"

#include <cmath>

namespace coc {
namespace {

constexpr float kDegreesPerRadian = 57.2957795f;

} // namespace

Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 operator*(Vec3 v, float scale) { return {v.x * scale, v.y * scale, v.z * scale}; }

Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float length(Vec3 v) { return std::sqrt(dot(v, v)); }

Vec3 unit(Vec3 v) {
    const float size = length(v);
    return size > 1e-4f ? v * (1 / size) : Vec3{};
}

Quat quat_from_axes(Vec3 x, Vec3 y) {
    const Vec3 z = cross(x, y);
    const float trace = x.x + y.y + z.z;
    Quat q;
    if (trace > 0) {
        const float s = std::sqrt(trace + 1) * 2;
        q = {(y.z - z.y) / s, (z.x - x.z) / s, (x.y - y.x) / s, s / 4};
    } else if (x.x > y.y && x.x > z.z) {
        const float s = std::sqrt(1 + x.x - y.y - z.z) * 2;
        q = {s / 4, (y.x + x.y) / s, (z.x + x.z) / s, (y.z - z.y) / s};
    } else if (y.y > z.z) {
        const float s = std::sqrt(1 + y.y - x.x - z.z) * 2;
        q = {(y.x + x.y) / s, s / 4, (z.y + y.z) / s, (z.x - x.z) / s};
    } else {
        const float s = std::sqrt(1 + z.z - x.x - y.y) * 2;
        q = {(z.x + x.z) / s, (z.y + y.z) / s, s / 4, (x.y - y.x) / s};
    }
    return q;
}

Quat operator*(Quat a, Quat b) {
    return {
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
    };
}

Quat inverse(Quat q) { return {-q.x, -q.y, -q.z, q.w}; }

Vec3 rotate(Quat q, Vec3 v) {
    const Vec3 axis{q.x, q.y, q.z};
    const Vec3 t = cross(axis, v) * 2.0f;
    return v + t * q.w + cross(axis, t);
}

Quat quat_from_rotator(Rotator r) {
    const float half = 0.5f / kDegreesPerRadian;
    // Unreal measures pitch and roll against the direction of its own Y and X axes.
    const Quat yaw{0, 0, std::sin(r.yaw * half), std::cos(r.yaw * half)};
    const Quat pitch{0, -std::sin(r.pitch * half), 0, std::cos(r.pitch * half)};
    const Quat roll{-std::sin(r.roll * half), 0, 0, std::cos(r.roll * half)};
    return yaw * pitch * roll;
}

Rotator rotator_from_quat(Quat q) {
    const Vec3 forward = rotate(q, {1, 0, 0});
    const Vec3 right = rotate(q, {0, 1, 0});
    const float horizontal = std::hypot(forward.x, forward.y);

    Rotator r;
    r.pitch = std::atan2(forward.z, horizontal) * kDegreesPerRadian;
    if (horizontal < 1e-3f) {
        r.yaw = std::atan2(-right.x, right.y) * kDegreesPerRadian;
        return r;
    }
    r.yaw = std::atan2(forward.y, forward.x) * kDegreesPerRadian;
    // What is left after undoing yaw and pitch is the roll.
    const Vec3 tilted = rotate(inverse(quat_from_rotator({r.pitch, r.yaw, 0})), right);
    r.roll = std::atan2(-tilted.z, tilted.y) * kDegreesPerRadian;
    return r;
}

float shortest(float angle) { return std::remainder(angle, 360.0f); }

float meters_to_units(float meters, float units_per_meter) { return meters * units_per_meter; }
float units_to_meters(float units, float units_per_meter) { return units / units_per_meter; }

Vec3 position_to_unreal(Vec3 p, float units_per_meter) {
    return Vec3{-p.z, p.x, p.y} * units_per_meter;
}

Vec3 position_to_openxr(Vec3 p, float units_per_meter) {
    return Vec3{p.y, p.z, -p.x} * (1.0f / units_per_meter);
}

// The axes are swapped as in a position, and the sign flips because the two
// systems have opposite handedness.
Quat rotation_to_unreal(Quat q) { return {q.z, -q.x, -q.y, q.w}; }
Quat rotation_to_openxr(Quat q) { return {-q.y, -q.z, q.x, q.w}; }

} // namespace coc
