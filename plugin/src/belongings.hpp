// The things that the character has: in a hand, at their place on the body, or
// on the floor. The game goes on being the one who has them. Here is only where
// each one is seen, and when the game has to take it out or put it away.
// See docs/objetos.md.
#pragma once

#include "arms.hpp"
#include "fall.hpp"

#include <array>
#include <optional>
#include <vector>

namespace coc {

// Of a hand, in centimetres.
inline constexpr float kPickUp = 25, kDraw = 15, kPutAway = 20, kPass = 20;
inline constexpr float kTooFar = 10; // metres from the player, where it comes back by itself

// Lights are on the waist at the side of the other hand, the weapon at the side
// of the main one, and the lighter on the chest.
enum class Spot { light, weapon, chest };

// The middle of the shoulders and where they face: it does not follow the look.
struct Torso {
    Vec3 shoulders;
    Quat facing;
    float units_per_meter = kDefaultUnitsPerMeter;
};
Torso torso_of(const Shoulders& shoulders, float units_per_meter);

// Where the chest of the player faces. The body of the game may be as far from
// the head as a neck turns until the player walks, and that puts the waist a hand
// away from the real one. A look to the side, or down, does not turn it. The head
// at rest does, slowly. Everything in degrees, in the room.
class Facing {
public:
    float update(float head, float body, bool looks_down, float seconds);

private:
    bool known_ = false;
    float yaw_ = 0, head_ = 0, body_ = 0;
    float still_ = 0; // seconds
};

// The height is an adjustment of the player, in centimetres. More than one thing
// at the same spot go one behind the other.
Vec3 place_of(Spot spot, const Torso& torso, int main_side, float height, int row = 0);

struct Belonging {
    enum class At { body, hand, floor };
    // Told by who creates it.
    const void* id = nullptr; // only to be compared
    Spot spot = Spot::light;
    Solid solid;
    int row = 0; // among those of the same spot

    At at = At::body;
    int side = kLeft; // of the hand
    bool gripped = false; // it falls when the grip is let go
    bool hidden_in_grip = false; // the game put it away by itself, as when the character leans
    Fall fall; // on the floor

    // What the game was told, taken out or not, and still did not do.
    std::optional<bool> told;
    float waits = 0; // seconds
    int tries = 0;
    bool agreed = true; // the game already had it as it is here
};

struct HandNow {
    std::optional<Pose> palm; // empty if it is not in the game
    bool grip = false;
    bool at_thing = false; // of the game, that the grip would use
};

struct Now {
    bool playing = false; // the hands are of the player
    float seconds = 0;
    std::array<HandNow, 2> hands;
    std::optional<Torso> torso;
    int main_side = kRight;
    float height = 0;
};

// What the game says of each one, and where it is seen.
struct Seen {
    bool shown = false; // taken out
    bool busy = false; // still changing
    Pose pose; // only of what is in a hand
};

class Belongings {
public:
    // What the game gave to the player. Of those that were already here, nothing
    // changes. The others start at the body.
    void own(const std::vector<Belonging>& all);
    void clear() { all_.clear(); }
    // Once per frame, with one of the second for each belonging. The answer is
    // which ones the game is to take out, or put away if they are out.
    std::vector<const void*> update(const Now& now, const std::vector<Seen>& seen, const Cast& cast);

    const std::vector<Belonging>& all() const { return all_; }
    // The hand got to something of these in this frame.
    bool arrived(int side) const { return arrived_[side]; }
    // The grip is for these, and not for the game, until it is let go.
    bool takes_grip(int side) const { return takes_[side]; }

private:
    Belonging* in_hand(int side);
    Belonging* reachable(int side, const Now& now, const std::vector<Seen>& seen);
    static Vec3 home_of(const Belonging& thing, const Now& now);
    int free_hand(const Belonging& thing, int main_side);
    void take(Belonging& thing, int side);
    void let_go(Belonging& thing, const Now& now, const Pose& pose, const Cast& cast);

    std::vector<Belonging> all_;
    std::array<bool, 2> down_{}, takes_{}, arrived_{};
    std::array<const void*, 2> near_{};
    std::array<std::optional<Vec3>, 2> palms_; // of the last frame, from the shoulders
    std::array<Vec3, 2> speeds_{};
};

} // namespace coc
