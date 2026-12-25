// Loads the DLL the way UEVR does and checks what it writes to the log.
// Usage: plugin_test <dll> <expected version> [explore]
// The last word turns on the exploration tool, which is off for players.
#include "check.hpp"

#include <uevr/API.h>
#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::string g_log;
fs::path g_directory;
UEVR_Engine_TickCb g_tick = nullptr;

void log(const char* format, ...) {
    char line[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    g_log += line;
    g_log += '\n';
}

unsigned int persistent_dir(wchar_t* buffer, unsigned int size) {
    const std::wstring path = g_directory.wstring();
    if (buffer && size > path.size()) wcscpy_s(buffer, size, path.c_str());
    return static_cast<unsigned int>(path.size());
}

// Every registration the header makes, ignored except for the engine tick.
template <typename Callback> bool ignore(Callback) { return true; }

bool keep_tick(UEVR_Engine_TickCb callback) {
    g_tick = callback;
    return true;
}

// The allocator of the game.
int g_malloc = 0;
void* g_block[2]{};

std::vector<std::wstring> g_commands; // given to the console of the game
int g_motion_blur = 4, g_occlusion = 3; // the variables of this console

void run_command(const wchar_t* command) {
    g_commands.push_back(command);
    if (g_commands.back().starts_with(L"r.MotionBlurQuality ")) g_motion_blur = std::stoi(g_commands.back().substr(20));
    if (g_commands.back() == L"r.AmbientOcclusion.Compute 0") g_occlusion = 0;
}

std::map<std::string, std::string> g_options; // of UEVR

bool logged(const std::string& text) { return g_log.find(text) != std::string::npos; }

} // namespace

