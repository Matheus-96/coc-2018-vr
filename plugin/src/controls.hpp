// The Touch: the letters of its buttons as those of the game, and the pointer of
// the main hand in the menus. UEVR already makes them a gamepad. See
// docs/controles.md.
#pragma once

#include "config.hpp"
#include "mouse.hpp"
#include "pointer.hpp"
#include "room.hpp"
#include "screen.hpp"

#include <windows.h>
#include <Xinput.h>

#include <atomic>
#include <optional>

namespace coc {

class Controls {
public:
    // On the game thread, once per frame, after the panel was placed.
    void tick(const Settings& settings, std::optional<Screen> screen, const Room& room);
    // What the game is about to read, after UEVR put the Touch in it.
    void read_gamepad(std::uint32_t result, std::uint32_t index, XINPUT_STATE& state);
    // Writes in the log every change of what the game reads. For the developer.
    void log_input() { log_ = true; }

private:
    void point(const Settings& settings, const Room& room);

    Mouse mouse_;
    Pointer pointer_;
    std::atomic<bool> left_handed_ = false;
    std::atomic<bool> pointing_ = false; // at the panel, with the main hand
    std::atomic<bool> confirms_ = false; // the trigger, where nothing is pointed at
    std::atomic<bool> other_used_ = false; // the sticks or the buttons, since the last frame
    bool swallow_ = false; // the trigger, until it is let go
    bool log_ = false;
    XINPUT_GAMEPAD logged_{};
};

} // namespace coc
