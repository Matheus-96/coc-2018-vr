// The configuration file: "name = value" lines, with # or ; for comments.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace coc {

enum class Hand { left, right };
enum class Turn { smooth, snap };

inline constexpr wchar_t kSettingsFile[] = L"coc2018vr.ini"; // in the profile of UEVR

// What the mod uses. The initial values are the defaults for anything missing.
struct Settings {
    Hand main_hand = Hand::right;
    bool follow_head = true; // the character, see body.hpp
    float crouch_depth = 40; // centimetres the head goes down to crouch, see crouch.hpp. 0 is never
    // The hands of the character at the controllers, see hands.hpp.
    bool hands = true;
    float hand_size = 100; // percent
    bool arms = true; // from the shoulders to the hands, see arms.hpp
    float arm_size = 100; // percent
    float hand_forward = 0, hand_out = 0, hand_up = 0; // centimetres, out is away from the other hand
    float hand_pitch = 0, hand_yaw = 0, hand_roll = 0; // degrees, of the right one
    bool grip_uses = true; // what the hand is at, or points at, see reach.hpp
    // What the character has can be held, dropped and kept on the body, see belongings.hpp.
    bool physical_items = true;
    float holster_height = 0; // centimetres, of the places on the body
    // From the barrel to where a shot would hit, see aim.hpp.
    bool laser = true;
    float laser_opacity = 15; // percent
    bool inspect_by_hand = true; // what is inspected turns with the main hand, instead of the hand pointing
    // Around the player, instead of flat on the panel. See docs/painel.md.
    bool dialogue_3d = false;
    bool scene_3d = false; // those that take the camera
    // With the stick, see turning.hpp.
    Turn turn = Turn::smooth;
    float turn_speed = 150; // degrees per second, with the stick at its end
    float turn_angle = 45; // degrees, of a step
    // Dark edges while the player moves with the stick, see vignette.hpp.
    bool vignette = false;
    float vignette_angle = 60; // degrees that stay clear
    // The panel of the menus, see panel.hpp.
    float panel_distance = 2; // metres, from the eyes to its middle
    float panel_height = 1.5f; // metres. The width follows the image of the game
    float panel_curve = 60; // degrees of the circle that it covers. 0 is flat
    float panel_follow = 35; // degrees the head turns before it comes along. 0 is never
    float panel_background = 85; // how dark the world behind it is, in percent
    // The subtitle that the mod draws in the room, see overlay.hpp.
    bool subtitles = true; // off leaves the ones of the game
    float subtitle_distance = 1.2f; // metres
    float subtitle_angle = 20; // degrees below the horizon
    float subtitle_size = 100; // percent
    float subtitle_follow = 30; // degrees the head turns before it comes along. 0 is never
    // What the game writes during the action.
    bool crosshair = false;
    bool prompts = true; // at the object. Off leaves those of the game
    float hud_follow = 30; // as panel_follow, for the rest of the interface
    // What the game does to the image and is bad for comfort in VR.
    bool motion_blur = false;
    bool depth_of_field = false;
    bool chromatic_aberration = false;
    bool camera_shake = false; // shakes, and the sway of walking
    float sanity_effects = 50; // percent of the distortion of fear and lost sanity

    bool operator==(const Settings&) const = default;
};

struct LoadedSettings {
    Settings settings;
    std::vector<std::string> warnings; // for the log
};

// Never fails: a bad line keeps the default of that setting and adds a warning.
LoadedSettings parse_settings(std::string_view text);

class ConfigFile {
public:
    explicit ConfigFile(std::filesystem::path path) : path_(std::move(path)) {}

    // Returns settings on the first call and whenever the file has changed
    // since, including when it was created or deleted. Reads the disk.
    std::optional<LoadedSettings> poll();

    const std::filesystem::path& path() const { return path_; }

private:
    struct Stamp {
        std::filesystem::file_time_type modified;
        std::uintmax_t size;
        bool operator==(const Stamp&) const = default;
    };

    std::optional<Stamp> stamp() const;

    std::filesystem::path path_;
    bool loaded_ = false;
    std::optional<Stamp> seen_; // empty when the file was missing
};

} // namespace coc
