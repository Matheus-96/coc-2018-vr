#include "config.hpp"

#include "check.hpp"

#include <windows.h>

#include <chrono>
#include <fstream>

using namespace coc;
namespace fs = std::filesystem;

namespace {

void write(const fs::path& path, std::string_view text) {
    std::ofstream(path, std::ios::binary | std::ios::trunc) << text;
}

void parsing() {
    const auto hand = [](std::string_view text) { return parse_settings(text).settings.main_hand; };
    const auto warnings = [](std::string_view text) { return parse_settings(text).warnings.size(); };

    CHECK(parse_settings("").settings == Settings{});
    CHECK(warnings("") == 0);
    CHECK(Settings{}.main_hand == Hand::right);

    CHECK(hand("main_hand = left") == Hand::left);
    CHECK(hand("# comment\r\n; another\r\n\r\n  MAIN_HAND=Left  \r\n") == Hand::left);
    CHECK(warnings("# comment\r\n; another\r\n\r\n  MAIN_HAND=Left  \r\n") == 0);
    CHECK(hand("main_hand = left # the user is left-handed") == Hand::left);
    // Notepad may add a byte order mark.
    CHECK(hand("\xEF\xBB\xBFmain_hand = left") == Hand::left);
    CHECK(hand("main_hand = left\nmain_hand = right") == Hand::right);

    // Off unless asked for, each on its own.
    CHECK(!Settings{}.motion_blur && !Settings{}.depth_of_field && !Settings{}.chromatic_aberration && !Settings{}.camera_shake);
    CHECK((parse_settings("motion_blur = on").settings == Settings{.motion_blur = true}));
    CHECK((parse_settings("depth_of_field = ON").settings == Settings{.depth_of_field = true}));
    CHECK((parse_settings("chromatic_aberration = on").settings == Settings{.chromatic_aberration = true}));
    CHECK((parse_settings("camera_shake = on").settings == Settings{.camera_shake = true}));
    CHECK(parse_settings("camera_shake = on\ncamera_shake = off").settings == Settings{});
    // Reduced unless asked for, and never more than the game does.
    CHECK(Settings{}.sanity_effects == 50);
    CHECK((parse_settings("sanity_effects = 0").settings == Settings{.sanity_effects = 0}));
    CHECK((parse_settings("sanity_effects = 100").settings == Settings{.sanity_effects = 100}));
    for (const char* bad : {"sanity_effects = 101", "sanity_effects = -1", "sanity_effects = off"}) {
        CHECK(parse_settings(bad).settings == Settings{} && warnings(bad) == 1);
    }
    // The subtitle of the mod, in the room, and what the game writes during the action.
    CHECK(Settings{}.subtitles && Settings{}.subtitle_distance == 1.2f && Settings{}.subtitle_angle == 20 && Settings{}.subtitle_size == 100 && Settings{}.subtitle_follow == 30);
    CHECK(!Settings{}.crosshair && Settings{}.prompts && Settings{}.hud_follow == 30);
    CHECK((parse_settings("subtitles = off\ncrosshair = on\nprompts = off").settings == Settings{.subtitles = false, .crosshair = true, .prompts = false}));
    CHECK((parse_settings("subtitle_distance = 2\nsubtitle_angle = 0\nsubtitle_size = 150\nsubtitle_follow = 0\nhud_follow = 45").settings ==
           Settings{.subtitle_distance = 2, .subtitle_angle = 0, .subtitle_size = 150, .subtitle_follow = 0, .hud_follow = 45}));
    for (const char* bad : {"subtitle_distance = 0", "subtitle_angle = 60", "subtitle_size = 10", "subtitle_follow = 200", "hud_follow = -1"}) {
        CHECK(parse_settings(bad).settings == Settings{} && warnings(bad) == 1);
    }
    CHECK(Settings{}.follow_head && !parse_settings("follow_head = off").settings.follow_head);
    CHECK((parse_settings("vignette = on").settings == Settings{.vignette = true}));

    CHECK(Settings{}.turn == Turn::smooth && Settings{}.turn_angle == 45 && !Settings{}.vignette);
    CHECK((parse_settings("turn = Snap\nturn_angle = 30\nturn_speed = 97.5\nvignette_angle=70").settings == Settings{.turn = Turn::snap, .turn_speed = 97.5f, .turn_angle = 30, .vignette_angle = 70}));
    CHECK(warnings("turn = snap\nturn_angle = 30\nturn_speed = 97.5\nvignette_angle=70") == 0);
    for (const char* bad : {"turn = fast", "turn_speed = 0", "turn_speed = 9999", "turn_speed = nan", "turn_speed = 90 degrees", "turn_speed =", "turn_angle = -45", "turn_angle = 180", "vignette_angle = 5"}) {
        CHECK(parse_settings(bad).settings == Settings{} && warnings(bad) == 1);
    }
    CHECK((parse_settings("panel_distance = 1.5\npanel_height = 1\npanel_curve = 0\npanel_background = 100").settings == Settings{.panel_distance = 1.5f, .panel_height = 1, .panel_curve = 0, .panel_background = 100}));
    for (const char* bad : {"panel_distance = 0", "panel_height = 20", "panel_curve = 270", "panel_background = -1"}) {
        CHECK(parse_settings(bad).settings == Settings{} && warnings(bad) == 1);
    }
    CHECK(Settings{}.crouch_depth == 40 && parse_settings("crouch_depth = 0").settings.crouch_depth == 0);
    CHECK(parse_settings("crouch_depth = 101").warnings.size() == 1);
    CHECK(Settings{}.hands && Settings{}.grip_uses && Settings{}.inspect_by_hand);
    CHECK((parse_settings("inspect_by_hand = off").settings == Settings{.inspect_by_hand = false}));
    CHECK((parse_settings("hands = off\ngrip_uses = off\nhand_size = 110\nhand_out = -2.5\nhand_pitch = -30").settings == Settings{.hands = false, .hand_size = 110, .hand_out = -2.5f, .hand_pitch = -30, .grip_uses = false}));
    for (const char* bad : {"hand_size = 10", "hand_up = 21", "hand_roll = 200", "hands = left"}) {
        CHECK(parse_settings(bad).settings == Settings{} && warnings(bad) == 1);
    }
    CHECK((Settings{}.arms && parse_settings("arms = off\narm_size = 90").settings == Settings{.arms = false, .arm_size = 90}));
    CHECK((Settings{}.physical_items && parse_settings("physical_items = off\nholster_height = -12").settings == Settings{.physical_items = false, .holster_height = -12}));
    CHECK((Settings{}.laser && parse_settings("laser = off\nlaser_opacity = 30").settings == Settings{.laser = false, .laser_opacity = 30}));
    CHECK(parse_settings("laser_opacity = 0").settings == Settings{} && warnings("laser_opacity = 0") == 1);
    CHECK(parse_settings("holster_height = 41").settings == Settings{} && warnings("holster_height = 41") == 1);
    CHECK(parse_settings("arm_size = 40").settings == Settings{} && warnings("arm_size = 40") == 1);
    CHECK(warnings("motion_blur = off") == 0);
    CHECK(warnings("motion_blur = maybe") == 1);

    // Invalid content keeps the defaults, says so and does not stop the rest.
    CHECK(hand("main_hand = both") == Hand::right);
    CHECK(warnings("main_hand = both") == 1);
    CHECK(hand("main_hand =") == Hand::right);
    CHECK(warnings("main_hand =") == 1);
    CHECK(warnings("unknown = 1") == 1);
    CHECK(hand("nonsense\nmain_hand = left") == Hand::left);
    CHECK(warnings("nonsense\nmain_hand = left") == 1);

    // A file that is not text must not flood the log.
    std::string binary;
    for (int i = 0; i < 20000; ++i) binary += static_cast<char>(i * 7);
    CHECK(parse_settings(binary).settings == Settings{});
    CHECK(warnings(binary) > 0 && warnings(binary) <= 10);
}

void following() {
    CHECK(parse_settings("panel_follow = 0").settings.panel_follow == 0);
    CHECK(parse_settings("panel_follow = 91").warnings.size() == 1);
}

void views() {
    const LoadedSettings loaded = parse_settings("dialogue_3d = on\nscene_3d = on\n");
    CHECK(loaded.warnings.empty() && loaded.settings.dialogue_3d && loaded.settings.scene_3d);
    CHECK(!Settings{}.dialogue_3d && !Settings{}.scene_3d);
}

void file(const fs::path& directory) {
    const fs::path path = directory / L"configuração.ini";
    ConfigFile config(path);

    auto loaded = config.poll();
    CHECK(loaded && loaded->settings == Settings{} && loaded->warnings.size() == 1);
    CHECK(!config.poll());

    write(path, "main_hand = left");
    loaded = config.poll();
    CHECK(loaded && loaded->settings.main_hand == Hand::left && loaded->warnings.empty());
    CHECK(!config.poll());

    // Same size, so only the date tells that it changed.
    write(path, "main_hand = LEFT");
    fs::last_write_time(path, fs::last_write_time(path) + std::chrono::seconds(1));
    CHECK(config.poll());

    // While an editor holds the file, the current settings stay in use.
    write(path, "main_hand = right");
    const HANDLE locked = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(locked != INVALID_HANDLE_VALUE);
    CHECK(!config.poll());
    ConfigFile opened_while_locked(path);
    loaded = opened_while_locked.poll();
    CHECK(loaded && loaded->settings == Settings{} && loaded->warnings.size() == 1);
    CHECK(!opened_while_locked.poll());
    CloseHandle(locked);
    loaded = config.poll();
    CHECK(loaded && loaded->settings.main_hand == Hand::right);
    CHECK(opened_while_locked.poll());

    write(path, "main_hand = left");
    CHECK(config.poll());
    fs::remove(path);
    loaded = config.poll();
    CHECK(loaded && loaded->settings == Settings{});
    CHECK(!config.poll());

    // Far bigger than any real configuration: not read at all.
    write(path, "main_hand = left\n" + std::string(2'000'000, '#'));
    loaded = config.poll();
    CHECK(loaded && loaded->settings == Settings{} && loaded->warnings.size() == 1);

    ConfigFile folder(directory);
    loaded = folder.poll();
    CHECK(loaded && loaded->settings == Settings{});
}

} // namespace

int main() {
    const fs::path directory = fs::temp_directory_path() / ("coc2018vr-config-" + std::to_string(GetCurrentProcessId()));
    fs::create_directories(directory);
    parsing();
    views();
    following();
    file(directory);
    fs::remove_all(directory);
    return test_result();
}
