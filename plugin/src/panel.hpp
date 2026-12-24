// Puts the panel of the menus in front of the player. UEVR keeps it where the
// room was centred last, so the room is turned to the player while the panel is
// open, and the camera of the game the other way: the world stays where it was.
// See docs/painel.md.
#pragma once

#include "body.hpp"
#include "math.hpp"

namespace coc {

struct CameraPose {
    Vec3 position;
    Quat rotation;
};

// The camera that shows in the second room what this one shows in the first.
CameraPose seen_from(CameraPose camera, const Tracking& from, const Tracking& to);

// Lets the player look around the panel, and brings it along when they look
// further than that.
class PanelFollow {
public:
    // How much to turn the panel now, in degrees, given how far to its right the
    // head faces. An allowed angle of 0 leaves it where it is.
    float update(float angle, float allowed, float seconds);
    void stop() { moving_ = false; }

private:
    bool moving_ = false;
};

// The panel turned towards the head, which faces this far to its right. Once it
// turned all of it, it is as far from the head as when it opened. Its height stays.
Tracking turned_to(Pose headset, const Tracking& panel, float angle, float turn);

// The panel brought along when the head walks further than this from where it
// opened, in metres. Its height stays.
Tracking kept_near(Pose headset, const Tracking& panel, float allowed, float seconds);

// How dark the world behind the panel is, from 0 to 1.
class PanelBackground {
public:
    float update(bool open, float darkness, float seconds);

private:
    float strength_ = 0;
};

} // namespace coc
