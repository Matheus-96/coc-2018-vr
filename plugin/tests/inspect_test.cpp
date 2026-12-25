#include "inspect.hpp"

#include "check.hpp"

using namespace coc;

namespace {

// The controller, as OpenXR gives it, turned this way.
Quat hand_at(float pitch, float yaw, float roll) { return rotation_to_openxr(quat_from_rotator({pitch, yaw, roll})); }

bool same(Rotator a, Rotator b) {
    const Quat first = quat_from_rotator(a), second = quat_from_rotator(b);
    for (const Vec3 axis : {Vec3{1, 0, 0}, Vec3{0, 1, 0}}) {
        if (length(rotate(first, axis) - rotate(second, axis)) > 0.01f) return false;
    }
    return true;
}

// The camera that films the object looks to where the object faces away from the
// player, so the rotator of the object follows that of the hand.
constexpr Rotator kCamera{0, -90, 0}, kObject{0, -90, 0};

Rotator after(Quat from, Quat to, Rotator object = kObject, Quat room = {}) {
    HandTurn turn;
    turn.update(object, kCamera, from, room);
    return turn.update(object, kCamera, to, room);
}

void the_object_turns_as_the_hand() {
    CHECK(same(after(hand_at(0, 0, 0), hand_at(0, 30, 0)), {0, -60, 0}));
    CHECK(same(after(hand_at(0, 0, 0), hand_at(30, 0, 0)), {30, -90, 0}));
    CHECK(same(after(hand_at(0, 0, 0), hand_at(0, 0, 30)), {0, -90, 30}));
}

void only_the_movement_counts() {
    CHECK(same(after(hand_at(20, 50, 10), hand_at(20, 50, 10)), kObject));
    CHECK(same(after(hand_at(0, 50, 0), hand_at(0, 80, 0)), {0, -60, 0}));
}

void it_keeps_what_the_stick_did() {
    CHECK(same(after(hand_at(0, 0, 0), hand_at(0, 30, 0), {0, 10, 0}), {0, 40, 0}));
}

void the_panel_may_face_anywhere() {
    // The panel is to the right of where the room faces, and so is the player.
    const Quat room = inverse(hand_at(0, 90, 0));
    CHECK(same(after(hand_at(0, 90, 0), hand_at(0, 90, 0) * hand_at(30, 0, 0), kObject, room), {30, -90, 0}));
}

void starts_over_after_a_rest() {
    HandTurn turn;
    turn.update(kObject, kCamera, hand_at(0, 0, 0), {});
    turn.reset();
    CHECK(same(turn.update(kObject, kCamera, hand_at(0, 90, 0), {}), kObject));
}

} // namespace

int main() {
    the_object_turns_as_the_hand();
    only_the_movement_counts();
    it_keeps_what_the_stick_did();
    the_panel_may_face_anywhere();
    starts_over_after_a_rest();
    return test_result();
}
