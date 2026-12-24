#include "pointer.hpp"

#include "check.hpp"

using namespace coc;

namespace {

// 16:9, 1.5 m high, 2 m ahead.
constexpr PanelShape kFlat{2, 1.5f, 0, 16.0f / 9};
constexpr PanelShape kCurved{2, 1.5f, 60, 16.0f / 9};

void hits_a_flat_panel() {
    const auto middle = hit_panel(kFlat, {}, {0, 0, -1});
    CHECK(middle && close_to(middle->u, 0.5f) && close_to(middle->v, 0.5f));
    // Its width is 2.667 m: the top right corner.
    const auto corner = hit_panel(kFlat, {}, {1.3333f, 0.75f, -2});
    CHECK(corner && close_to(corner->u, 1) && close_to(corner->v, 0));
    // From the side, straight ahead.
    const auto left = hit_panel(kFlat, {-0.6667f, -0.375f, -0.5f}, {0, 0, -1});
    CHECK(left && close_to(left->u, 0.25f) && close_to(left->v, 0.75f));
}

void hits_a_curved_panel() {
    const auto middle = hit_panel(kCurved, {}, {0, 0, -1});
    CHECK(middle && close_to(middle->u, 0.5f) && close_to(middle->v, 0.5f));
    // The arc is as long as the width, so the radius is 2.546 m and its axis is
    // 0.546 m behind the eyes. 15 degrees around it is a quarter of the 60.
    const float radius = 1.5f * 16 / 9 / 1.04719755f, axis = radius - 2;
    const auto quarter = hit_panel(kCurved, {0, 0, axis}, {0.258819f, 0, -0.965926f});
    CHECK(quarter && close_to(quarter->u, 0.75f) && close_to(quarter->v, 0.5f));
}

void misses() {
    for (const PanelShape& panel : {kFlat, kCurved}) {
        CHECK(!hit_panel(panel, {}, {0, 0, 1}));  // behind
        CHECK(!hit_panel(panel, {}, {1, 0, -1})); // beside
        CHECK(!hit_panel(panel, {}, {0, 1, -1})); // above
        CHECK(!hit_panel(panel, {}, {0, 1, 0}));  // straight up
    }
}

// Until the game takes what the mouse does.
void wake_up(Pointer& pointer, Pixel at) {
    pointer.update(Pixel{at.x - 100, at.y}, 0);
    CHECK(pointer.update(at, 0).wake);
    for (int i = 0; i < 3; ++i) pointer.update(at, 0);
}

void moves_only_when_the_hand_does() {
    Pointer pointer;
    wake_up(pointer, {100, 100});
    // The tremor of a hand does not move it.
    CHECK(!pointer.update(Pixel{103, 98}, 0).move);
    const auto out = pointer.update(Pixel{120, 100}, 0);
    CHECK(out.move && !out.wake && !out.press && out.at.x == 120);
    CHECK(!pointer.update(std::nullopt, 0).move);
}

void clicks_with_the_trigger() {
    Pointer pointer;
    wake_up(pointer, {100, 100});
    auto out = pointer.update(Pixel{102, 100}, 0.8f);
    // It goes where it points before it presses.
    CHECK(out.move && out.press && out.at.x == 102);
    out = pointer.update(Pixel{150, 100}, 0.8f);
    CHECK(!out.press && !out.move); // no dragging
    out = pointer.update(Pixel{150, 100}, 0.1f);
    CHECK(out.release);
    CHECK(!pointer.update(std::nullopt, 1).press);
    // And it has to be let go before it clicks.
    CHECK(!pointer.update(Pixel{100, 100}, 1).press);
    pointer.update(Pixel{100, 100}, 0);
    CHECK(pointer.update(Pixel{100, 100}, 1).press);
    // Leaving the panel while pressed lets go.
    CHECK(pointer.update(std::nullopt, 1).release);
}

// The first click after the gamepad only tells the game that there is a mouse.
void the_first_click_is_not_lost() {
    Pointer pointer;
    CHECK(!pointer.update(Pixel{100, 100}, 0).move);
    auto out = pointer.update(Pixel{100, 100}, 1);
    CHECK(out.wake && out.move && !out.press);
    int presses = 0, moves = 0;
    for (int i = 0; i < 10; ++i) {
        out = pointer.update(Pixel{100, 100}, 1);
        CHECK(!out.wake);
        moves += out.move && presses == 0 && !out.press;
        presses += out.press;
    }
    CHECK(presses == 1 && moves == 1);
    CHECK(pointer.update(Pixel{100, 100}, 0).release);
}

void the_stick_keeps_the_choice() {
    Pointer pointer;
    wake_up(pointer, {100, 100});
    CHECK(!pointer.update(Pixel{120, 100}, 0, true).move);
    CHECK(!pointer.update(Pixel{150, 100}, 0).move);
    CHECK(pointer.update(Pixel{170, 100}, 0).wake); // a wide move
    // A button in the middle of a click does not leave it pressed.
    for (int i = 0; i < 3; ++i) pointer.update(Pixel{170, 100}, 0);
    CHECK(pointer.update(Pixel{170, 100}, 1).press);
    pointer.update(Pixel{170, 100}, 1, true);
    CHECK(pointer.update(Pixel{170, 100}, 0).release);
}

} // namespace

int main() {
    hits_a_flat_panel();
    hits_a_curved_panel();
    misses();
    moves_only_when_the_hand_does();
    clicks_with_the_trigger();
    the_first_click_is_not_lost();
    the_stick_keeps_the_choice();
    return test_result();
}
