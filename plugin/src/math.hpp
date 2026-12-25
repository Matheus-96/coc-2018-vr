// Positions, rotations and the conversion between OpenXR and Unreal.
//
// OpenXR: right-handed, metres. +X right, +Y up, -Z forward.
// Unreal: left-handed, units (100 per metre unless the world scale changes).
//         +X forward, +Y right, +Z up.
#pragma once

namespace coc {

struct Vec3 {
    float x{}, y{}, z{};
};

// Unit quaternion. Defaults to no rotation.
struct Quat {
    float x{}, y{}, z{}, w{1.0f};
};

// Unreal's FRotator, in degrees. Positive pitch looks up, positive yaw turns
// right, positive roll tilts to the right.
struct Rotator {
    float pitch{}, yaw{}, roll{};
};

inline constexpr float kDefaultUnitsPerMeter = 100.0f;

Vec3 operator+(Vec3 a, Vec3 b);
Vec3 operator-(Vec3 a, Vec3 b);
Vec3 operator*(Vec3 v, float scale);
Vec3 cross(Vec3 a, Vec3 b);
float dot(Vec3 a, Vec3 b);
float length(Vec3 v);
Vec3 unit(Vec3 v); // zero if it has no direction

// The rotation that applies b first, then a.
Quat operator*(Quat a, Quat b);
Quat inverse(Quat q);
Vec3 rotate(Quat q, Vec3 v);
Quat quat_from_axes(Vec3 x, Vec3 y); // the rotation that has these as its X and Y

Quat quat_from_rotator(Rotator r);
// Looking straight up or down, yaw and roll are the same motion: roll is
// returned as zero and yaw carries all of it.
Rotator rotator_from_quat(Quat q);

// The same angle in degrees, between -180 and 180.
float shortest(float angle);

float meters_to_units(float meters, float units_per_meter = kDefaultUnitsPerMeter);
float units_to_meters(float units, float units_per_meter = kDefaultUnitsPerMeter);

Vec3 position_to_unreal(Vec3 openxr_meters, float units_per_meter = kDefaultUnitsPerMeter);
Vec3 position_to_openxr(Vec3 unreal_units, float units_per_meter = kDefaultUnitsPerMeter);
Quat rotation_to_unreal(Quat openxr);
Quat rotation_to_openxr(Quat unreal);

} // namespace coc
