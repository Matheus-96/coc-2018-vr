// How much the player turns with the stick: smoothly or in steps.
// See docs/corpo.md.
#pragma once

#include "config.hpp"

namespace coc {

inline constexpr float kStickCentre = 0.25f; // where it does nothing. Gamepads drift up to here

class Turning {
public:
    // Once per frame. The stick goes from -1 to 1. Returns the degrees to turn
    // now, positive to the right.
    float update(float stick, const Settings& settings, float seconds);
    // The stick is in use for something else. What it does until it goes back
    // to the centre is not a step.
    void wait() { side_ = kUnknown; }

private:
    static constexpr int kUnknown = 2;
    int side_ = kUnknown; // where the last step went, 0 if the stick was released since
};

} // namespace coc
