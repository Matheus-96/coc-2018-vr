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

// What the mod uses. The initial values are the defaults for anything missing.
struct Settings {
    Hand main_hand = Hand::right;
    bool follow_head = true; // the character, see body.hpp
    // What the game does to the image and is bad for comfort in VR.
    bool motion_blur = false;
    bool depth_of_field = false;
    bool chromatic_aberration = false;
    bool camera_shake = false; // shakes, and the sway of walking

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
