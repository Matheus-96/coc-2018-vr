#include "steady.hpp"

#include "check.hpp"

using namespace coc;

namespace {

bool close_to(Vec3 a, Vec3 b, float tolerance = 1e-2f) { return length(a - b) < tolerance; }

// Angles that differ by a whole turn are the same.
bool close_to(Rotator a, Rotator b) {
    const auto same = [](float x, float y) { return std::fabs(std::remainder(x - y, 360.0f)) < 1e-2f; };
    return same(a.pitch, b.pitch) && same(a.yaw, b.yaw) && same(a.roll, b.roll);
}

constexpr Vec3 kEyes{1, 0, 74}; // from the character, when it looks along X

View camera_of(View anchor, Vec3 sway = {}, Rotator turn = {}) {
    const Quat aim = quat_from_rotator({0, anchor.rotation.yaw, 0});
    return {anchor.position + rotate(aim, kEyes + sway),
            {anchor.rotation.pitch + turn.pitch, anchor.rotation.yaw + turn.yaw, anchor.rotation.roll + turn.roll}};
}

void takes_the_sway_out() {
    SteadyView view;
    View anchor{{100, 200, 300}, {5, 30, 0}};
    CHECK(close_to(view.steady(camera_of(anchor), anchor).position, camera_of(anchor).position));
    // The running of the game, as measured: a step takes 0.6 s.
    for (int frame = 0; frame < 300; ++frame) {
        const float phase = static_cast<float>(frame) / 72 / 0.6f * 6.2832f;
        anchor.position.x += 6;
        const View camera = camera_of(anchor, {0, 1.9f * std::sin(phase / 2), 0.5f * std::sin(phase)}, {0.25f * std::sin(phase), 0.35f * std::sin(phase / 2), 0});
        const View steady = view.steady(camera, anchor);
        CHECK(close_to(steady.position, camera_of(anchor).position));
        CHECK(close_to(steady.rotation, anchor.rotation));
        // The second eye asks again.
        CHECK(close_to(view.steady(camera, anchor).position, steady.position));
    }
}

void follows_everything_else_at_once() {
    SteadyView view;
    View anchor{{0, 0, 0}, {0, 170, 0}};
    view.steady(camera_of(anchor), anchor);

    // Turning, across the angle where it changes sign, moves the eyes around the character.
    for (float yaw = 170; yaw < 260; yaw += 7) {
        anchor.rotation = {yaw / 10, yaw > 180 ? yaw - 360 : yaw, 0};
        const View steady = view.steady(camera_of(anchor), anchor);
        CHECK(close_to(steady.position, camera_of(anchor).position));
        CHECK(close_to(steady.rotation, camera_of(anchor).rotation));
    }

    // Crouching: at most the size of the sway behind, with no delay.
    const View low = view.steady(camera_of(anchor, {0, 0, -40}), anchor);
    CHECK(::close_to(low.position.z, camera_of(anchor).position.z - 40 + 1.5f, 1e-2f));

    // A scene that takes the camera.
    const View scene = camera_of(anchor, {200, 0, 0}, {-80, 0, 116});
    const View taken = view.steady(scene, anchor);
    CHECK(length(taken.position - scene.position) < 4);
    CHECK(::close_to(taken.rotation.roll, 115, 1e-2f) && ::close_to(taken.rotation.pitch, scene.rotation.pitch + 1, 1e-2f));

    // Another character.
    view.reset();
    CHECK(close_to(view.steady(camera_of(anchor), anchor).position, camera_of(anchor).position));
}

} // namespace

int main() {
    takes_the_sway_out();
    follows_everything_else_at_once();
    return test_result();
}
