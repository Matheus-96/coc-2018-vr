#include "gamepad.hpp"

#include "check.hpp"

#include <initializer_list>

using namespace coc;

namespace {

// What UEVR gives the game for each face button of the Touch, seen in the game.
void letters_of_the_touch_are_those_of_the_game() {
    // Right A is already the A of the gamepad.
    CHECK(relabel(kPadA, {.main_a = true}) == kPadA);
    // Right B comes as X, and left X as B.
    CHECK(relabel(kPadX, {.main_b = true}) == kPadB);
    CHECK(relabel(kPadB, {.off_a = true}) == kPadX);
    CHECK(relabel(kPadY, {.off_b = true}) == kPadY);
    CHECK(relabel(kPadX | kPadB, {.main_b = true, .off_a = true}) == (kPadX | kPadB));
}

void the_gamepad_is_left_alone() {
    constexpr std::uint16_t shoulder = 0x0100, start = 0x0010;
    for (const std::uint16_t pressed : {kPadA, kPadB, kPadX, kPadY}) CHECK(relabel(pressed, {}) == pressed);
    // Pressed on both at once.
    CHECK(relabel(kPadX | kPadA | shoulder, {.main_b = true}) == (kPadB | kPadA | shoulder));
    CHECK(relabel(kPadY | kPadB | start, {.off_b = true}) == (kPadY | kPadB | start));
}

void knows_when_it_is_used() {
    CHECK(!in_use(0, 0, 0, {0, 0, 0, 0}));
    CHECK(!in_use(0, 10, 10, {3000, -3000, 0, 0}));
    CHECK(in_use(kPadA, 0, 0, {0, 0}));
    CHECK(in_use(0, 255, 0, {0, 0}));
    CHECK(in_use(0, 0, 0, {0, -32768}));
}

} // namespace

int main() {
    knows_when_it_is_used();
    letters_of_the_touch_are_those_of_the_game();
    the_gamepad_is_left_alone();
    return test_result();
}
