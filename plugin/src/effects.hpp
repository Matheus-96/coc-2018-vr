// Turns off the effects of the game that are bad for comfort in VR, each with
// its own setting, and corrects what the game draws in one eye only.
// See docs/perfil.md.
#pragma once

#include "config.hpp"
#include "share.hpp"

#include <uevr/API.hpp>

#include <array>
#include <map>
#include <optional>

namespace coc {

class Effects {
public:
    // On the game thread, once per frame.
    void tick(const Settings& settings);
    // Also there, but after the game wrote its effects and before it draws them.
    // Twice in a frame gives the same.
    void soften_sanity(const Settings& settings);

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
    struct Loss {
        uevr::API::UObject* object = nullptr;
        int index = 0;
    };
    void soften_fear(float part);
    void soften_sheet(uevr::API::UObject* sheet, float part);
    void soften_phobias(float part);
    void soften_loss(float part);
    Loss find_loss() const;

    Quality qualities_[4] = {
        {L"r.MotionBlurQuality", &Settings::motion_blur},
        {L"r.DepthOfFieldQuality", &Settings::depth_of_field},
        {L"r.SceneColorFringeQuality", &Settings::chromatic_aberration},
        // Zero draws ambient occlusion with another shader, not without it. The
        // one the game uses darkens parts of the right eye.
        {L"r.AmbientOcclusion.Compute", nullptr},
    };
    bool fear_ = false;
    std::map<const void*, std::array<Share, 2>> materials_; // of the sheet of fear
    uevr::API::UObject* phobia_values_ = nullptr;
    std::array<Share, 3> phobias_;
    float most_sanity_ = 0;
    Loss loss_;
    Share flash_, distortion_;
    int ticks_ = 0;
    bool shakes_off_ = false; // by us
    const void* controller_ = nullptr; // only to be compared
    int map_ = 0; // the name of its map
};

} // namespace coc
