#include "panel.hpp"

#include "check.hpp"

#include <initializer_list>

using namespace coc;

namespace {

// What UEVR shows: the head, in the room, on the camera of the game.
CameraPose view_of(CameraPose camera, Pose headset, const Tracking& tracking) {
    const Pose head = room_from_headset(headset, tracking);
    return {camera.position + rotate(camera.rotation, head.position), camera.rotation * head.rotation};
}

Quat openxr(Rotator turn) { return rotation_to_openxr(quat_from_rotator(turn)); }

void the_world_stays() {
    const Tracking room{{0.3f, 1.6f, -0.2f}, openxr({0, 35, 0}), 100};
    const CameraPose camera{{1200, -340, 90}, quat_from_rotator({12, -70, 3})}; // of a game that tilts it
    const Pose opening{{0.5f, 1.7f, 0.4f}, openxr({-20, 130, 5})};
    const Tracking panel = recentred(opening, room);

    // The panel is ahead of the head: along the room, that now faces it.
    CHECK(close_to(heading(room_from_headset(opening, panel).rotation), 0, 0.01f));
    CHECK(close_to(panel.origin.y, opening.position.y));

    const CameraPose moved = seen_from(camera, room, panel);
    for (const Pose head : {opening, Pose{{-0.4f, 1.2f, 0.9f}, openxr({40, -100, -15})}, Pose{}}) {
        const CameraPose before = view_of(camera, head, room), after = view_of(moved, head, panel);
        CHECK(length(before.position - after.position) < 0.05f);
        const Quat difference = before.rotation * inverse(after.rotation);
        CHECK(std::fabs(difference.w) > 0.99999f);
    }
    const CameraPose same = seen_from(camera, room, room);
    CHECK(length(same.position - camera.position) < 0.001f);
}

void the_background() {
    PanelBackground background;
    CHECK(background.update(false, 0.8f, 1) == 0);
    CHECK(close_to(background.update(true, 0.8f, 0.05f), 0.25f));
    CHECK(close_to(background.update(true, 0.8f, 1), 0.8f));
    CHECK(close_to(background.update(true, 0.5f, 1), 0.5f)); // the setting changed
    CHECK(close_to(background.update(false, 0.5f, 0.05f), 0.25f));
    CHECK(background.update(false, 0.5f, 1) == 0);
}

void waits_for_the_head_to_go_far() {
    PanelFollow follow;
    for (const float angle : {0.0f, 20.0f, -34.0f}) CHECK(follow.update(angle, 35, 0.01f) == 0);
    CHECK(follow.update(40, 35, 0.01f) > 0);
    CHECK(follow.update(20, 35, 0.01f) > 0); // on its way, it goes on to the front
    CHECK(follow.update(0.5f, 35, 0.01f) == 0);
    CHECK(follow.update(20, 35, 0.01f) == 0); // and waits again
    CHECK(follow.update(-40, 35, 0.01f) < 0);
    CHECK(follow.update(-40, 0, 0.01f) == 0); // off
    // It does not jump after a long frame.
    CHECK(follow.update(170, 35, 5) <= 6.01f);
}

void comes_to_the_front() {
    const Tracking room{{0.3f, 1.6f, -0.2f}, openxr({0, 35, 0}), 100};
    const Pose opening{{0.5f, 1.7f, 0.4f}, openxr({-20, 130, 5})};
    for (const float turned : {200.0f, 60.0f}) { // to the right, and to the left
        Tracking panel = recentred(opening, room);
        const Pose now{{0.9f, 1.3f, 0.1f}, openxr({10, turned, 0})};
        PanelFollow follow;
        float last = std::fabs(heading(room_from_headset(now, panel).rotation));
        CHECK(close_to(last, 70, 0.1f));
        for (int frame = 0; frame < 72 * 3; ++frame) {
            const float angle = heading(room_from_headset(now, panel).rotation);
            CHECK(std::fabs(angle) <= last + 0.01f);
            last = std::fabs(angle);
            panel = turned_to(now, panel, angle, follow.update(angle, 35, 1.0f / 72));
        }
        CHECK(last <= 1);
        const Tracking front = recentred(now, room);
        CHECK(close_to(panel.origin.y, opening.position.y)); // the height it opened at
        CHECK(std::hypot(panel.origin.x - front.origin.x, panel.origin.z - front.origin.z) < 0.05f);
    }
}

} // namespace

int main() {
    waits_for_the_head_to_go_far();
    comes_to_the_front();
    the_world_stays();
    the_background();
    return test_result();
}
