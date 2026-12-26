#include "config.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace coc {
namespace {

constexpr std::uintmax_t kMaxFileSize = 64 * 1024;
constexpr std::size_t kMaxWarnings = 8;

std::string_view trim(std::string_view text) {
    constexpr std::string_view blank = " \t\r";
    const auto first = text.find_first_not_of(blank);
    if (first == std::string_view::npos) return {};
    return text.substr(first, text.find_last_not_of(blank) - first + 1);
}

std::string lower(std::string_view text) {
    std::string result(text);
    std::ranges::transform(result, result.begin(),
                           [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
    return result;
}

// Settings that are only on or off.
constexpr std::pair<std::string_view, bool Settings::*> kSwitches[] = {
    {"follow_head", &Settings::follow_head},
    {"hands", &Settings::hands},
    {"arms", &Settings::arms},
    {"grip_uses", &Settings::grip_uses},
    {"physical_items", &Settings::physical_items},
    {"laser", &Settings::laser},
    {"inspect_by_hand", &Settings::inspect_by_hand},
    {"dialogue_3d", &Settings::dialogue_3d},
    {"scene_3d", &Settings::scene_3d},
    {"vignette", &Settings::vignette},
    {"subtitles", &Settings::subtitles},
    {"crosshair", &Settings::crosshair},
    {"prompts", &Settings::prompts},
    {"motion_blur", &Settings::motion_blur},
    {"depth_of_field", &Settings::depth_of_field},
    {"chromatic_aberration", &Settings::chromatic_aberration},
    {"camera_shake", &Settings::camera_shake},
};

struct Number {
    std::string_view name;
    float Settings::*member;
    float least, most;
    const char* problem;
};

constexpr Number kNumbers[] = {
    {"crouch_depth", &Settings::crouch_depth, 0, 100, "crouch_depth must be a number from 0 to 100"},
    {"turn_speed", &Settings::turn_speed, 30, 360, "turn_speed must be a number from 30 to 360"},
    {"turn_angle", &Settings::turn_angle, 10, 90, "turn_angle must be a number from 10 to 90"},
    {"vignette_angle", &Settings::vignette_angle, 30, 100, "vignette_angle must be a number from 30 to 100"},
    {"hand_size", &Settings::hand_size, 50, 150, "hand_size must be a number from 50 to 150"},
    {"arm_size", &Settings::arm_size, 50, 150, "arm_size must be a number from 50 to 150"},
    {"hand_forward", &Settings::hand_forward, -20, 20, "hand_forward must be a number from -20 to 20"},
    {"hand_out", &Settings::hand_out, -20, 20, "hand_out must be a number from -20 to 20"},
    {"hand_up", &Settings::hand_up, -20, 20, "hand_up must be a number from -20 to 20"},
    {"hand_pitch", &Settings::hand_pitch, -180, 180, "hand_pitch must be a number from -180 to 180"},
    {"hand_yaw", &Settings::hand_yaw, -180, 180, "hand_yaw must be a number from -180 to 180"},
    {"hand_roll", &Settings::hand_roll, -180, 180, "hand_roll must be a number from -180 to 180"},
    {"holster_height", &Settings::holster_height, -40, 40, "holster_height must be a number from -40 to 40"},
    {"laser_opacity", &Settings::laser_opacity, 1, 100, "laser_opacity must be a number from 1 to 100"},
    {"panel_distance", &Settings::panel_distance, 0.5f, 10, "panel_distance must be a number from 0.5 to 10"},
    {"panel_height", &Settings::panel_height, 0.5f, 10, "panel_height must be a number from 0.5 to 10"},
    {"panel_curve", &Settings::panel_curve, 0, 180, "panel_curve must be a number from 0 to 180"},
    {"panel_follow", &Settings::panel_follow, 0, 90, "panel_follow must be a number from 0 to 90"},
    {"panel_background", &Settings::panel_background, 0, 100, "panel_background must be a number from 0 to 100"},
    {"subtitle_distance", &Settings::subtitle_distance, 0.5f, 5, "subtitle_distance must be a number from 0.5 to 5"},
    {"subtitle_angle", &Settings::subtitle_angle, 0, 45, "subtitle_angle must be a number from 0 to 45"},
    {"subtitle_size", &Settings::subtitle_size, 50, 200, "subtitle_size must be a number from 50 to 200"},
    {"subtitle_follow", &Settings::subtitle_follow, 0, 90, "subtitle_follow must be a number from 0 to 90"},
    {"hud_follow", &Settings::hud_follow, 0, 90, "hud_follow must be a number from 0 to 90"},
    {"sanity_effects", &Settings::sanity_effects, 0, 100, "sanity_effects must be a number from 0 to 100"},
};

// Returns what is wrong with the line, or null. The text of the line stays out
// of the message because the file may hold anything.
const char* apply(std::string_view line, Settings& settings) {
    const auto equals = line.find('=');
    if (equals == std::string_view::npos) return "expected \"name = value\"";
    const std::string name = lower(trim(line.substr(0, equals)));
    const std::string value = lower(trim(line.substr(equals + 1)));

    if (name == "main_hand") {
        if (value == "left") settings.main_hand = Hand::left;
        else if (value == "right") settings.main_hand = Hand::right;
        else return "main_hand must be left or right";
        return nullptr;
    }
    if (name == "turn") {
        if (value == "smooth") settings.turn = Turn::smooth;
        else if (value == "snap") settings.turn = Turn::snap;
        else return "turn must be smooth or snap";
        return nullptr;
    }
    for (const Number& known : kNumbers) {
        if (name != known.name) continue;
        float number{};
        const char* const end = value.data() + value.size();
        const auto [stop, error] = std::from_chars(value.data(), end, number);
        if (error != std::errc{} || stop != end || !(number >= known.least && number <= known.most)) return known.problem;
        settings.*known.member = number;
        return nullptr;
    }
    for (const auto& [known, member] : kSwitches) {
        if (name != known) continue;
        if (value != "on" && value != "off") return "expected on or off";
        settings.*member = value == "on";
        return nullptr;
    }
    return "unknown setting";
}

std::optional<std::string> read(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) return std::nullopt;
    std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    if (stream.bad()) return std::nullopt;
    return text;
}

} // namespace

LoadedSettings parse_settings(std::string_view text) {
    if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);

