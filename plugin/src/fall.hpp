// How something that was let go falls: the weight, what it hits and how it comes
// to rest. The mod does it, and not the engine: the lamp of the game has no body
// that the engine can move, and the revolver shot away from what it touched.
// See docs/objetos.md.
#pragma once

#include "body.hpp"
#include "math.hpp"

#include <functional>
#include <optional>

namespace coc {

// Of the thing itself, in its own axes and units.
struct Solid {
    Vec3 centre; // from its origin
    float radius = 3; // of the ball that it is for what it hits
    Vec3 side{0, 1, 0}; // this one, or the opposite, is up when it lies on the floor
};

struct Hit {
    Vec3 centre; // of the ball, where it stopped
    Vec3 normal; // out of the surface
};
// The first thing in the way of a ball, if any.
using Cast = std::function<std::optional<Hit>(Vec3 from, Vec3 to, float radius)>;

class Fall {
public:
    // The chest is where the player can have it from: a hand may be inside a wall.
    void start(Pose at, Vec3 velocity, const Solid& solid, Vec3 chest, const Cast& cast);
    void step(float seconds, float units_per_meter, const Cast& cast);

    bool rests() const { return rests_; }
    Pose pose() const; // of its origin
    Vec3 centre() const { return centre_; }

private:
    Solid solid_;
    Vec3 centre_, velocity_;
    Quat rotation_;
    bool touched_ = false, rests_ = false;
};

} // namespace coc
