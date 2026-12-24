// The hand points at the panel of a menu, and the trigger clicks there, as a
// mouse would. See docs/controles.md.
#pragma once

#include "math.hpp"

#include <optional>

namespace coc {

// The panel as UEVR draws it: ahead of the standing origin, at the height of it.
struct PanelShape {
    float distance, height; // metres
    float curve; // degrees of the circle that it covers. 0 is flat
    float aspect; // width over height
};

// From the left and from the top, from 0 to 1.
struct PanelPoint {
    float u, v;
};

// The ray is in OpenXR's axes and metres, seen from the standing origin, with
// the panel at -z.
std::optional<PanelPoint> hit_panel(const PanelShape& panel, Vec3 from, Vec3 direction);

struct Pixel {
    int x, y;
};

class Pointer {
public:
    struct Output {
        Pixel at{};
        bool move = false, press = false, release = false;
        bool wake = false; // the game has to be told that there is a mouse
    };

    // Once per frame. Without a place when the hand points off the panel. "Other"
    // is whether the player used the sticks or the buttons since the last one:
    // the pointer then waits for a wide move, or for the trigger.
    Output update(std::optional<Pixel> at, float trigger, bool other = false);
    void reset() { *this = {}; }

private:
    std::optional<Pixel> sent_, rest_;
    bool awake_ = false;
    int wait_ = 0; // frames until the game takes a click
    bool pressed_ = false;
    bool ready_ = false; // the trigger was let go over the panel
};

} // namespace coc