    LoadedSettings result;
    std::size_t ignored = 0;
    for (int number = 1; !text.empty(); ++number) {
        const auto end = text.find('\n');
        const std::string_view whole = text.substr(0, end);
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);

        const std::string_view line = trim(whole.substr(0, whole.find_first_of("#;")));
        if (line.empty()) continue;
        const char* problem = apply(line, result.settings);
        if (!problem) continue;
        if (result.warnings.size() < kMaxWarnings) {
            result.warnings.push_back("line " + std::to_string(number) + " ignored: " + problem);
        } else {
            ++ignored;
        }
    }
    if (ignored > 0) result.warnings.push_back(std::to_string(ignored) + " more lines ignored");
    return result;
}

std::optional<ConfigFile::Stamp> ConfigFile::stamp() const {
    std::error_code error;
    if (!std::filesystem::is_regular_file(path_, error)) return std::nullopt;
    const auto modified = std::filesystem::last_write_time(path_, error);
    if (error) return std::nullopt;
    const auto size = std::filesystem::file_size(path_, error);
    if (error) return std::nullopt;
    return Stamp{modified, size};
}

std::optional<LoadedSettings> ConfigFile::poll() {
    // Taken before reading: a change made in between is seen by the next poll.
    const auto current = stamp();
    if (loaded_ && current == seen_) return std::nullopt;

    if (!current || current->size > kMaxFileSize) {
        loaded_ = true;
        seen_ = current;
        return LoadedSettings{{}, {current ? "file too big, using the defaults" : "file not found, using the defaults"}};
    }

    const auto text = read(path_);
    if (!text) {
        // Probably open in an editor. seen_ is left alone, so the next poll tries again.
        if (loaded_) return std::nullopt;
        loaded_ = true;
        return LoadedSettings{{}, {"file could not be read yet, using the defaults"}};
    }

    loaded_ = true;
    seen_ = current;
    return parse_settings(*text);
}

} // namespace coc
