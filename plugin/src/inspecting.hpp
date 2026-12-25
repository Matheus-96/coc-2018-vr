// The object that the game shows to be inspected turns as the main hand does.
// The game films it apart from the world and puts the image on the panel, so it
// stays there. See docs/inspecao.md.
#pragma once

#include "config.hpp"
#include "game_screen.hpp"
#include "inspect.hpp"
#include "room.hpp"

#include <uevr/API.hpp>


namespace coc {

class Inspecting {
public:
    // On the game thread, once per frame, before the game.
    void tick(const Settings& settings, const GameScreen& screen, const Room& room);

private:
    using Object = uevr::API::UObject;

    bool find();

    HandTurn turn_;
    Hand hand_ = Hand::right; // the one that turns it
    Object* inspector_ = nullptr; // only while the object is inspected
    int enabled_at_ = 0, rotation_at_ = 0, size_ = 0; // of each object on display
    const uevr::API::FBoolProperty* enabled_ = nullptr;
    bool searched_ = false, logged_ = false; // since it was opened
};

} // namespace coc
