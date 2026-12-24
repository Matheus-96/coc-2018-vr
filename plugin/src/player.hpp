// Puts the character under the head of the player, and gives UEVR a camera that
// only the head turns. See docs/corpo.md.
#pragma once

#include "body.hpp"
#include "config.hpp"
#include "menu_button.hpp"
#include "steady.hpp"
#include "turning.hpp"
#include "vignette.hpp"

#include <uevr/API.hpp>

#include <windows.h>
#include <Xinput.h>

#include <atomic>
#include <vector>

namespace coc {

class Player {
public:
    // Both on the game thread. The first once per frame, before the game. The
    // second for each eye, before UEVR adds the head to the camera of the game.
    void tick(const Settings& settings, float seconds);
    // How dark the edges of the view have to be now, from 0 to 1.
    float vignette() const { return vignette_; }
    void move_camera(Vec3& position, Rotator& rotation, float units_per_meter);
    // What the game is about to read, after UEVR put the Touch in it.
    void read_gamepad(std::uint32_t result, std::uint32_t index, XINPUT_STATE& state);

private:
    using Object = uevr::API::UObject;

    struct Sweep {
        Vec3 moved;
        Vec3 normal; // of what was hit
    };

    Tracking tracking() const;
    Play find_play(Object* pawn);
    // Both say whether the player moves with the stick.
    bool move(const Settings& settings, float seconds);
    bool walk_and_turn(Object* pawn, Object* controller, float seconds);
    void turn_about_eyes(float yaw, float turn, float body_turn);
    void recentre();
    void settle(bool height);
    void step_under_head(Object* pawn);
    Vec3 push(Object* pawn, Vec3 wanted);
    Sweep sweep(Object* pawn, Vec3 wanted);

    Settings settings_;
    int ticks_ = 0;
    float scale_ = 1; // the option of UEVR
    float units_per_meter_ = kDefaultUnitsPerMeter; // of the map, times the scale
    const void* pawn_ = nullptr; // whose view it is. Only to be compared
    Play play_ = Play::other;
    float free_for_ = 0; // seconds
    Body body_;
    SteadyView steady_;
    Vec3 camera_; // of the game, from the character
    Vec3 reach_from_; // what the eyes stay close to, from the character
    Vec3 place_; // of the character, in the last frame
    bool settled_ = false, height_set_ = false;
    Turning turning_;
    VignetteFade fade_;
    float vignette_ = 0;
    bool state_missing_ = false, sweep_missing_ = false; // already in the log

    MenuButton menu_;
    std::atomic<bool> recentre_ = false;
    std::atomic<float> stick_ = 0; // that turns, positive to the right
    std::atomic<bool> turns_ = false; // with the stick, instead of the game
};

} // namespace coc
