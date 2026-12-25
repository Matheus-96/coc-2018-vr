// The object that the game shows to be inspected turns as the main hand does.
// The game films it apart from the world and puts the image on the panel, so it
// stays there. See docs/inspecao.md.
#pragma once

#include "config.hpp"
#include "inspect.hpp"
#include "room.hpp"
#include "screen.hpp"

#include <uevr/API.hpp>

#include <cstddef>
#include <optional>

namespace coc {

class Inspecting {
public:
    // On the game thread, once per frame, before the game and after the panel was
    // placed.
    void tick(const Settings& settings, std::optional<Screen> screen, const Room& room);

private:
    using Object = uevr::API::UObject;

    bool find();

    HandTurn turn_;
    Object* inspector_ = nullptr; // only while the object is inspected
    int enabled_at_ = 0, rotation_at_ = 0, size_ = 0; // of each object on display
    const uevr::API::FBoolProperty* enabled_ = nullptr;
    bool logged_ = false;
};

} // namespace coc
