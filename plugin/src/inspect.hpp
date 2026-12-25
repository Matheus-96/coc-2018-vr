// Turns the object that the player inspects as the main hand turns. See
// docs/inspecao.md.
#pragma once

#include "math.hpp"

#include <optional>

namespace coc {

class HandTurn {
public:
    // The new rotation of the object. The object and the camera that films it are
    // in the world of the game. The hand is as OpenXR gives it, and room turns
    // the tracking space so that the panel is ahead.
    Rotator update(Rotator object, Rotator camera, Quat hand, Quat room);
    // The hand let go: its next movement starts from where it will be.
    void reset() { last_.reset(); }

private:
    std::optional<Quat> last_;
};

} // namespace coc
