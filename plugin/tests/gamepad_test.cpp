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

// What the game gets from the Touch, pressed by side: the face buttons of each
// hand and its grip.
std::uint16_t game_gets(Hand main, std::array<bool, 2> a, std::array<bool, 2> b, std::array<bool, 2> grip) {
    const TouchFaces faces = faces_of(main, a, b);
    // What UEVR puts in the gamepad, with the controllers swapped for the left-handed.
    std::uint16_t pad = 0;
    if (faces.main_a) pad |= kPadA;
    if (faces.main_b) pad |= kPadX;
    if (faces.off_a) pad |= kPadB;
    if (faces.off_b) pad |= kPadY;
    pad = relabel(pad, faces);
    for (const int side : {kLeft, kRight}) {
        if (grip[side]) pad |= shoulder_of(main, side);
    }
    return pad;
}

void the_two_configurations_mirror_each_other() {
    const auto mirrored = [](std::array<bool, 2> sides) { return std::array{sides[kRight], sides[kLeft]}; };
    for (int down = 0; down < 64; ++down) {
        const std::array<bool, 2> a{(down & 1) != 0, (down & 2) != 0}, b{(down & 4) != 0, (down & 8) != 0}, grip{(down & 16) != 0, (down & 32) != 0};
        CHECK(game_gets(Hand::right, a, b, grip) == game_gets(Hand::left, mirrored(a), mirrored(b), mirrored(grip)));
    }
    // And they are not the same configuration twice.
    CHECK(game_gets(Hand::right, {false, true}, {}, {}) == kPadA);
    CHECK(game_gets(Hand::left, {false, true}, {}, {}) == kPadX);
    CHECK(shoulder_of(Hand::right, kRight) == kPadRightShoulder);
    CHECK(shoulder_of(Hand::left, kRight) == kPadLeftShoulder);
    CHECK(main_side(Hand::right) == kRight);
    CHECK(main_side(Hand::left) == kLeft);
    // Swapped, UEVR answers about one hand when asked for the other.
    for (const int side : {kLeft, kRight}) {
        CHECK(joystick_side(Hand::right, side) == side);
        CHECK(joystick_side(Hand::left, side) != side);
    }
}

} // namespace

int main() {
    the_two_configurations_mirror_each_other();
    knows_when_it_is_used();
    letters_of_the_touch_are_those_of_the_game();
    the_gamepad_is_left_alone();
    return test_result();
}
