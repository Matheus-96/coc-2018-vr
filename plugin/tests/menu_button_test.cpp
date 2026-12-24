#include "menu_button.hpp"

#include "check.hpp"

#include <initializer_list>

using namespace coc;

namespace {

struct Seen {
    int starts = 0, backs = 0, recentres = 0; // presses, not frames
    double recentred_at = 0;
};

// Holds the button for a while, at 72 readings per second. A Touch is followed
// by the Start that UEVR gives after a short press.
Seen press(double seconds, bool touch) {
    MenuButton button;
    Seen seen;
    bool start = false, back = false, was_down = false;
    for (int frame = 0; frame < 200; ++frame) {
        const double now = 100 + frame / 72.0;
        const bool down = frame > 0 && now - 100 <= seconds;
        const bool pulse = touch && was_down && !down && seconds < 0.5;
        const auto out = button.update(touch && down, touch ? pulse : down, now);
        seen.starts += out.start && !start;
        seen.backs += out.back && !back;
        seen.recentres += out.recentre;
        if (out.recentre) seen.recentred_at = now - 100;
        if (down) CHECK(!out.start && !out.back);
        start = out.start;
        back = out.back;
        was_down = down;
    }
    CHECK(!start && !back); // nothing stays pressed
    return seen;
}

} // namespace

int main() {
    for (const bool touch : {true, false}) {
        const Seen tap = press(0.15, touch);
        CHECK(tap.starts == 1 && tap.backs == 0 && tap.recentres == 0);
        const Seen hold = press(1.5, touch);
        CHECK(hold.starts == 0 && hold.backs == 0 && hold.recentres == 1);
        CHECK(close_to(static_cast<float>(hold.recentred_at), 1.0f, 0.03f));
    }
    // A gamepad has its own Back.
    CHECK(press(0.8, true).backs == 1 && press(0.8, true).starts == 0);
    CHECK(press(0.8, false).starts == 1 && press(0.8, false).backs == 0);
    return test_result();
}
