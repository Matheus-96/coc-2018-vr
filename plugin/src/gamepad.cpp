#include "gamepad.hpp"

#include <algorithm>
#include <cstdlib>

namespace coc {

std::uint16_t relabel(std::uint16_t buttons, const TouchFaces& touch) {
    std::uint16_t taken = 0, given = 0;
    if (touch.main_b) taken |= kPadX, given |= kPadB;
    if (touch.off_a) taken |= kPadB, given |= kPadX;
    return static_cast<std::uint16_t>((buttons & ~taken) | given);
}

bool in_use(std::uint16_t buttons, int left_trigger, int right_trigger, std::initializer_list<int> sticks) {
    return buttons != 0 || left_trigger > 30 || right_trigger > 30 || std::ranges::any_of(sticks, [](int axis) { return std::abs(axis) > 8000; });
}

} // namespace coc
