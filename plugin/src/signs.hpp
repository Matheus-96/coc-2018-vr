// Draws the pictures of the mod in the room, as quads of OpenXR on top of what
// UEVR submits. They show in every mode: in the world, flat on the panel and in
// videos. See docs/legendas.md.
#pragma once

#include "body.hpp"
#include "caption.hpp"

#include <memory>
#include <vector>

namespace coc {

inline constexpr std::size_t kMostSigns = 8;

struct Sign {
    std::shared_ptr<const Picture> picture; // another one when what it shows changes
    Pose pose; // in the stage, see overlay.hpp
    float width = 0; // metres
    float height = 0; // that of the picture if it is zero
};

// Once, from the game thread. False when there is no way to draw them: without
// OpenXR, or without the hook. The interface of the game is then left alone.
bool start_signs();
// False after one could not be drawn, until the device is reset.
bool signs_work();
// What is seen from the next frame on.
void show_signs(std::vector<Sign> signs);
// The device of the game is going away.
void reset_signs();

} // namespace coc
