#include "arms.hpp"

#include "check.hpp"

#include <cmath>

using namespace coc;

namespace {

constexpr float kUpper = 26, kFore = 25.9f;
constexpr float kRadians = 0.0174532925f;

bool near(Vec3 a, Vec3 b, float tolerance = 2e-2f) { return length(a - b) < tolerance; }
Quat about_x(float degrees) { return {std::sin(degrees * kRadians / 2), 0, 0, std::cos(degrees * kRadians / 2)}; }
float mirror(int side) { return side == kLeft ? -1.0f : 1.0f; }

template <typename Use> void everywhere(Use use) {
    for (int side : {kLeft, kRight}) {
        for (float yaw = -100; yaw <= 100; yaw += 10) {
            for (float pitch = -85; pitch <= 85; pitch += 10) {
                for (float away : {0.0f, 5.0f, 20.0f, 40.0f, 51.0f, 60.0f, 90.0f}) use(side, rotate(quat_from_rotator({pitch, yaw, 0}), {away, 0, 0}));
            }
        }
    }
}

void joins_the_shoulder_to_the_hand() {
    everywhere([](int side, Vec3 wrist) {
        const Arm arm = solve_arm({}, wrist, {}, kUpper, kFore, {}, side);
        // Nothing stretches, and the hand is never left behind.
        CHECK(close_to(length(arm.elbow - arm.shoulder), kUpper, 2e-2f));
        CHECK(close_to(length(wrist - arm.elbow), kFore, 2e-2f));
        CHECK(near(arm.elbow + rotate(arm.fore, {kFore, 0, 0}), wrist));
        CHECK(near(arm.shoulder + rotate(arm.upper, {kUpper, 0, 0}), arm.elbow));
        // The elbow only opens and closes, from X to Y, and is never backwards.
        const Quat bend = inverse(arm.upper) * arm.fore;
        CHECK(close_to(bend.x, 0) && close_to(bend.y, 0));
        CHECK(std::sin(2 * std::atan2(bend.z, bend.w)) > 0);
        const float away = length(wrist);
        if (away == 20 || away == 40 || away == 51) CHECK(near(arm.shoulder, {}));
    });
}

void puts_the_elbow_where_people_do() {
    for (int side : {kLeft, kRight}) {
        const auto elbow = [side](Vec3 wrist) { return solve_arm({}, wrist, {}, kUpper, kFore, {}, side).elbow; };
        const Vec3 ahead = elbow({35, 0, 0}), low = elbow({0, 0, -40}), high = elbow({0, 0, 40});
        CHECK(ahead.z < -10 && ahead.y * mirror(side) > 2);
        CHECK(low.x < -10 && high.x > 10); // behind a hand that hangs, ahead of one that is up
        const Vec3 aside = elbow({0, mirror(side) * 40, 0});
        CHECK(aside.z < -10);
    }
}

// A small step of the hand cannot throw the elbow to another place.
void moves_the_elbow_smoothly() {
    everywhere([](int side, Vec3 wrist) {
        if (length(wrist) < 20) return;
        const Vec3 elbow = solve_arm({}, wrist, {}, kUpper, kFore, {}, side).elbow;
        for (const Vec3 step : {Vec3{0.1f, 0, 0}, Vec3{0, 0.1f, 0}, Vec3{0, 0, 0.1f}}) CHECK(length(solve_arm({}, wrist + step, {}, kUpper, kFore, {}, side).elbow - elbow) < 1);
    });
}

void turns_with_the_wrist() {
    for (int side : {kLeft, kRight}) {
        const Vec3 wrist{35, 3, -10};
        const Quat fore = solve_arm({}, wrist, {}, kUpper, kFore, {}, side).fore;
        for (float turn = -150; turn <= 150; turn += 30) {
            // At rest the thumb is up, on the side to which the elbow bends.
            const Quat hand = fore * about_x(turn - mirror(side) * 90);
            const Arm arm = solve_arm({}, wrist, hand, kUpper, kFore, {}, side);
            const Quat twist = inverse(arm.fore) * arm.twisted;
            CHECK(close_to(shortest(2 * std::atan2(twist.x, twist.w) / kRadians), 0.8f * turn, 0.1f));
            CHECK(near(rotate(arm.twisted, {1, 0, 0}), rotate(arm.fore, {1, 0, 0})));
        }
    }
}

void hangs_the_shoulders_under_the_head() {
    const Shoulders ahead = shoulders_under({{0, 0, 170}, {}}, {}, 100);
    CHECK(near(ahead.at[kLeft], {-16, -17, 146.5f}) && near(ahead.at[kRight], {-16, 17, 146.5f}));
    CHECK(near(ahead.body, {-41, 0, 146.5f}));
    // The eyes go around the neck, and take nothing else with them.
    const Shoulders up = shoulders_under({{0, 0, 170}, quat_from_rotator({60, 0, 0})}, {}, 100);
    CHECK(near(rotate(up.chest, {0, 0, 1}), {0, 0, 1}));
    // A look aside leaves them, until the neck cannot turn more.
    CHECK(close_to(heading(shoulders_under({{}, quat_from_rotator({0, 20, 0})}, {}, 100).chest), 0, 0.01f));
    CHECK(close_to(heading(shoulders_under({{}, quat_from_rotator({0, 100, 0})}, {}, 100).chest), 70, 0.01f));
    CHECK(close_to(heading(shoulders_under({{}, quat_from_rotator({0, 170, 0})}, quat_from_rotator({0, -100, 0}), 100).chest), -160, 0.01f));
}

} // namespace

int main() {
    joins_the_shoulder_to_the_hand();
    puts_the_elbow_where_people_do();
    moves_the_elbow_smoothly();
    turns_with_the_wrist();
    hangs_the_shoulders_under_the_head();
    return test_result();
}
