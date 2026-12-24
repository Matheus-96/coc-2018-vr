// Turns off the effects of the game that are bad for comfort in VR, each with
// its own setting, and corrects what the game draws in one eye only.
// See docs/perfil.md.
#pragma once

#include "config.hpp"

#include <uevr/API.hpp>

#include <optional>

namespace coc {

class Effects {
public:
    // On the game thread, once per frame.
    void tick(const Settings& settings);

private:
    struct Quality {
        const wchar_t* name; // of the variable of the engine. Zero is off
        bool Settings::*wanted; // null if it is always off
        uevr::API::IConsoleVariable* variable = nullptr;
        std::optional<int> original = std::nullopt; // while it is off
    };

    void set_quality(Quality& quality, bool on) const;
    void set_shakes(bool on);
    void hide_menu_fog();

    Quality qualities_[4] = {
        {L"r.MotionBlurQuality", &Settings::motion_blur},
        {L"r.DepthOfFieldQuality", &Settings::depth_of_field},
        {L"r.SceneColorFringeQuality", &Settings::chromatic_aberration},
        // Zero draws ambient occlusion with another shader, not without it. The
        // one the game uses darkens parts of the right eye.
        {L"r.AmbientOcclusion.Compute", nullptr},
    };
    int ticks_ = 0;
    bool shakes_off_ = false; // by us
    const void* controller_ = nullptr; // only to be compared
    int map_ = 0; // the name of its map
};

} // namespace coc
