// What a ball finds in its way in the map.
#pragma once

#include "fall.hpp"

#include <uevr/API.hpp>

#include <optional>

namespace coc {

// Goes through the character itself, and stops at what blocks the view. Always
// empty if the game has no such function.
std::optional<Hit> trace_ball(uevr::API::UObject* pawn, Vec3 from, Vec3 to, float radius);

} // namespace coc
