// Puts the character under the head of the player, and gives UEVR a camera that
// only the head turns. See docs/corpo.md.
#pragma once

#include "body.hpp"
#include "config.hpp"
#include "crouch.hpp"
#include "game_screen.hpp"
#include "menu_button.hpp"
#include "room.hpp"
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
    explicit Player(Room& room) : room_(room) {}

    // Both on the game thread. The first once per frame, before the game. The
    // second for each eye, before UEVR adds the head to the camera of the game.
    void tick(const Settings& settings, const GameScreen& screen, Show show, float seconds);
    // Whether the player asked for it in this frame.
    bool was_recentred() const { return recentred_; }
    // How dark the edges of the view have to be now, from 0 to 1.
    float vignette() const { return vignette_; }
    // Of the map, with the scale that the player chose.
    float units_per_meter(float map) const { return map * scale_; }
    void move_camera(Vec3& position, Rotator& rotation, float units_per_meter);
    // What the game is about to read, after UEVR put the Touch in it.
    void read_gamepad(std::uint32_t result, std::uint32_t index, XINPUT_STATE& state);
    // The same, when the buttons are already the ones that the game gets.
    void see_buttons(std::uint32_t result, std::uint32_t index, const XINPUT_STATE& state);

private:
    using Object = uevr::API::UObject;

    struct Sweep {
        Vec3 moved;
        Vec3 normal; // of what was hit
    };

    Tracking tracking() const;
    // Both say whether the player moves with the stick.
    bool move(const Settings& settings, const GameScreen& screen, float seconds);
    bool walk_and_turn(Object* pawn, Object* controller, float seconds);
    void turn_about_eyes(float yaw, float turn, float body_turn);
    void recentre();
    void settle(bool height);
    void step_under_head(Object* pawn);
    Vec3 push(Object* pawn, Vec3 wanted);
    bool hides(Object* pawn);
    void crouch(Object* pawn);
    float ceiling_over(Object* pawn, float feet);
    void follow_crouch(Object* pawn, float seconds);
    Sweep sweep(Object* pawn, Vec3 wanted);

    Room& room_;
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
    Lean lean_;
    Vec3 reach_from_; // what the eyes stay close to, from the character
    bool hidden_ = false; // in a hiding place, or on the way in or out
    Vec3 place_; // of the character, in the last frame
    bool settled_ = false, height_set_ = false;
    Crouch crouch_;
    bool crouch_started_ = false, crouch_missing_ = false; // the second is already in the log
    bool crouch_told_ = false; // what the game was
    double crouch_waits_ = 0; // until when it may not have taken it
    Turning turning_;
    VignetteFade fade_;
    float vignette_ = 0;
    bool recentred_ = false;
    Show show_ = Show::world;
    bool cut_ = false; // a conversation, a scene or a video
    float facing_ = 0; // of the head in the room, when it started
    bool sweep_missing_ = false; // already in the log

    MenuButton menu_;
    std::atomic<bool> recentre_ = false;
    std::atomic<float> stick_ = 0; // that turns, positive to the right
    std::atomic<bool> crouch_pressed_ = false;
    bool crouch_down_ = false; // the button
    std::atomic<bool> turns_ = false; // with the stick, instead of the game
};

} // namespace coc
