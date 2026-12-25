// The joystick of UEVR that is in a hand, whichever hand is the main one.
#pragma once

#include "gamepad.hpp"

#include <uevr/API.hpp>

namespace coc {

inline UEVR_InputSourceHandle joystick_of(Hand main, int side) {
    using VR = uevr::API::VR;
    return joystick_side(main, side) == kLeft ? VR::get_left_joystick_source() : VR::get_right_joystick_source();
}

} // namespace coc
