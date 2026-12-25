// Puts the two hands of the character's own mesh where those of the player are,
// and folds the rest of the body away into the wrists. See docs/maos.md.
//
// Everything is in the space of the mesh, in Unreal's axes and units.
#pragma once

#include "body.hpp"
#include "math.hpp"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace coc {

// Where a bone is, as Unreal keeps it in memory: three groups of four floats.
struct Bone {
    Quat rotation;
    Vec3 position;
    float unused_1 = 0;
    Vec3 scale{1, 1, 1};
    float unused_2 = 0;
};
static_assert(sizeof(Bone) == 48);

inline constexpr int kLeft = 0, kRight = 1; // of anything there are two of

// Which bones matter, by their place in the mesh. Every outfit has its own.
struct HandBones {
    int hand = -1;
    std::array<std::array<int, 3>, 5> fingers{}; // the thumb first, from the palm to the tip
};
struct Skeleton {
    int count = 0;
    std::array<HandBones, 2> hands;
    std::vector<int> others; // to fold away
    std::vector<int> sides; // of each of the others, the hand it goes to
    std::vector<int> carried; // by a hand, but not a finger
    std::vector<int> carried_by;
};

// Empty if the hands are not all there. The parent of a bone comes before it, and
// the first one has none (-1). What the camera of the game follows stays.
std::optional<Skeleton> find_skeleton(const std::vector<std::string>& names, const std::vector<int>& parents);

// How far the fingers are closed, from 0 to 1.
struct Grasp {
    float index = 0; // with the trigger
    float others = 0; // with the grip
    bool keep = false; // as the game has them, around what it put in the hand
};

struct HandPose {
    Vec3 grip; // the centre of the palm
    Quat rotation; // of the controller: forward, right and up
    float size = 1;
    Grasp grasp;
};

// Fine adjustment, for the right hand. The left one is its mirror image.
struct HandOffset {
    Vec3 move; // forward, outwards and up, in units
    Rotator turn;
};
// Both in the axes of the controller.
Pose adjusted(Pose grip, const HandOffset& offset, int side);

// Changes the pose of the animation. A hand without a place folds away too.
void pose_hands(std::span<Bone> bones, const Skeleton& skeleton, const std::array<std::optional<HandPose>, 2>& hands);

// Closes and opens the fingers in a moment, and not at once.
class Fingers {
public:
    Grasp update(bool trigger, bool grip, float seconds);

private:
    Grasp grasp_;
};

} // namespace coc
