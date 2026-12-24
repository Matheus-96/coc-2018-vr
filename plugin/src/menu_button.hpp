// The menu button does three things: a tap is Start and a longer press Back, as
// in UEVR, and holding it for a second recentres.
#pragma once

namespace coc {

class MenuButton {
public:
    struct Output {
        bool start = false, back = false; // what the game has to see
        bool recentre = false; // once per press
    };

    // Once per reading of the gamepad. The time is in seconds. UEVR gives a
    // short Start when the button of the Touch is released, which is taken as
    // part of the press.
    Output update(bool touch, bool start, double now);

private:
    bool held_ = false, touch_ = false, recentred_ = false;
    double since_ = 0;
    double start_until_ = 0, back_until_ = 0;
};

} // namespace coc
