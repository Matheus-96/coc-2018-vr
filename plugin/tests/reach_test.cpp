#include "reach.hpp"

#include "check.hpp"

#include <vector>

using namespace coc;

namespace {

const int a = 0, b = 0, c = 0;

void reaches_the_closest() {
    Reach reach;
    std::vector<Thing> things{{&a, 19}, {&b, 12}, {&c, 40, 5}};
    reach.update(things);
    CHECK(reach.at() == &b && reach.arrived() && reach.target() == &b);
    reach.update(things);
    CHECK(!reach.arrived()); // only once
    things[0].distance = 5;
    reach.update(things);
    CHECK(reach.at() == &a && reach.arrived());
}

void has_a_limit_that_depends_on_the_thing() {
    Reach reach;
    reach.update(std::vector<Thing>{{&a, 20.5f}});
    CHECK(!reach.at() && !reach.target());
    reach.update(std::vector<Thing>{{&a, 20}});
    CHECK(reach.at() == &a);
    reach.update(std::vector<Thing>{{&a, 22}}); // it was there already
    CHECK(reach.at() == &a && !reach.arrived());
    reach.update(std::vector<Thing>{{&a, 24}});
    CHECK(!reach.at());
    reach.update(std::vector<Thing>{{&b, 30, 180, true}});
    CHECK(reach.at() == &b);
    reach.reset();
    reach.update(std::vector<Thing>{{&b, 30.5f, 180, true}});
    CHECK(!reach.at());
}

void points_at_what_is_far() {
    Reach reach;
    reach.update(std::vector<Thing>{{&a, 150, 11}, {&b, 180, 4}, {&c, 90, 13}});
    CHECK(!reach.at() && !reach.arrived() && reach.target() == &b);
    // What is close comes first, wherever the hand points.
    reach.update(std::vector<Thing>{{&a, 15, 90}, {&b, 180, 4}});
    CHECK(reach.target() == &a);
    reach.update({});
    CHECK(!reach.target());
    // The game would refuse what is too far from the eyes, unless a hand is on it.
    reach.update(std::vector<Thing>{{&a, 150, 4, false, false}, {&b, 180, 11}});
    CHECK(reach.target() == &b);
    reach.update(std::vector<Thing>{{&a, 15, 90, false, false}});
    CHECK(reach.target() == &a);

    CHECK(close_to(angle_to({1, 0, 0}, {0, 0, 2}, {2, 0, 1}), 45, 1e-2f));
    CHECK(close_to(angle_to({}, {1, 0, 0}, {-3, 0, 0}), 180, 1e-2f));
}

void grips() {
    Grip grip;
    grip.update(true, nullptr, true); // nothing there: it is for the game
    CHECK(!grip.taken() && !grip.holds() && grip.missed());
    grip.update(true, &a, true); // and moving it to something is not a press
    CHECK(!grip.taken() && !grip.holds());
    grip.update(false, &a, true);
    grip.update(true, &a, true);
    CHECK(grip.taken() && grip.holds() == &a);
    grip.update(true, &b, true); // until it is let go
    CHECK(grip.holds() == &a);
    grip.update(true, &a, false); // it opened a document
    CHECK(grip.taken() && !grip.holds());
    grip.update(true, &a, true);
    CHECK(grip.taken() && !grip.holds());
    grip.update(false, &a, true);
    CHECK(!grip.taken());
}

} // namespace

int main() {
    reaches_the_closest();
    has_a_limit_that_depends_on_the_thing();
    points_at_what_is_far();
    grips();
    return test_result();
}
