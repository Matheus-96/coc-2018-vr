// Makes the face buttons of the Touch be the buttons of the same letter for the
// game, so that the icons it shows are the ones to press. See docs/controles.md.
#pragma once

#include <cstdint>
#include <initializer_list>

namespace coc {

// The bits of XInput.
inline constexpr std::uint16_t kPadA = 0x1000, kPadB = 0x2000, kPadX = 0x4000, kPadY = 0x8000;

// The face buttons of the Touch that are down, by hand. Main is the right one,
// or the left one for the left-handed: A or X is its "a", B or Y its "b".
struct TouchFaces {
    bool main_a = false, main_b = false, off_a = false, off_b = false;
};

// UEVR gives the game: main a as A, main b as X, off a as B and off b as Y. The
// game has to see the two in the middle the other way around. The buttons of a
// gamepad stay as they are.
std::uint16_t relabel(std::uint16_t buttons, const TouchFaces& touch);

// Whether the player is using it, and not only resting a thumb on a stick.
bool in_use(std::uint16_t buttons, int left_trigger, int right_trigger, std::initializer_list<int> sticks);

} // namespace coc
