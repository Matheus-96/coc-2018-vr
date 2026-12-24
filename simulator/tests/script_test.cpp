#include "script.hpp"

#include "../../plugin/tests/check.hpp"

#include <string>

using namespace coc;
using namespace coc::sim;

namespace {

Script parse(std::string_view text) {
    const ParsedScript parsed = parse_script(text);
    for (const auto& error : parsed.errors) std::printf("unexpected: %s\n", error.c_str());
    CHECK(parsed.errors.empty());
    return parsed.script;
}

// The one error the text has, or empty when there is none or more than one.
std::string error(std::string_view text) {
    const auto errors = parse_script(text).errors;
    return errors.size() == 1 ? errors[0] : std::string{};
}

bool near(Vec3 a, Vec3 b) { return length(a - b) < 1e-3f; }

void defaults() {
    const Script script = parse("# nothing\r\n\r\n   # indented\n");
    CHECK(script.eye_width == 2112 && script.eye_height == 2304 && script.refresh_rate == 72.0f);
    CHECK(near(script.head(0).position, {0, 1.6f, 0}));
    CHECK(near(script.hand(Hand::left, 5).position, {-0.2f, 1.2f, -0.35f}));
    CHECK(near(script.hand(Hand::right, 5).position, {0.2f, 1.2f, -0.35f}));
    CHECK(script.value(Hand::left, Control::active, 0)[0] == 1.0f);
    CHECK(script.value(Hand::left, Control::trigger, 0)[0] == 0.0f);
    CHECK(script.captures.empty());
}

void options() {
    const Script script = parse("size 640 480\nrate 90\n");
    CHECK(script.eye_width == 640 && script.eye_height == 480 && script.refresh_rate == 90.0f);
}

void steps() {
    const Script script = parse("1 right trigger 0.5\n"
                                "2 right a 1\n"
                                "2.5 right a 0\n"
                                "1 left stick -1 0.25\n"
                                "3 left active 0\n");
    CHECK(script.value(Hand::right, Control::trigger, 0.99)[0] == 0.0f);
    CHECK(script.value(Hand::right, Control::trigger, 1.0)[0] == 0.5f);
    CHECK(script.value(Hand::left, Control::trigger, 1.0)[0] == 0.0f);
    CHECK(script.value(Hand::right, Control::lower_button, 2.2)[0] == 1.0f);
    CHECK(script.value(Hand::right, Control::lower_button, 2.6)[0] == 0.0f);
    CHECK(script.value(Hand::left, Control::stick, 9)[0] == -1.0f);
    CHECK(script.value(Hand::left, Control::stick, 9)[1] == 0.25f);
    CHECK(script.value(Hand::left, Control::active, 9)[0] == 0.0f);
}

void moved_from_outside() {
    Script script = parse("1 left pos 1 1 1\n5 left pos 2 2 2\n");
    script.move_hand(Hand::left, {{}, {3, 3, 3}}, 2);
    CHECK(near(script.hand(Hand::left, 1.5).position, {1, 1, 1}));
    CHECK(near(script.hand(Hand::left, 4.9).position, {3, 3, 3}));
    CHECK(near(script.hand(Hand::left, 5).position, {2, 2, 2}));
    CHECK(near(script.hand(Hand::right, 3).position, {0.2f, 1.2f, -0.35f}));
}

void movement() {
    // Lines may come in any order.
    const Script script = parse("4..6 head pos 0 1 0\n"
                                "1..3 head pos 1 1.6 -2\n"
                                "0..2 right grip 1\n");
    CHECK(near(script.head(1).position, {0, 1.6f, 0}));
    CHECK(near(script.head(2).position, {0.5f, 1.6f, -1}));
    CHECK(near(script.head(3.5).position, {1, 1.6f, -2}));
    CHECK(near(script.head(5).position, {0.5f, 1.3f, -1}));
    CHECK(near(script.head(7).position, {0, 1, 0}));
    CHECK(close_to(script.value(Hand::right, Control::grip, 0.5)[0], 0.25f));
}

void rotation() {
    // Yaw to the right, pitch up, roll to the right, in degrees.
    const Script script = parse("1 head rot 90 0 0\n2 head rot 0 90 0\n3 head rot 0 0 90\n"
                                "0..4 left rot 360 0 0\n");
    const Vec3 forward{0, 0, -1};
    CHECK(near(rotate(script.head(1).orientation, forward), {1, 0, 0}));
    CHECK(near(rotate(script.head(2).orientation, forward), {0, 1, 0}));
    CHECK(near(rotate(script.head(3).orientation, forward), forward));
    CHECK(near(rotate(script.head(3).orientation, {0, 1, 0}), {1, 0, 0}));
    // A full turn goes all the way round.
    CHECK(near(rotate(script.hand(Hand::left, 2).orientation, forward), {0, 0, 1}));
}

void captures() {
    const Script script = parse("5 capture after\n1.5 capture before-1\n");
    CHECK(script.captures.size() == 2);
    CHECK(script.captures.size() == 2 && script.captures[0].name == "before-1" && script.captures[0].time == 1.5);
    CHECK(script.captures.size() == 2 && script.captures[1].name == "after");
}

void length_of_the_script() {
    CHECK(parse("size 640 480\n").end == 0.0);
    CHECK(parse("5 capture last\n2 right a 1\n").end == 5.0);
    CHECK(parse("1..7 head pos 0 1 0\n5 capture before\n").end == 7.0);
}

void mistakes() {
    CHECK(error("\n1 head pos 0 0\n") == "line 2: expected 3 numbers");
    CHECK(error("1 left stick 0 2") == "line 1: value out of range");
    CHECK(error("1 left trigger nan") == "line 1: expected 1 number");
    CHECK(error("1 left a 1") == "line 1: unknown control");
    CHECK(error("1 right menu 1") == "line 1: unknown control");
    CHECK(error("1 head trigger 1") == "line 1: unknown control");
    CHECK(error("1 nose pos 0 0 0") == "line 1: expected head, left, right or capture");
    CHECK(error("-1 left x 1") == "line 1: invalid time");
    CHECK(error("3..2 head pos 0 0 0") == "line 1: invalid time");
    CHECK(error("soon head pos 0 0 0") == "line 1: invalid time");
    CHECK(error("1..2 left x 1") == "line 1: a button changes at once, without a range of time");
    CHECK(error("1 left x 0.5") == "line 1: value out of range");
    CHECK(error("1..3 head pos 0 0 0\n2 head pos 1 1 1") == "line 2: overlaps line 1");
    CHECK(error("2 head pos 0 0 0\n2 head pos 1 1 1") == "line 2: overlaps line 1");
    CHECK(error("1 capture ../up") == "line 1: invalid or repeated capture name");
    CHECK(error("1 capture a\n2 capture a") == "line 2: invalid or repeated capture name");
    CHECK(error("size 0 480") == "line 1: invalid size");
    CHECK(error("rate 0") == "line 1: invalid rate");
    CHECK(parse_script("1 x\n2 y\n").errors.size() == 2);
    // Moving on from where another step ends is not an overlap.
    CHECK(parse_script("1..2 head pos 0 0 0\n2..3 head pos 1 1 1").errors.empty());
}

} // namespace

int main() {
    defaults();
    options();
    steps();
    moved_from_outside();
    movement();
    rotation();
    captures();
    length_of_the_script();
    mistakes();
    return test_result();
}
