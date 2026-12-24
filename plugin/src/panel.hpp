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

// How dark the world behind the panel is, from 0 to 1.
class PanelBackground {
public:
    float update(bool open, float darkness, float seconds);

private:
    float strength_ = 0;
};

} // namespace coc
