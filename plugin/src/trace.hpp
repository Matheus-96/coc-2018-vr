// What a ball finds in its way in the map.
#pragma once

#include "fall.hpp"

#include <uevr/API.hpp>

#include <optional>

namespace coc {

// Goes through the character itself, and stops at what blocks the view. Always
// empty if the game has no such function.
std::optional<Hit> trace_ball(uevr::API::UObject* pawn, Vec3 from, Vec3 to, float radius);
struct Block {
    Vec3 at;
    uevr::API::UObject* actor; // may be empty
};
// The same, for a bullet, with whose it is.
std::optional<Block> trace_bullet(uevr::API::UObject* pawn, Vec3 from, Vec3 to);
// The weapon does what it does to the scenery that a shot along this line hits:
// the mark, the dust and the sound.
void hit_thing(uevr::API::UObject* weapon, uevr::API::UObject* pawn, Vec3 from, Vec3 to);

} // namespace coc
