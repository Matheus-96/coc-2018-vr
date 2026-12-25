#include "crouch.hpp"

#include "check.hpp"

using namespace coc;

namespace {

constexpr float kFrame = 1.0f / 72, kUp = 162, kDown = 68, kDepth = 0.4f;

// The game and the player together: the camera goes down as in the game.
struct Scene {
    Crouch crouch;
    bool asked = false, crouched = false;
    float camera = kUp, ceiling = Crouch::kNoCeiling;
    float head = 0; // metres
    bool pressed = false;
    float biggest_step = 0;

    float eyes() const { return camera + head * 100 + crouch.lift({camera, head * 100}); }

    void run(float seconds) {
        for (float t = 0; t < seconds; t += kFrame) {
            const float before = eyes();
            if (pressed) asked = !asked;
            asked = crouch.update(-head, kDepth, asked, pressed);
            pressed = false;
            crouched = asked || (crouched && ceiling < 176);
            const float goal = crouched ? kDown : kUp;
            camera += std::fmin(std::fmax(goal - camera, -3.0f), 3.0f);
            crouch.tick(crouched, camera, ceiling, 100, kFrame);
            biggest_step = std::fmax(biggest_step, std::fabs(eyes() - before));
        }
    }
    void press() { pressed = true; }
    void head_to(float height, float seconds = 0.5f) {
        const float from = head;
        for (float t = kFrame; t < seconds; t += kFrame) {
            head = from + (height - from) * t / seconds;
            run(kFrame / 2);
        }
        head = height;
        run(1.5f);
    }
};

void the_body_crouches_the_character() {
    Scene scene;
    scene.run(1);
    scene.head_to(-0.35f);
    CHECK(!scene.crouched);
    scene.head_to(-0.45f);
    CHECK(scene.crouched && scene.crouch.low() && !scene.crouch.latched());
    CHECK(close_to(scene.eyes(), kUp - 45, 0.01f)); // and not another 94 below
    scene.head_to(-0.35f); // not every small movement changes it
    CHECK(scene.crouched);
    scene.head_to(-0.25f);
    CHECK(!scene.crouched);
    CHECK(close_to(scene.eyes(), kUp - 25, 0.01f));
    CHECK(scene.biggest_step < 3); // the view went with the head all the time
}

void can_be_turned_off() {
    Crouch crouch;
    crouch.start(false);
    CHECK(!crouch.update(1.2f, 0, false, false));
}

void the_button_crouches_the_character() {
    Scene scene;
    scene.run(1);
    scene.press();
    scene.run(1.5f);
    CHECK(scene.crouched && scene.crouch.latched() && close_to(scene.eyes(), kDown, 0.01f));
    scene.head = -0.1f; // the head is free there
    CHECK(close_to(scene.eyes(), kDown - 10, 0.01f));
    scene.head = 0.05f;
    CHECK(close_to(scene.eyes(), kDown + 5, 0.01f));
    scene.head = 0;
    scene.press();
    scene.run(2);
    CHECK(!scene.crouched && close_to(scene.eyes(), kUp, 0.01f));
}

void the_body_goes_down_after_the_button() {
    Scene scene;
    scene.run(1);
    scene.press();
    scene.run(1.5f);
    scene.head_to(-0.6f);
    CHECK(close_to(scene.eyes(), kDown - 15, 0.01f)); // never the sum, at 8
    scene.head_to(-1.2f);
    CHECK(close_to(scene.eyes(), kUp - 120, 0.01f)); // as low as the player is
    scene.head_to(0);
    CHECK(scene.crouched && close_to(scene.eyes(), kDown, 0.01f)); // the button still holds it
    scene.press();
    scene.run(2);
    CHECK(!scene.crouched);
}

void the_button_while_the_body_is_down() {
    Scene scene;
    scene.run(1);
    scene.head_to(-0.6f);
    scene.press(); // the game would stand up
    scene.run(1);
    CHECK(scene.crouched && scene.crouch.latched());
    scene.head_to(0);
    CHECK(scene.crouched); // so the player can rest the knees
    scene.head_to(-0.6f);
    scene.press();
    scene.run(1);
    CHECK(scene.crouched && !scene.crouch.latched());
    scene.head_to(0);
    CHECK(!scene.crouched && close_to(scene.eyes(), kUp, 0.01f));
    CHECK(scene.biggest_step < 8); // changing from one to the other is not a jump
}

// Running, for one, may stand the character up without the button.
void the_game_does_not_latch() {
    Scene scene;
    scene.run(1);
    scene.head_to(-0.6f);
    scene.asked = false;
    scene.run(1);
    CHECK(scene.crouched && !scene.crouch.latched());
    scene.head_to(0);
    CHECK(!scene.crouched);
}

void waits_for_room_to_stand() {
    Scene scene;
    scene.run(1);
    scene.head_to(-0.8f);
    scene.ceiling = 100;
    scene.run(1);
    CHECK(close_to(scene.eyes(), 82, 0.01f));
    scene.head_to(0);
    CHECK(!scene.asked && scene.crouched);
    CHECK(close_to(scene.eyes(), 88, 0.01f)); // below the table, and not in it
    CHECK(scene.biggest_step < 5);
    scene.ceiling = Crouch::kNoCeiling;
    scene.run(3);
    CHECK(!scene.crouched && close_to(scene.eyes(), kUp, 0.01f));
    CHECK(scene.biggest_step < 5);
}

// Hiding places and animations put the camera where they want.
void leaves_the_camera_of_the_game_alone_when_up() {
    Scene scene;
    scene.run(1);
    scene.camera = 120;
    CHECK(scene.crouch.lift({120, -30}) == 0);
    scene.crouch.tick(false, 40, Crouch::kNoCeiling, 100, kFrame);
    CHECK(scene.crouch.lift({40, 0}) == 0);
}

void a_character_may_appear_crouched() {
    Crouch crouch;
    crouch.start(true);
    CHECK(crouch.update(0, kDepth, true, false));
    crouch.tick(true, kDown, Crouch::kNoCeiling, 100, kFrame);
    CHECK(close_to(crouch.lift({kDown, 0}), 0));
}

} // namespace

int main() {
    the_body_crouches_the_character();
    can_be_turned_off();
    the_button_crouches_the_character();
    the_body_goes_down_after_the_button();
    the_button_while_the_body_is_down();
    the_game_does_not_latch();
    waits_for_room_to_stand();
    leaves_the_camera_of_the_game_alone_when_up();
    a_character_may_appear_crouched();
    return test_result();
}
