// Where the things that the mod draws in the room go: the subtitle, ahead and
// below, and what stands for an object of the world. See docs/legendas.md.
#pragma once

#include "body.hpp"
#include "panel.hpp"

namespace coc {

// Poses are of OpenXR, in the space of the stage, in metres. A quad is seen from
// its +z.
class SubtitlePlace {
public:
    // Once per frame. Below is in degrees under the horizon, and allowed how far
    // the head turns before the text comes along, 0 for never.
    Pose update(Pose head, float distance, float below, float allowed, float seconds);
    // The next one is put ahead of the head, at once.
    void reset() { placed_ = false; }

private:
    bool placed_ = false;
    float yaw_ = 0; // to the right
    Vec3 base_; // the head that it is around
    PanelFollow follow_;
};

// The point of the stage that UEVR shows at this point of the world. The camera
// is the one of the game, as UEVR receives it.
Vec3 stage_from_world(CameraPose camera, Vec3 world, const Tracking& tracking);
// Upright, at the first point, and seen from the second.
Quat facing(Vec3 from, Vec3 to);

} // namespace coc