int main(int argc, char** argv) {
    if (argc != 3 && argc != 4) return 2;
    const bool explore = argc == 4;
    g_directory = fs::temp_directory_path() / ("coc2018vr-plugin-" + std::to_string(GetCurrentProcessId()));
    fs::create_directories(g_directory);
    if (explore) {
        std::ofstream(g_directory / "requests.txt") << "0 run first command\n0 config turn = snap\n9999 run too late\n";
        SetEnvironmentVariableW(L"COC2018VR_EXPLORE", (g_directory / "requests.txt").c_str());
    }
    SetEnvironmentVariableW(L"COC2018VR_EXPLORE_OUT", g_directory.c_str());

    const HMODULE dll = LoadLibraryA(argv[1]);
    CHECK(dll != nullptr);
    if (!dll) return test_result();
    const auto required = reinterpret_cast<UEVR_PluginRequiredVersionFn>(GetProcAddress(dll, "uevr_plugin_required_version"));
    const auto initialize = reinterpret_cast<UEVR_PluginInitializeFn>(GetProcAddress(dll, "uevr_plugin_initialize"));
    CHECK(required && initialize);
    if (!required || !initialize) return test_result();

    UEVR_PluginVersion version{};
    required(&version);
    CHECK(version.major == UEVR_PLUGIN_VERSION_MAJOR && version.minor == UEVR_PLUGIN_VERSION_MINOR);

    UEVR_PluginFunctions functions{};
    functions.log_error = functions.log_warn = functions.log_info = log;
    functions.get_persistent_dir = persistent_dir;
    UEVR_PluginCallbacks callbacks{ignore, ignore, ignore, ignore, ignore, ignore, ignore};
    UEVR_SDKCallbacks sdk_callbacks{keep_tick, ignore, ignore, ignore, ignore, ignore, ignore, ignore, ignore};
    UEVR_SDKData sdk{};
    sdk.callbacks = &sdk_callbacks;
    UEVR_PluginInitializeParam param{};
    param.version = &version;
    param.functions = &functions;
    param.callbacks = &callbacks;
    param.sdk = &sdk;
    UEVR_VRData vr{};
    vr.set_mod_value = [](const char* key, const char* value) { g_options[key] = value; };
    // The controllers, which nobody holds.
    vr.get_action_handle = [](const char*) -> UEVR_ActionHandle { return nullptr; };
    vr.get_left_joystick_source = vr.get_right_joystick_source = []() -> UEVR_InputSourceHandle { return nullptr; };
    vr.is_action_active = [](UEVR_ActionHandle, UEVR_InputSourceHandle) { return false; };
    param.vr = &vr;
    UEVR_FMallocFunctions malloc_functions{};
    malloc_functions.get = [] { return reinterpret_cast<UEVR_FMallocHandle>(&g_malloc); };
    malloc_functions.malloc = [](UEVR_FMallocHandle, unsigned int size, unsigned int) -> void* { return size <= sizeof(g_block) ? g_block : nullptr; };
    sdk.malloc = &malloc_functions;
    UEVR_SDKFunctions sdk_functions{};
    sdk_functions.execute_command = run_command;
    sdk_functions.get_player_controller = [](int) -> UEVR_UObjectHandle { return nullptr; };
    sdk_functions.get_uengine = []() -> UEVR_UEngineHandle { return nullptr; };
    sdk_functions.get_local_pawn = [](int) -> UEVR_UObjectHandle { return nullptr; };
    sdk_functions.get_console_manager = [] { return reinterpret_cast<UEVR_FConsoleManagerHandle>(&g_malloc); };
    UEVR_ConsoleFunctions console{};
    console.find_variable = [](UEVR_FConsoleManagerHandle, const wchar_t* name) {
        int* const found = std::wstring(name) == L"r.MotionBlurQuality" ? &g_motion_blur : std::wstring(name) == L"r.AmbientOcclusion.Compute" ? &g_occlusion : nullptr;
        return reinterpret_cast<UEVR_IConsoleVariableHandle>(found);
    };
    console.variable_get_int = [](UEVR_IConsoleVariableHandle variable) { return *reinterpret_cast<int*>(variable); };
    sdk.console = &console;
    sdk.functions = &sdk_functions;

    CHECK(initialize(&param));
    CHECK(logged(std::string("[coc2018vr] version ") + argv[2] + " loaded"));
    CHECK(logged("file not found"));
    CHECK(logged("main_hand=right"));
    CHECK(g_tick != nullptr);
    CHECK(logged("explore: on, 3 requests") == explore);

    // Without a file the effects are off, also when the game turns one on again.
    for (int i = 0; g_tick && i < 2; ++i) {
        g_tick(nullptr, 0.1f);
        CHECK(g_motion_blur == 0);
        g_motion_blur = 3;
    }
    if (g_tick) g_tick(nullptr, 0.1f);
    CHECK(g_motion_blur == 0);

    // The tool can change the settings in the middle of a run.
    CHECK(fs::exists(g_directory / "coc2018vr.ini") == explore);
    if (explore) {
        std::ifstream stream(g_directory / "coc2018vr.ini");
        const std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
        CHECK(text == "\nturn = snap\n");
    }

    // Changing the file while the game runs changes the settings.
    CHECK(g_options["UI_OverlayType"] == "1" && std::stof(g_options["UI_Distance"]) == 2);
    std::ofstream(g_directory / "coc2018vr.ini") << "main_hand = left\ncrouch_depth = 35\nmotion_blur = on\npanel_curve = 0\npanel_height = 1.25\n";
    g_log.clear();
    for (int i = 0; g_tick && i < 50 && g_log.empty(); ++i) {
        Sleep(100);
        g_tick(nullptr, 0.1f);
    }
    CHECK(logged("main_hand=left follow_head=on crouch_depth=35 turn=smooth turn_speed=150 turn_angle=45 vignette=off vignette_angle=60 motion_blur=on depth_of_field=off"));
    if (g_tick) g_tick(nullptr, 0.1f);
    CHECK(g_options["UI_OverlayType"] == "0" && std::stof(g_options["UI_Size"]) == 1.25f);
    CHECK(g_motion_blur == 4); // what it was before the plugin
    g_motion_blur = 1;
    if (g_tick) g_tick(nullptr, 0.1f);
    CHECK(g_motion_blur == 1);
    CHECK(g_occlusion == 0); // a correction, with no setting

    // What UEVR puts in the engine moves to memory of the game.
    alignas(16) static std::byte engine[0x1000]{};
    void* by_uevr[2]{&g_malloc, nullptr};
    auto& list = *reinterpret_cast<void**>(engine + 0x978);
    auto* const sizes = reinterpret_cast<int*>(engine + 0x980);
    list = by_uevr;
    sizes[0] = sizes[1] = 1;
    if (g_tick) g_tick(reinterpret_cast<UEVR_UGameEngineHandle>(engine), 0.1f);
    CHECK(list == g_block && g_block[0] == &g_malloc);
    CHECK(logged("exit fix: view extensions moved"));

    CHECK((std::ranges::count(g_commands, L"first command") == 1) == explore);
    CHECK(fs::exists(g_directory / "explore.txt") == explore);
    if (explore) {
        std::ifstream stream(g_directory / "explore.txt");
        const std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
        CHECK(text.starts_with("== "));
        CHECK(text.find("line 1: run first command\ndone\n") != std::string::npos);
        CHECK(text.find("too late") == std::string::npos);
    }

    std::error_code in_use; // explore.txt is open until the process ends
    fs::remove_all(g_directory, in_use);
    if (g_failures > 0) std::printf("log:\n%s", g_log.c_str());
    return test_result();
}
