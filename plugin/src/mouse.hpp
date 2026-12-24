// A mouse that only the game sees: its window gets the messages, and the game
// reads the cursor where they say, and draws its own there. The mouse of the PC
// is not touched. See docs/controles.md.
#pragma once

#include "pointer.hpp"

#include <cstdint>
#include <optional>

namespace coc {

class Mouse {
public:
    // Of the image of the game, in pixels. Empty without a window.
    std::optional<Pixel> size();
    void move(Pixel at);
    void press(bool down);
    // The game changes from the gamepad to the mouse with a button of it, and
    // that click is lost. The game gives nothing to the last side button.
    void wake();
    void leave(); // the game reads the mouse of the PC again

private:
    void send(unsigned message, std::uintptr_t held);

    void* window_ = nullptr;
    Pixel at_{};
    bool hooked_ = false, down_ = false;
};

} // namespace coc
