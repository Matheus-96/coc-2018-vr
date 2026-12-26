#include "belongings.hpp"

#include "check.hpp"

#include <algorithm>

using namespace coc;

namespace {

using At = Belonging::At;
constexpr float kFrame = 1 / 72.0f;
const int kLamp = 0, kGun = 0, kLighter = 0;

// The game: it does what it is asked after some frames, and has one light at a time.
struct Game {
    Belongings things;
    std::vector<Seen> seen{{}, {}, {}};
    Now now;
    int delay = 20;
    std::vector<int> left{0, 0, 0}; // frames to change
    int asked = 0;

    Game() {
        now.playing = true;
        now.seconds = kFrame;
        now.torso = Torso{{0, 0, 140}, {}, 100};
        rest();
        things.own({{&kLamp, Spot::light}, {&kGun, Spot::weapon}, {&kLighter, Spot::chest}});
    }
    void rest() {
        now.hands[kLeft].palm = Pose{{60, -40, 130}, {}};
        now.hands[kRight].palm = Pose{{60, 40, 130}, {}};
    }
    const Belonging& lamp() const { return things.all()[0]; }
    const Belonging& gun() const { return things.all()[1]; }
    const Belonging& lighter() const { return things.all()[2]; }

    void request(std::size_t i) {
        if (left[i] == 0) left[i] = delay;
    }
    void frame(int count = 1) {
        for (; count > 0; --count) {
            for (std::size_t i = 0; i < 3; ++i) {
                const Belonging& each = things.all()[i];
                if (each.at == At::hand) seen[i].pose = now.hands[each.side].palm.value_or(Pose{});
                if (left[i] > 0 && --left[i] == 0) {
                    seen[i].shown = !seen[i].shown;
                    if (i != 1 && seen[i].shown) seen[2 - i].shown = false;
                }
            }
            const auto floor = [](Vec3 from, Vec3 to, float radius) -> std::optional<Hit> {
                if (to.z >= radius) return std::nullopt;
                return Hit{{to.x, to.y, std::max(radius, std::min(from.z, radius))}, {0, 0, 1}};
            };
            for (const void* const id : things.update(now, seen, floor)) {
                ++asked;
                request(std::ranges::find(things.all(), id, &Belonging::id) - things.all().begin());
            }
        }
    }
    void grip(int side, bool down) {
        now.hands[side].grip = down;
        frame();
    }
    void move(int side, Vec3 to) {
        now.hands[side].palm = Pose{to, {}};
        frame();
    }
    Vec3 spot(Spot which) const { return place_of(which, *now.torso, now.main_side, now.height); }
    void draw(int side, Spot which) {
        move(side, spot(which));
        grip(side, true);
        rest();
        frame(100);
    }
};

void places_follow_the_chest() {
    const Torso torso{{100, 0, 140}, quat_from_rotator({0, 90, 0}), 100};
    const Vec3 light = place_of(Spot::light, torso, kRight, 0), weapon = place_of(Spot::weapon, torso, kRight, 0), chest = place_of(Spot::chest, torso, kRight, 0);
    CHECK(light.x > 110 && weapon.x < 90); // facing +Y, the left is at +X
    CHECK(light.y > 0 && light.z < 110 && chest.z > 115);
    CHECK(length(place_of(Spot::light, torso, kLeft, 0) - weapon) < 1e-3f);
    CHECK(length(place_of(Spot::weapon, torso, kLeft, 0) - light) < 1e-3f);
    CHECK(place_of(Spot::chest, torso, kLeft, 0).x < 100 && chest.x > 100);
    CHECK(close_to(place_of(Spot::light, torso, kRight, 10).z, light.z + 10, 1e-2f));
}

void the_chest_follows_only_a_head_at_rest() {
    Facing facing;
    CHECK(close_to(facing.update(0, 30, false, kFrame), 30)); // the game was looking elsewhere
    for (int i = 0; i < 72; ++i) facing.update(0, 30, false, kFrame);
    CHECK(close_to(facing.update(0, 30, false, kFrame), 30));
    for (int i = 0; i < 144; ++i) facing.update(0, 30, false, kFrame);
    CHECK(close_to(facing.update(0, 30, false, kFrame), 0));
    // A glance, and back.
    for (int i = 0; i <= 25; ++i) facing.update(static_cast<float>(i), 30, false, kFrame);
    CHECK(close_to(facing.update(25, 30, false, kFrame), 0, 1e-2f));
    for (int i = 25; i >= 0; --i) facing.update(static_cast<float>(i), 30, false, kFrame);
    CHECK(close_to(facing.update(0, 30, false, kFrame), 0, 1e-2f));
    // Looking for something on the waist.
    facing.update(-25, 30, true, kFrame);
    for (int i = 0; i < 300; ++i) facing.update(-25, 30, true, kFrame);
    CHECK(close_to(facing.update(-25, 30, true, kFrame), 0, 1e-2f));
    // As far as a neck goes, also across the back.
    CHECK(close_to(facing.update(170, 30, false, kFrame), 140) && close_to(facing.update(-170, 30, false, kFrame), 160));
    // Walking turned the body.
    CHECK(close_to(facing.update(-170, -165, false, kFrame), -165));
}

void a_lean_does_not_take_it_out_of_the_grip() {
    Game game;
    game.draw(kLeft, Spot::light);
    game.move(kRight, {60, 200, 130});
    game.request(0);
    game.frame(100);
    CHECK(game.lamp().at == At::body && !game.seen[0].shown);
    game.request(0);
    game.frame(100);
    CHECK(game.lamp().at == At::hand && game.lamp().side == kLeft && game.lamp().gripped);
    // Let go in the meantime, it is of the button.
    game.request(0);
    game.frame(100);
    game.grip(kLeft, false);
    game.request(0);
    game.frame(100);
    CHECK(game.lamp().at == At::hand && !game.lamp().gripped && game.asked == 1);
}

void the_grip_draws_and_puts_away() {
    Game game;
    game.frame(5);
    CHECK(game.gun().at == At::body && !game.things.arrived(kRight));
    game.move(kRight, game.spot(Spot::weapon));
    CHECK(game.things.arrived(kRight) && !game.things.arrived(kLeft));
    game.frame();
    CHECK(!game.things.arrived(kRight) && !game.things.takes_grip(kRight));
    game.grip(kRight, true);
    CHECK(game.gun().at == At::hand && game.gun().side == kRight && game.things.takes_grip(kRight) && game.asked == 1);
    game.rest();
    game.frame(200);
    CHECK(game.gun().at == At::hand && game.seen[1].shown && game.asked == 1);
    game.move(kRight, game.spot(Spot::weapon));
    CHECK(game.things.arrived(kRight));
    game.grip(kRight, false);
    CHECK(game.gun().at == At::body && !game.things.arrived(kRight) && !game.things.takes_grip(kRight));
    game.frame(200);
    CHECK(game.gun().at == At::body && !game.seen[1].shown && game.asked == 2);
}

void another_place_is_not_its_place() {
    Game game;
    game.draw(kRight, Spot::weapon);
    game.move(kRight, game.spot(Spot::light));
    CHECK(!game.things.arrived(kRight));
    game.grip(kRight, false);
    CHECK(game.gun().at == At::floor);
}

void it_changes_hands() {
    Game game;
    game.draw(kLeft, Spot::light);
    CHECK(game.lamp().side == kLeft && game.seen[0].shown);
    game.move(kRight, {60, -30, 130});
    game.grip(kRight, true);
    CHECK(game.lamp().at == At::hand && game.lamp().side == kRight);
    game.grip(kLeft, false);
    game.frame(200);
    CHECK(game.lamp().at == At::hand && game.lamp().side == kRight && game.asked == 1);
    game.grip(kRight, false);
    CHECK(game.lamp().at == At::floor);
}

void let_go_it_falls_and_is_picked_up() {
    Game game;
    game.draw(kRight, Spot::weapon);
    game.grip(kRight, false);
    CHECK(game.gun().at == At::floor && game.asked == 2);
    game.frame(300);
    CHECK(game.gun().fall.rests() && game.gun().fall.centre().z < 5 && !game.seen[1].shown);
    const Vec3 there = game.gun().fall.centre();
    game.move(kRight, there + Vec3{0, 0, 26});
    game.grip(kRight, true);
    CHECK(game.gun().at == At::floor);
    game.grip(kRight, false);
    game.move(kRight, there + Vec3{0, 0, 24});
    CHECK(game.things.arrived(kRight));
    game.grip(kRight, true);
    CHECK(game.gun().at == At::hand);
    game.frame(200);
    CHECK(game.gun().at == At::hand && game.seen[1].shown);
}

// Before the game even put it away.
void caught_in_the_air() {
    for (const int wait : {1, 10, 19, 20, 21, 25}) {
        Game game;
        game.draw(kRight, Spot::weapon);
        game.grip(kRight, false);
        game.frame(wait);
        game.move(kRight, game.gun().fall.centre());
        game.grip(kRight, true);
        game.frame(200);
        CHECK(game.gun().at == At::hand && game.seen[1].shown);
    }
}

void far_away_it_comes_back() {
    Game game;
    game.draw(kRight, Spot::weapon);
    game.grip(kRight, false);
    game.frame(300);
    game.now.torso->shoulders = {-900, 0, 140};
    game.frame();
    CHECK(game.gun().at == At::floor);
    game.now.torso->shoulders = {-960, 0, 140};
    game.frame();
    CHECK(game.gun().at == At::body);
}

void a_light_let_go_goes_on_burning() {
    Game game;
    game.draw(kLeft, Spot::light);
    game.grip(kLeft, false);
    game.frame(300);
    CHECK(game.lamp().at == At::floor && game.lamp().fall.rests() && game.seen[0].shown && game.asked == 1);
    // The button of the game puts it out and lights it again, there.
    game.request(0);
    game.frame(100);
    CHECK(game.lamp().at == At::floor && !game.seen[0].shown && game.asked == 1);
    game.request(0);
    game.frame(100);
    CHECK(game.lamp().at == At::floor && game.seen[0].shown && game.asked == 1);
    game.move(kLeft, game.lamp().fall.centre());
    game.grip(kLeft, true);
    game.frame(100);
    CHECK(game.lamp().at == At::hand && game.seen[0].shown && game.asked == 1);
}

void another_light_puts_out_the_one_on_the_floor() {
    Game game;
    game.draw(kLeft, Spot::light);
    game.grip(kLeft, false);
    game.draw(kRight, Spot::chest);
    CHECK(game.lighter().at == At::hand && game.seen[2].shown && game.lamp().at == At::floor && !game.seen[0].shown && game.asked == 2);
    // And picked up it is lit again.
    game.move(kLeft, game.lamp().fall.centre());
    game.grip(kLeft, true);
    game.frame(100);
    CHECK(game.lamp().at == At::hand && game.seen[0].shown && game.lighter().at == At::body && game.asked == 3);
}

void far_away_a_light_is_put_away() {
    Game game;
    game.draw(kLeft, Spot::light);
    game.grip(kLeft, false);
    game.frame(300);
    game.now.torso->shoulders = {-960, 0, 140};
    game.frame(100);
    CHECK(game.lamp().at == At::body && !game.seen[0].shown && game.asked == 2);
}

void the_button_goes_on_working() {
    Game game;
    game.request(1);
    game.frame(100);
    CHECK(game.gun().at == At::hand && game.gun().side == kRight && !game.gun().gripped);
    game.request(1);
    game.frame(100);
    CHECK(game.gun().at == At::body && game.asked == 0);
    // From the floor to the hand.
    game.draw(kRight, Spot::weapon);
    game.grip(kRight, false);
    game.frame(200);
    CHECK(game.gun().at == At::floor);
    game.request(1);
    game.frame(100);
    CHECK(game.gun().at == At::hand && !game.gun().gripped);
    // The grip of what the button took out holds it, and then lets go.
    game.grip(kRight, true);
    CHECK(game.gun().gripped && game.things.takes_grip(kRight));
    game.grip(kRight, false);
    CHECK(game.gun().at == At::floor);
}

void a_door_is_still_opened_with_a_lamp_in_the_hand() {
    Game game;
    game.request(0);
    game.frame(100);
    game.now.hands[kLeft].at_thing = true;
    game.grip(kLeft, true);
    CHECK(!game.lamp().gripped && !game.things.takes_grip(kLeft));
    game.grip(kLeft, false);
    CHECK(game.lamp().at == At::hand);
}

void one_light_at_a_time() {
    Game game;
    game.draw(kLeft, Spot::light);
    game.draw(kRight, Spot::chest);
    CHECK(game.lighter().at == At::hand && game.lighter().side == kRight && game.lamp().at == At::body);
}

void the_left_handed_have_it_mirrored() {
    Game game;
    game.now.main_side = kLeft;
    game.request(0);
    game.request(1);
    game.frame(100);
    CHECK(game.gun().side == kLeft && game.lamp().side == kRight);
}

void nothing_falls_in_a_menu() {
    Game game;
    game.draw(kRight, Spot::weapon);
    game.now.playing = false;
    game.frame();
    game.grip(kRight, false);
    game.frame(100);
    game.now.playing = true;
    game.frame(10);
    CHECK(game.gun().at == At::hand && !game.gun().gripped);
}

void the_game_may_refuse() {
    Game game;
    game.delay = 1000000;
    game.draw(kRight, Spot::weapon);
    game.frame(1000);
    CHECK(game.gun().at == At::body && game.asked == 3);
}

void only_what_the_game_gave() {
    Game game;
    game.draw(kLeft, Spot::light);
    const int torch = 0;
    game.things.own({{&kLamp, Spot::light}, {&torch, Spot::light}});
    CHECK(game.things.all().size() == 2 && game.lamp().at == At::hand && game.things.all()[1].at == At::body);
    CHECK(game.lamp().row == 0 && game.things.all()[1].row == 1);
    game.things.own({});
    CHECK(game.things.all().empty());
    game.seen.clear();
    CHECK(game.things.update(game.now, game.seen, [](Vec3, Vec3, float) { return std::optional<Hit>{}; }).empty());
}

} // namespace

int main() {
    places_follow_the_chest();
    the_chest_follows_only_a_head_at_rest();
    a_lean_does_not_take_it_out_of_the_grip();
    the_grip_draws_and_puts_away();
    another_place_is_not_its_place();
    it_changes_hands();
    let_go_it_falls_and_is_picked_up();
    caught_in_the_air();
    far_away_it_comes_back();
    a_light_let_go_goes_on_burning();
    another_light_puts_out_the_one_on_the_floor();
    far_away_a_light_is_put_away();
    the_button_goes_on_working();
    a_door_is_still_opened_with_a_lamp_in_the_hand();
    one_light_at_a_time();
    the_left_handed_have_it_mirrored();
    nothing_falls_in_a_menu();
    the_game_may_refuse();
    only_what_the_game_gave();
    return test_result();
}
