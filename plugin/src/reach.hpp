// What each hand reaches for in the game: the closest thing to it, or what it
// points at. See docs/maos.md.
#pragma once

#include "math.hpp"

#include <optional>
#include <span>

namespace coc {

inline constexpr float kReachThing = 20, kReachDocument = 30; // of a hand, in units

// Something that the game lets the player use now.
struct Thing {
    const void* id = nullptr; // only to be compared
    float distance = 0; // from the hand to it, in units
    float angle = 180; // from where the hand points, in degrees
    bool document = false;
    bool in_range = true; // of the eyes, for the game. Only what is pointed at has to be
};

float angle_to(Vec3 from, Vec3 direction, Vec3 thing);

class Reach {
public:
    // Once per frame. What the hand is at stays a bit beyond the reach, so that a
    // hand at the edge of it does not come and go.
    void update(std::span<const Thing> things);
    void reset() { at_ = nullptr, arrived_ = false; }

    // Whether the hand got to something in this frame.
    bool arrived() const { return arrived_; }
    const void* at() const { return at_; } // within the reach, or null
    // What the grip uses: that, or what is pointed at.
    const void* target() const { return at_ ? at_ : aimed_; }

private:
    const void* at_ = nullptr;
    const void* aimed_ = nullptr;
    bool arrived_ = false;
};

// The grip of one hand: either it uses something until it is let go, or it is
// left for the game.
class Grip {
public:
    // The target is what the hand has at the moment of the press.
    void update(bool down, const void* target, bool allowed);
    const void* holds() const { return holds_; } // null if nothing is in use
    bool missed() const { return missed_; } // pressed in this frame, at nothing
    bool taken() const { return taken_; } // the game is not to know that it is down

private:
    bool down_ = false, taken_ = false, missed_ = false;
    const void* holds_ = nullptr;
};

} // namespace coc
