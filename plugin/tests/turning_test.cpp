#include "turning.hpp"

#include "check.hpp"

using namespace coc;

namespace {

constexpr float kFrame = 1.0f / 72;

float turn_for(Turning& turning, float stick, float seconds, const Settings& settings) {
    float total = 0;
    for (int i = 0; i < static_cast<int>(seconds / kFrame + 0.5f); ++i) total += turning.update(stick, settings, kFrame);
    return total;
}

void turns_smoothly_at_the_chosen_speed() {
    Turning turning;
    Settings settings;
    settings.turn_speed = 90;
    CHECK(close_to(turn_for(turning, 1, 1, settings), 90, 0.1f));
    CHECK(close_to(turn_for(turning, -1, 0.5f, settings), -45, 0.1f));
    settings.turn_speed = 200;
    CHECK(close_to(turn_for(turning, 1, 1, settings), 200, 0.1f));

    // Slower with less stick, and nothing with the drift of a gamepad.
    const float half = turn_for(turning, 0.6f, 1, settings);
    CHECK(half > 60 && half < 140);
    CHECK(turn_for(turning, 0.2f, 1, settings) == 0);
    // A frame that takes long, as after a load, does not throw the view around.
    CHECK(turning.update(1, settings, 5) <= 20);
}

void turns_in_steps() {
    Turning turning;
    Settings settings;
    settings.turn = Turn::snap;
    CHECK(settings.turn_angle == 45);
    CHECK(turn_for(turning, 0, 0.1f, settings) == 0);
    CHECK(turning.update(1, settings, kFrame) == 45);
    CHECK(turn_for(turning, 1, 2, settings) == 0); // once per push
    CHECK(turn_for(turning, 0.5f, 0.1f, settings) == 0); // not back in the centre
    CHECK(turn_for(turning, 1, 0.1f, settings) == 0);
    CHECK(turn_for(turning, 0, 0.1f, settings) == 0);
    settings.turn_angle = 30;
    CHECK(turn_for(turning, -1, 1, settings) == -30);
    // From one side to the other the stick passes the centre within a frame.
    CHECK(turning.update(1, settings, kFrame) == 30);
}

// The stick was held for something else, as in a menu.
void waits_for_the_stick_after_a_menu() {
    Turning turning;
    Settings settings;
    settings.turn = Turn::snap;
    turning.wait();
    CHECK(turn_for(turning, 1, 1, settings) == 0);
    turn_for(turning, 0, 0.1f, settings);
    CHECK(turn_for(turning, 1, 1, settings) == 45);
}

} // namespace

int main() {
    turns_smoothly_at_the_chosen_speed();
    turns_in_steps();
    waits_for_the_stick_after_a_menu();
    return test_result();
}
