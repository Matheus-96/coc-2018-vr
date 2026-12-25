#include "body.hpp"

#include "check.hpp"

using namespace coc;

namespace {

constexpr float kFrame = 1.0f / 72;

bool near(Vec3 a, Vec3 b, float tolerance = 1e-2f) { return length(a - b) < tolerance; }
bool same_angle(float a, float b, float tolerance = 1e-2f) { return std::fabs(shortest(a - b)) < tolerance; }
Quat turned(float yaw, float pitch = 0, float roll = 0) { return quat_from_rotator({pitch, yaw, roll}); }

void finds_the_head_in_the_room() {
    // OpenXR: right, up, backwards.
    const Tracking tracking{{1, 1.6f, 2}, {}};
    const Pose head = room_from_headset({{1.2f, 1.5f, 1.5f}, {}}, tracking);
    CHECK(near(head.position, {50, 20, -10}));
    CHECK(near(rotate(head.rotation, {1, 0, 0}), {1, 0, 0}));

    // Moving the origin moves the room, whatever way it is turned.
    Tracking other{{1, 1.6f, 2}, rotation_to_openxr(turned(70)), 50};
    const Pose headset{{0.3f, 1.8f, -1}, rotation_to_openxr(turned(-20, 10))};
    const Vec3 before = room_from_headset(headset, other).position;
    other.origin = other.origin + origin_shift({7, -3, 0}, other);
    CHECK(near(room_from_headset(headset, other).position, before + Vec3{7, -3, 0}));
}

void recentres() {
    const Tracking old{{4, 1, 4}, rotation_to_openxr(turned(33))};
    const Pose headset{{0.5f, 1.82f, -0.7f}, rotation_to_openxr(turned(130, -20, 5))};
    const Tracking now = recentred(headset, old);
    const Pose head = room_from_headset(headset, now);
    CHECK(same_angle(heading(head.rotation), 0, 0.05f));
    CHECK(::close_to(head.position.z, 0, 1e-2f)); // eyes at the height of the game
    const Vec3 neck = neck_of(head, now.units_per_meter);
    CHECK(near({neck.x, neck.y, 0}, {}));
    CHECK(near(rotate(head.rotation, {0, 0, 1}), rotate(turned(0, -20, 5), {0, 0, 1}))); // still level
}

void knows_where_the_head_faces() {
    for (float pitch = -100; pitch <= 80; pitch += 5) CHECK(same_angle(heading(turned(40, pitch)), 40, 0.05f));
    CHECK(same_angle(heading(turned(-170, -30, 20)), -170, 0.05f));
}

void only_turning_the_head_does_not_move_the_body() {
    const Vec3 neck = neck_of({{0, 0, 0}, turned(0)}, 100);
    CHECK(near(neck, {-8, 0, -10}));
    // The eyes go around the neck.
    const Quat aside = turned(90);
    const Vec3 eyes = neck - rotate(aside, {-8, 0, -10});
    CHECK(near(neck_of({eyes, aside}, 100), neck));
}

// Lets the head turn and gives back the direction of the body.
float turn_head(Body& body, float from, float to, float control, bool walking = false) {
    Rotator given{0, control, 0};
    for (int i = 0; i <= 72; ++i) given = body.follow(given, turned(from + (to - from) * static_cast<float>(i) / 72), 0, walking, kFrame);
    return given.yaw;
}

void turns_the_body_after_the_dead_zone() {
    Body body;
    body.start(100, {0, 100, 0}, 0);
    CHECK(body.started());
    CHECK(same_angle(turn_head(body, 0, 25, 100), 100));
    CHECK(same_angle(turn_head(body, 25, 80, 100), 150));
    CHECK(same_angle(turn_head(body, 80, 60, 150), 150));
    CHECK(same_angle(body.view_yaw(Play::free, 150), 100)); // and the world stays
}

void walks_to_where_the_head_looks() {
    Body body;
    body.start(0, {0, 0, 0}, 0);
    turn_head(body, 0, 25, 0);
    Rotator control = body.follow({0, 0, 0}, turned(25, -40), 0, true, kFrame);
    CHECK(control.yaw > 1 && control.yaw < 10); // not all at once
    CHECK(::close_to(control.pitch, -40, 0.05f)); // what it looks at is what it interacts with
    for (int i = 0; i < 10; ++i) control = body.follow(control, turned(25, -40), 0, true, kFrame);
    CHECK(same_angle(control.yaw, 25, 0.05f));
}

void only_the_stick_turns_the_world() {
    Body body;
    body.start(0, {0, 0, 0}, 0);
    Rotator control = body.follow({0, 0, 0}, turned(10), 0, false, kFrame);
    control = body.follow({5, 0, 0}, turned(10), 3, false, kFrame);
    CHECK(same_angle(body.view_yaw(Play::free, control.yaw), 3));
    CHECK(same_angle(control.yaw, 3)); // the body turns as much, inside the dead zone too
    CHECK(::close_to(control.pitch, 0, 0.05f));

    // The game pushes the character, also while the player turns.
    control.yaw -= 20;
    control = body.follow(control, turned(10), 0, false, kFrame);
    CHECK(same_angle(body.view_yaw(Play::free, control.yaw), 3));
    control.yaw += 5;
    control = body.follow(control, turned(10), 2, false, kFrame);
    CHECK(same_angle(body.view_yaw(Play::free, control.yaw), 5));

    // Across the angle where the sign changes, and a whole step at once.
    for (int i = 0; i < 100; ++i) control = body.follow(control, turned(10), 2.1f, false, kFrame);
    CHECK(same_angle(body.view_yaw(Play::free, control.yaw), 215, 0.1f));
    const float before = control.yaw;
    control = body.follow(control, turned(10), -45, false, kFrame);
    CHECK(same_angle(body.view_yaw(Play::free, control.yaw), 170, 0.1f));
    CHECK(same_angle(control.yaw, before - 45));
}

void turns_about_the_eyes() {
    // In the world, from the character: the camera of the game and then the head.
    const Vec3 head{30, -20, 5}, old_camera{1, 2, 60};
    const Vec3 camera = rotate(turned(45), old_camera);
    const Vec3 now = turned_about_the_eyes(head, old_camera, camera, 100, 45);
    CHECK(near(camera + rotate(turned(145), now), old_camera + rotate(turned(100), head)));
    CHECK(!near(now, head, 10)); // it is not the centre of the room
}

void keeps_the_view_while_the_game_moves_the_character() {
    Body body;
    body.start(50, {0, 50, 0}, 20); // turned in the room when it began
    CHECK(same_angle(body.view_yaw(Play::free, 50) + 20, 50));
    body.follow({0, 50, 0}, turned(20), 0, false, kFrame);

    // A door: turns a little and comes back to the player.
    body.rest();
    CHECK(same_angle(body.view_yaw(Play::held, 65), 30));
    body.follow({0, 65, 0}, turned(20), 0, false, kFrame);
    CHECK(same_angle(body.view_yaw(Play::free, 65), 30));

    // Into a wardrobe: comes out of it facing the other way.
    body.rest();
    CHECK(same_angle(body.view_yaw(Play::held, 200), 30));
    const Rotator control = body.follow({0, 230, 0}, turned(20), 0, false, kFrame);
    CHECK(same_angle(body.view_yaw(Play::free, 230) + 20, 230));
    CHECK(same_angle(control.yaw, 230));
}

// As in the opening of the game: the character had followed the head for a
// moment, and the scene puts it back where it was.
void a_scene_that_ends_does_not_take_the_view() {
    Body body;
    body.start(-140, {0, -140, 0}, 0);
    const Rotator before = body.follow({0, -140, 0}, turned(70), 0, false, kFrame);
    CHECK(same_angle(before.yaw, -100));
    body.rest();
    const Rotator control = body.follow({0, -140, 0}, turned(70), 0, false, kFrame);
    CHECK(same_angle(body.view_yaw(Play::free, -140), -140));
    CHECK(same_angle(control.yaw, -100));
}

void follows_the_cameras_of_a_dialogue() {
    Body body;
    body.start(0, {0, 0, 0}, 40);
    body.follow({0, 0, 0}, turned(40), 0, false, kFrame);
    body.view_yaw(Play::free, 0);
    body.rest();
    CHECK(same_angle(body.view_yaw(Play::other, 0), -40)); // the pause changes nothing
    CHECK(same_angle(body.view_yaw(Play::other, 120) + 40, 120)); // a shot
    // The scene goes on with the game holding the character, turned.
    CHECK(same_angle(body.view_yaw(Play::held, 90) + 40, 90));
    CHECK(same_angle(body.view_yaw(Play::held, 170) + 40, 90));
}

void recentring_turns_the_body_and_not_the_view() {
    Body body;
    body.start(10, {0, 10, 0}, 0);
    Rotator control = body.follow({0, 10, 0}, turned(25), 0, false, kFrame);
    body.view_yaw(Play::free, 10);
    body.recentre(Play::free, 25);
    CHECK(same_angle(body.view_yaw(Play::free, 10), 35));
    control = body.follow(control, turned(0), 0, false, kFrame);
    CHECK(same_angle(control.yaw, 35));

    // In a menu, what the game shows comes to the front.
    body.rest();
    body.view_yaw(Play::other, 90);
    body.recentre(Play::other, -50);
    CHECK(same_angle(body.view_yaw(Play::other, 90), 90));

    // Behind the panel of a menu the view stays, and the head turned by 50 faces
    // along the room: it adds nothing to the direction any more.
    Body paused;
    paused.start(10, {0, 10, 0}, 0);
    paused.view_yaw(Play::free, 10);
    const float before = paused.view_yaw(Play::other, 10) + 50;
    paused.recentre(Play::held, 50);
    CHECK(same_angle(paused.view_yaw(Play::other, 10), before));
}

// A conversation or a scene may turn the character to who speaks.
void a_conversation_does_not_turn_the_player() {
    Body body;
    body.start(0, {0, 0, 0}, 0);
    body.view_yaw(Play::free, 0);
    body.follow({0, 0, 0}, turned(0), 0, false, 0.01f);
    body.keep_view();
    body.rest();
    body.view_yaw(Play::other, 0);
    // The game turned the character around, and hands it back in some frames.
    CHECK(same_angle(body.view_yaw(Play::held, 160), 0));
    CHECK(same_angle(body.view_yaw(Play::free, 160), 0));
    const Rotator control = body.follow({0, 160, 0}, turned(0), 0, false, 0.01f);
    CHECK(same_angle(body.room_yaw(), 0));
    CHECK(std::fabs(shortest(control.yaw)) <= 30.1f);
}

// But one that takes the character somewhere else does.
void a_scene_that_moves_the_character_may_turn_it() {
    Body body;
    body.start(0, {0, 0, 0}, 0);
    body.view_yaw(Play::free, 0);
    body.follow({0, 0, 0}, turned(0), 0, false, 0.01f);
    body.keep_view();
    body.let_go();
    body.rest();
    body.follow({0, 160, 0}, turned(0), 0, false, 0.01f);
    CHECK(same_angle(body.room_yaw(), 160));
}

void stays_close_to_the_body() {
    CHECK(near(beyond_reach({9, -9, 60}), {}));
    CHECK(near(beyond_reach({30, 40, 60}), {21, 28, 0})); // 50 away, 35 too many

    // Along a wall, up a slope that can be walked, and not up a steep one.
    CHECK(near(slide({10, 5, 0}, {-1, 0, 0}), {0, 5, 0}));
    CHECK(slide({10, 0, 0}, {-0.5f, 0, 0.866f}).z > 1);
    CHECK(near(slide({10, 0, 0}, {-0.866f, 0, 0.5f}), {}));
    CHECK(near(slide({10, 0, 0}, {0, 0, -1}), {})); // a ceiling
}

} // namespace

