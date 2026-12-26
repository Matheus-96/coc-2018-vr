// Where the barrel of a weapon points, what a shot from it hits and where its
// laser goes. See docs/luzes-e-armas.md.
#pragma once

#include "body.hpp"
#include "caption.hpp"

#include <optional>
#include <vector>

namespace coc {

inline constexpr float kBodyRadius = 0.2f; // metres, around the line from the feet to the head

// Somebody that a shot may hit, in the world.
struct Standing {
    Vec3 feet, head;
};

struct Aimed {
    std::optional<std::size_t> who;
    Vec3 at; // where it ends
};
// The first one in the way, if the wall is not before. Ahead has the length of one.
Aimed aimed_at(Vec3 muzzle, Vec3 ahead, const std::vector<Standing>& all, float wall, float units_per_meter);

// The rotation of the hand with which a barrel points as the controller does. The
// barrel is as seen from the hand.
Quat hand_for(Quat aim, Quat barrel_in_hand);

// A quad from one point to the other, with its x along it, that turns about that
// line to be seen from the eye. Metres, in the space of the stage.
struct Strip {
    Pose pose;
    float length = 0;
};
Strip strip_between(Vec3 from, Vec3 to, Vec3 eye);

// Light green, with the opacity from 0 to 1. The beam fades from its left end to
// the right one.
Picture draw_beam(float opacity);
Picture draw_glow(float opacity);

} // namespace coc
