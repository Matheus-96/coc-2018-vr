// Makes the character follow the player: the body turns to where the head
// looks and walks under it, and the head alone decides what is seen.
// See docs/corpo.md.
//
// The room is the space the player moves in, in Unreal's axes and units. Its
// centre is the standing origin of UEVR, which is where the game puts the eyes.
#pragma once

#include "math.hpp"

namespace coc {

inline constexpr float kReach = 15.0f; // of the eyes beyond the body, in units
inline constexpr float kNeckBehind = 0.08f, kNeckBelow = 0.10f; // of the eyes, in metres

// UEVR's idea of where the room is, in OpenXR's axes and metres.
struct Tracking {
    Vec3 origin;
    Quat offset;
    float units_per_meter = kDefaultUnitsPerMeter;
};

struct Pose {
    Vec3 position;
    Quat rotation;
};

Pose room_from_headset(Pose headset, const Tracking& tracking);
// A change of the origin that moves everything in the room by this much.
Vec3 origin_shift(Vec3 room, const Tracking& tracking);
// The same height and direction of the head become the ones of the game, with
// the neck over the body.
Tracking recentred(Pose headset, Tracking tracking);

// Where a head faces, in degrees, also when it looks straight up or down.
float heading(Quat rotation);
Vec3 neck_of(Pose head, float units_per_meter);

// What is left of a movement after hitting something, along its surface.
Vec3 slide(Vec3 left, Vec3 normal);
// The room turned by this much, and the camera with the character. Moves the head
// in the room so that the eyes stay where they were in the world.
Vec3 turned_about_the_eyes(Vec3 head, Vec3 old_camera, Vec3 camera, float yaw, float turn);
// How much further than the reach the eyes are, horizontally from the body.
Vec3 beyond_reach(Vec3 eyes);

// How far the game leans the camera out from the character, which it leaves in
// place. The camera is seen from the character, and the yaw is the one of the
// character.
class Lean {
public:
    Vec3 offset(Vec3 camera, float yaw, bool leaning);

private:
    Vec3 rest_; // of the camera, ahead and to the right
};

enum class Play {
    free, // the player moves the character
    held, // the game moves it for a moment, as in the opening of a door
    other, // a menu or a dialogue, that may use another camera
};

class Body {
public:
    // A character that just appeared looks to where the player does.
    void start(float camera_yaw, Rotator control, float head_yaw);
    void stop() { started_ = false; }
    bool started() const { return started_; }

    // The direction the character has to have, given the one the game left it
    // with. The turn is what the player asked for with the stick, in degrees
    // and positive to the right. The room turns by as much.
    Rotator follow(Rotator control, Quat head, float turn, bool walking, float seconds);
    // To be called instead, when the character is not to be turned.
    void rest() { following_ = false; }
    // A conversation or a scene started: whatever it does to the character, the
    // player looks the same way after it. Unless it took them somewhere else.
    void keep_view() { keep_ = true; }
    void let_go() { keep_ = false; }
    // The game shows something else than what the character sees.
    void leave() { following_ = false, play_ = Play::other; }

    // The direction of the room in the world. The camera is the one of the game.
    float view_yaw(Play play, float camera_yaw);
    float room_yaw() const { return room_yaw_; }

    // After the room itself turned, so that the head now faces along it.
    void recentre(Play play, float old_head_yaw);

private:
    bool started_ = false;
    bool following_ = false;
    bool keep_ = false;
    bool align_ = false; // the body with the head, at once
    Play play_ = Play::other;
    float room_yaw_ = 0;
    float camera_yaw_ = 0; // of the game, when the room had this direction
    float control_yaw_ = 0; // the last one given to the game
};

} // namespace coc