// The game leans the camera out and leaves the character where it is.
void the_lean_of_the_game_does_not_move_the_body() {
    Lean lean;
    CHECK(near(lean.offset({6, 2, 70}, 0, false), {}));
    CHECK(near(lean.offset({6, -45, 50}, 0, true), {0, -47, 0}));
    // The character turned meanwhile, and its camera around it.
    CHECK(near(lean.offset(rotate(turned(90), {6, -45, 50}), 90, true), {47, 0, 0}));
    CHECK(near(lean.offset({5, 2, 70}, 0, false), {}));
}

// The character turns around inside, to look out. The player does it alone.
void a_hiding_place_does_not_turn_the_player() {
    Body body;
    body.start(-66, {0, -66, 0}, 0);
    body.view_yaw(Play::free, -66);
    body.follow({0, -66, 0}, turned(0), 0, false, kFrame);
    body.keep_view();
    body.rest();
    CHECK(same_angle(body.view_yaw(Play::held, 135), -66));
    const Rotator inside = body.follow({0, 135, 0}, turned(0), 0, false, kFrame);
    CHECK(same_angle(body.view_yaw(Play::free, inside.yaw), -66));
}

int main() {
    a_conversation_does_not_turn_the_player();
    a_scene_that_moves_the_character_may_turn_it();
    finds_the_head_in_the_room();
    recentres();
    knows_where_the_head_faces();
    only_turning_the_head_does_not_move_the_body();
    turns_the_body_after_the_dead_zone();
    walks_to_where_the_head_looks();
    only_the_stick_turns_the_world();
    turns_about_the_eyes();
    keeps_the_view_while_the_game_moves_the_character();
    a_scene_that_ends_does_not_take_the_view();
    follows_the_cameras_of_a_dialogue();
    recentring_turns_the_body_and_not_the_view();
    stays_close_to_the_body();
    the_lean_of_the_game_does_not_move_the_body();
    a_hiding_place_does_not_turn_the_player();
    return test_result();
}
