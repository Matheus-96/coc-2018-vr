// Takes out of the camera the sway that the walking animation gives it, without
// delaying what the player or the game does with it.
#pragma once

#include "math.hpp"

namespace coc {

// In Unreal's axes and units.
struct View {
    Vec3 position;
    Rotator rotation;
};

class SteadyView {
public:
    // The camera of this frame without the sway. The anchor is what moves
    // without sway: the location of the character and the direction it aims at.
    //
    // The camera stays still relative to the anchor while the game keeps it
    // close, and is pulled along beyond that. So it is never further from the
    // camera of the game than the sway, and calling twice with the same frame
    // gives the same answer.
    View steady(View camera, View anchor);
    void reset() { started_ = false; }

private:
    bool started_ = false;
    Vec3 offset_; // from the anchor, along the direction it aims at
    Rotator turn_; // from the rotation of the anchor
};

} // namespace coc
