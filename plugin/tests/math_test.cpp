#include "math.hpp"

#include "check.hpp"

using namespace coc;

namespace {

constexpr float kHalfSqrt = 0.70710678f; // sin and cos of 45 degrees

bool close_to(Vec3 a, Vec3 b, float tolerance = 1e-3f) {
    return ::close_to(a.x, b.x, tolerance) && ::close_to(a.y, b.y, tolerance) && ::close_to(a.z, b.z, tolerance);
}

bool close_to(Rotator a, Rotator b) {
    return ::close_to(a.pitch, b.pitch, 0.05f) && ::close_to(a.yaw, b.yaw, 0.05f) && ::close_to(a.roll, b.roll, 0.05f);
}

// q and -q are the same rotation.
bool same_rotation(Quat a, Quat b) {
    return ::close_to(std::fabs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w), 1.0f, 1e-5f);
}

void vectors() {
    CHECK(close_to(Vec3{1, 2, 3} + Vec3{4, 5, 6}, {5, 7, 9}));
    CHECK(close_to(Vec3{4, 5, 6} - Vec3{1, 2, 3}, {3, 3, 3}));
    CHECK(close_to(Vec3{1, 2, 3} * 2.0f, {2, 4, 6}));
    CHECK(close_to(cross({1, 0, 0}, {0, 1, 0}), {0, 0, 1}));
    CHECK(::close_to(dot({1, 2, 3}, {4, 5, 6}), 32));
    CHECK(::close_to(length({3, 4, 12}), 13));
}

void quaternions() {
    const Quat about_z{0, 0, kHalfSqrt, kHalfSqrt};
    const Quat about_x{kHalfSqrt, 0, 0, kHalfSqrt};
    CHECK(close_to(rotate(Quat{}, {1, 2, 3}), {1, 2, 3}));
    CHECK(close_to(rotate(about_z, {1, 0, 0}), {0, 1, 0}));
    // The right-hand factor is applied first.
    CHECK(close_to(rotate(about_x * about_z, {1, 0, 0}), {0, 0, 1}));
    CHECK(close_to(rotate(about_z * about_x, {1, 0, 0}), {0, 1, 0}));
    CHECK(close_to(rotate(inverse(about_z), rotate(about_z, {1, 2, 3})), {1, 2, 3}));
}

void rotators() {
    const Vec3 forward{1, 0, 0}, right{0, 1, 0}, up{0, 0, 1};
    CHECK(close_to(rotate(quat_from_rotator({90, 0, 0}), forward), up));
    CHECK(close_to(rotate(quat_from_rotator({0, 90, 0}), forward), right));
    CHECK(close_to(rotate(quat_from_rotator({0, 0, 90}), up), right));
    // Unreal applies roll, then pitch, then yaw.
    CHECK(close_to(rotate(quat_from_rotator({90, 90, 0}), right), {-1, 0, 0}));

    for (float pitch = -80; pitch <= 80; pitch += 20) {
        for (float yaw = -170; yaw <= 170; yaw += 34) {
            for (float roll = -170; roll <= 170; roll += 34) {
                CHECK(close_to(rotator_from_quat(quat_from_rotator({pitch, yaw, roll})), {pitch, yaw, roll}));
            }
        }
    }

    // Straight up and down the angles are ambiguous, but the rotation is not.
    const Rotator vertical[] = {{90, 30, 0}, {-90, 30, 0}, {90, 30, 50}, {-90, -120, 50}};
    for (const Rotator r : vertical) {
        const Rotator back = rotator_from_quat(quat_from_rotator(r));
        CHECK(::close_to(back.pitch, r.pitch, 0.1f));
        CHECK(back.roll == 0.0f);
        CHECK(same_rotation(quat_from_rotator(back), quat_from_rotator(r)));
    }
}

void units() {
    CHECK(::close_to(meters_to_units(1.7f), 170));
    CHECK(::close_to(units_to_meters(170), 1.7f));
    CHECK(::close_to(meters_to_units(2, 60), 120));
    CHECK(::close_to(units_to_meters(120, 60), 2));
}

void openxr_to_unreal() {
    // One metre forward, right and up.
    CHECK(close_to(position_to_unreal({0, 0, -1}), {100, 0, 0}));
    CHECK(close_to(position_to_unreal({1, 0, 0}), {0, 100, 0}));
    CHECK(close_to(position_to_unreal({0, 1, 0}), {0, 0, 100}));
    CHECK(close_to(position_to_unreal({1, 2, -3}, 60), {180, 60, 120}));
    CHECK(close_to(position_to_openxr(position_to_unreal({1, 2, 3}, 60), 60), {1, 2, 3}));

    // Head movements whose direction is known in both systems.
    const Quat turn_left{0, kHalfSqrt, 0, kHalfSqrt};
    const Quat look_up{0.3826834f, 0, 0, 0.9238795f}; // 45 degrees
    const Quat tilt_left{0, 0, kHalfSqrt, kHalfSqrt};
    CHECK(close_to(rotator_from_quat(rotation_to_unreal(turn_left)), {0, -90, 0}));
    CHECK(close_to(rotator_from_quat(rotation_to_unreal(look_up)), {45, 0, 0}));
    CHECK(close_to(rotator_from_quat(rotation_to_unreal(tilt_left)), {0, 0, -90}));

    // Rotating and then converting must equal converting and then rotating.
    const Quat q = turn_left * look_up * Quat{0, 0, 0.6f, 0.8f};
    const Vec3 v{0.3f, -1.2f, 2.5f};
    CHECK(close_to(position_to_unreal(rotate(q, v)), rotate(rotation_to_unreal(q), position_to_unreal(v)), 0.01f));
    CHECK(same_rotation(rotation_to_openxr(rotation_to_unreal(q)), q));
}

} // namespace

int main() {
    vectors();
    quaternions();
    rotators();
    units();
    openxr_to_unreal();
    return test_result();
}
