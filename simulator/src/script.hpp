// The script that drives the simulated headset. See docs/headset-simulado.md.
#pragma once

#include "config.hpp"
#include "math.hpp"

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace coc::sim {

// Axes of OpenXR, in metres from the floor under the starting point.
struct Pose {
    Quat orientation;
    Vec3 position;
};

// What a hand has. The lower button is X or A, the upper one Y or B, and the
// menu button of the right hand is the system one.
enum class Control {
    position, rotation, active,
    trigger, grip, stick, stick_click, lower_button, upper_button, menu,
    trigger_touch, stick_touch, lower_touch, upper_touch, thumbrest_touch,
    count,
};

using Value = std::array<float, 3>;

struct Capture {
    double time{};
    std::string name;
};

class Script {
public:
    Script();

    Pose head(double time) const;
    Pose hand(Hand hand, double time) const;
    Value value(Hand hand, Control control, double time) const;
    // Until the script moves it again. For who knows where things are in the game.
    void move_hand(Hand hand, const Pose& pose, double time) { moved_[static_cast<std::size_t>(hand)] = {pose, time}; }

    int eye_width = 2112;
    int eye_height = 2304;
    float refresh_rate = 72.0f;
    bool has_size{}, has_rate{}; // said by the script, not the ones above
    std::vector<Capture> captures; // in order of time
    double end{};                  // when the last instruction is over

private:
    friend struct Parser;

    struct Step {
        double start{}, end{};
        Value target{};
        int line{};
    };
    struct Track {
        Value initial{};
        std::vector<Step> steps; // in order of time, without overlaps
        Value at(double time) const;
    };

    struct Moved {
        Pose pose;
        double time = -1; // negative if it was not
    };
    std::array<Moved, 2> moved_;

    static std::size_t index(Hand hand, Control control);

    // Head position, head rotation, then every control of each hand.
    std::array<Track, 2 + 2 * static_cast<std::size_t>(Control::count)> tracks_;
};

struct ParsedScript {
    Script script;
    std::vector<std::string> errors; // "line N: what is wrong"
};

ParsedScript parse_script(std::string_view text);

} // namespace coc::sim
