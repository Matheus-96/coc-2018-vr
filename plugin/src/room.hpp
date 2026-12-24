// Where the room of the player is for UEVR, which also puts the panel by it.
// While the panel is open, UEVR has a room that faces the panel, and everyone
// else still sees the one of the game. See panel.hpp.
#pragma once

#include "panel.hpp"

#include <uevr/API.hpp>

namespace coc {

class Room {
public:
    Tracking tracking(float units_per_meter) const; // the one of the game
    void set_origin(Vec3 origin);
    void set_offset(Quat offset);

    // In front of the head. Again if it is already open.
    void open_panel();
    void close_panel();
    // Once per frame. Brings it along when the head turns more than the angle,
    // and, when asked, when the head walks away from where it opened.
    void follow_panel(float allowed, float seconds, bool walks = false);
    // What UEVR has now.
    Tracking current(float units_per_meter) const;
    bool panel_open() const { return open_; }
    // The room of the panel, which is ahead at its -z.
    const Tracking& panel_room() const { return panel_; }
    // Makes up for the room of the panel in the camera of the game.
    void move_camera(Vec3& position, Rotator& rotation, float units_per_meter) const;

private:
    bool open_ = false;
    Tracking game_, panel_;
    PanelFollow follow_;
};

// The head, as OpenXR gives it.
Pose headset();

} // namespace coc
