// Opens the game with UEVR, the plugin and the simulated headset, follows a
// script and closes it, or keeps it open for other scripts. Started by scripts/game.ps1. See docs/testes-no-jogo.md.
#include "backup.hpp"
#include "game.hpp"
#include "requests.hpp"
#include "script.hpp"
#include "session.hpp"

#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <format>
#include <fstream>
#include <functional>
#include <map>
#include <share.h>
#include <stdexcept>

namespace fs = std::filesystem;
using namespace coc::run;

namespace {

constexpr wchar_t kGameArguments[] = L"-windowed -ResX=1280 -ResY=720";
constexpr double kWindowSeconds = 90;
constexpr double kHeadsetSeconds = 60;
// What a script may take beyond its own length: the first frame is late, and
// some frames take long while a level loads.
constexpr double kSpareSeconds = 60;
constexpr int kRestoreAttempts = 10;
// The scheduled task is killed after 3 hours, and then nothing is put back.
constexpr double kSessionSeconds = 2.5 * 60 * 60;

class Log {
public:
    explicit Log(const fs::path& path) { move_to(path); }
    ~Log() { std::fclose(file_); }
    Log(const Log&) = delete;
    Log& operator=(const Log&) = delete;

    // Each script of a game that stays open has its own.
    void move_to(const fs::path& path) {
        std::FILE* const file = _wfsopen(path.c_str(), L"w", _SH_DENYWR);
        if (!file) throw std::runtime_error("could not write " + path.string());
        if (file_) std::fclose(file_);
        file_ = file;
    }

    void operator()(const std::string& text) const {
        SYSTEMTIME now;
        GetLocalTime(&now);
        std::fprintf(file_, "%02d:%02d:%02d.%03d %s\n", now.wHour, now.wMinute, now.wSecond, now.wMilliseconds, text.c_str());
        std::fflush(file_);
    }

private:
    std::FILE* file_{};
};

class Options {
public:
    Options() {
        int count{};
        LPWSTR* const words = CommandLineToArgvW(GetCommandLineW(), &count);
        for (int i = 1; i + 1 < count; i += 2) values_[words[i]] = words[i + 1];
        LocalFree(words);
    }
    const std::wstring& operator[](const std::wstring& name) const {
        const auto found = values_.find(name);
        if (found == values_.end()) throw std::runtime_error("missing option " + fs::path(name).string());
        return found->second;
    }
    bool has(const std::wstring& name) const { return values_.contains(name); }

private:
    std::map<std::wstring, std::wstring> values_;
};

bool is_running(const std::wstring& program) {
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) throw std::runtime_error("could not list the processes");
    PROCESSENTRY32W entry{sizeof(entry)};
    bool found = false;
    for (BOOL more = Process32FirstW(snapshot, &entry); more && !found; more = Process32NextW(snapshot, &entry)) {
        found = _wcsicmp(entry.szExeFile, program.c_str()) == 0;
    }
    CloseHandle(snapshot);
    return found;
}

coc::sim::Script read_script(const fs::path& path) {
    if (!fs::exists(path)) throw std::runtime_error("there is no script " + path.string());
    const auto parsed = coc::sim::parse_script(read_whole(path));
    if (!parsed.errors.empty()) throw std::runtime_error("script, " + parsed.errors[0]);
    return parsed.script;
}

void check_requests(const fs::path& path) {
    if (!fs::exists(path)) throw std::runtime_error("there are no requests " + path.string());
    const auto parsed = coc::parse_requests(read_whole(path));
    if (!parsed.errors.empty()) throw std::runtime_error("requests, " + parsed.errors[0]);
}

// Replaces the lines of the options that are in the profile of the mod and keeps
// the others.
void set_options(const fs::path& path, const fs::path& profile) {
    std::map<std::string, std::string> options;
    std::ifstream wanted(profile);
    for (std::string line; std::getline(wanted, line);) {
        const auto equals = line.find('=');
        if (equals != std::string::npos) options[line.substr(0, equals)] = line.substr(equals + 1);
    }
    if (options.empty()) throw std::runtime_error("there are no options in " + profile.string());
    std::ifstream input(path);
    std::string text;
    for (std::string line; std::getline(input, line);) {
        if (!options.contains(line.substr(0, line.find('=')))) text += line + "\n";
    }
    input.close();
    for (const auto& [name, value] : options) text += name + "=" + value + "\n";
    std::ofstream output(path, std::ios::trunc);
    output << text;
    if (!output.flush()) throw std::runtime_error("could not write " + path.string());
}

fs::path sound_note(const Options& options) { return fs::path(options[L"--backup"]).replace_filename(L"coc2018vr-muted"); }

// Follows a script with the keyboard: without UEVR there are no controllers.
// Only for the menus. The captures and the poses are ignored.
void follow_with_keys(Game& game, const coc::sim::Script& script) {
    using coc::Hand;
    using coc::sim::Control;
    struct Key {
        WORD code;
        std::function<bool(double)> pressed;
        bool down{};
    };
    const auto button = [&](Hand hand, Control control) { return [&script, hand, control](double time) { return script.value(hand, control, time)[0] > 0.5f; }; };
    const auto stick = [&](std::size_t axis, float sign) { return [&script, axis, sign](double time) { return script.value(Hand::left, Control::stick, time)[axis] * sign > 0.5f; }; };
    Key keys[] = {{VK_RETURN, button(Hand::right, Control::lower_button)}, {VK_ESCAPE, button(Hand::right, Control::upper_button)},
                  {VK_UP, stick(1, 1)}, {VK_DOWN, stick(1, -1)}, {VK_LEFT, stick(0, -1)}, {VK_RIGHT, stick(0, 1)}};
    const auto start = std::chrono::steady_clock::now();
    game.wait_until("the script did not finish", script.end + kSpareSeconds, [&] {
        const double time = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        for (Key& key : keys) {
            if (key.pressed(time) == key.down) continue;
            key.down = !key.down;
            game.send_key(key.code, key.down);
        }
        return time >= script.end;
    });
}

// What belongs to the script in progress, and not to the whole test.
struct Turn {
    fs::path out;
    fs::file_time_type started = fs::file_time_type::clock::now();
    std::uintmax_t uevr_log_start{}; // what came before is of the earlier scripts
    bool collected{};
};

int collect(const Options& options, const Turn& turn);

void wait_for_script(Game& game, const fs::path& out, const coc::sim::Script& script) {
    const fs::path headset_log = out / L"headset.log";
    game.wait_until("the simulated headset did not start. An elevated process does not see it", kHeadsetSeconds, [&] { return fs::exists(headset_log); });
    game.wait_until("the script did not finish", script.end + kSpareSeconds,
                    [&] { return read_whole(headset_log).find(" script finished") != std::string::npos; });
}

// What the game has loaded, to compare with the build of whoever sends a script.
struct Loaded {
    std::string plugin, headset;
    coc::sim::Script script; // the first, which decided the size and the rate
};

fs::path headset_library(const fs::path& manifest) { return fs::path(manifest).replace_extension(L".dll"); }

coc::sim::Script check_command(const Command& command, const Loaded& loaded, double seconds_left) {
    if (read_whole(path_of(command, "plugin")) != loaded.plugin || read_whole(headset_library(path_of(command, "headset"))) != loaded.headset) {
        throw std::runtime_error("the build is not the one the game has open. Close the game with -Close and open it again");
    }
    const coc::sim::Script script = read_script(path_of(command, "script"));
    if (script.has_size && (script.eye_width != loaded.script.eye_width || script.eye_height != loaded.script.eye_height)) {
        throw std::runtime_error("the size of the image cannot change with the game open");
    }
    if (script.has_rate && script.refresh_rate != loaded.script.refresh_rate) throw std::runtime_error("the rate cannot change with the game open");
    if (command.contains("explore")) check_requests(path_of(command, "explore"));
    if (!fs::exists(path_of(command, "config"))) throw std::runtime_error("there is no configuration " + path_of(command, "config").string());
    if (script.end + kSpareSeconds > seconds_left) throw std::runtime_error("the game has been open for too long for this script. Close it with -Close and open it again");
    return script;
}

// Collects the result of a script and leaves the game as it is.
void finish_turn(const Options& options, Turn& turn, const Log& log) {
    turn.collected = true;
    try {
        const int reports = collect(options, turn);
        if (reports > 0) log(std::format("the game wrote {} error report(s)", reports));
    } catch (const std::exception& error) {
        log(std::string("ERROR not every log was copied: ") + error.what());
    }
}

// Returns when asked to close the game, or when nobody asks for anything for
// long enough. A command with a mistake costs that command, not the scene.
void take_scripts(const Options& options, Game& game, const Session& session, const Loaded& loaded, Turn& turn, Log& log) {
    using Clock = std::chrono::steady_clock;
    const double idle = std::stod(options[L"--keep"]);
    const auto opened = Clock::now();
    const auto seconds_since = [](Clock::time_point time) { return std::chrono::duration<double>(Clock::now() - time).count(); };
    const fs::path profile = options[L"--profile"];
    for (;;) {
        finish_turn(options, turn, log);
        auto waiting = Clock::now();
        session.set_ready(true);
        log("the game stays open");
        log("result: ok");
        std::optional<Command> command;
        const auto expired = [&] { return seconds_since(waiting) >= idle || seconds_since(opened) >= kSessionSeconds; };
        for (;;) {
            game.wait_until("waiting for a script", kSessionSeconds * 2, [&] { return (command = session.take()).has_value() || expired(); });
            if (!command) {
                session.set_ready(false);
                log("no other script came in time");
                turn = {.out = turn.out / L"after"};
                return;
            }
            const fs::path out = path_of(*command, "out");
            session.set_ready(false);
            fs::create_directories(out);
            log.move_to(out / L"runner.log");
            const std::uintmax_t uevr_log = fs::exists(profile / L"log.txt") ? fs::file_size(profile / L"log.txt") : 0;
            if (command->contains("close")) {
                turn = {.out = out, .uevr_log_start = uevr_log};
                return;
            }
            coc::sim::Script script;
            try {
                script = check_command(*command, loaded, kSessionSeconds - seconds_since(opened));
                fs::copy_file(path_of(*command, "config"), profile / L"coc2018vr.ini", fs::copy_options::overwrite_existing);
            } catch (const std::exception& error) {
                waiting = Clock::now();
                session.set_ready(true);
                log("the game stays open");
                log(std::string("result: failed, ") + error.what());
                continue;
            }
            turn = {.out = out, .uevr_log_start = uevr_log};
            write_whole(session.headset_file(), utf8(path_of(*command, "script")) + "\n" + utf8(out) + "\n" + utf8(path_of(*command, "explore")) + "\n");
            log("gave the script to the open game");
            wait_for_script(game, out, script);
            log("the script finished");
            break;
        }
    }
}

void play(const Options& options, Turn& turn, const coc::sim::Script& script, Log& log) {
    const fs::path out = turn.out;
    const std::wstring without = options.has(L"--without") ? options[L"--without"] : L"";
    const fs::path profile = options[L"--profile"], uevr = options[L"--uevr"];
    const fs::path installed = profile / L"plugins" / fs::path(options[L"--plugin"]).filename();
    fs::create_directories(installed.parent_path());
    if (without.empty()) fs::copy_file(options[L"--plugin"], installed, fs::copy_options::overwrite_existing);
    else fs::remove(installed);
    if (options.has(L"--saves")) {
        const fs::path saves = fs::path(options[L"--saved"]) / L"SaveGames";
        fs::remove_all(saves);
        fs::copy(options[L"--saves"], saves, fs::copy_options::recursive);
    }
    fs::remove(profile / L"log.txt"); // the one collected has to be of this run
    set_options(profile / L"config.txt", options[L"--uevr-options"]);
    fs::copy_file(options[L"--config"], profile / L"coc2018vr.ini", fs::copy_options::overwrite_existing);

    // Only this process and the game see them: the runtime of the system stays.
    SetEnvironmentVariableW(L"XR_RUNTIME_JSON", options[L"--headset"].c_str());
    SetEnvironmentVariableW(L"COC2018VR_SIM_SCRIPT", options[L"--script"].c_str());
    SetEnvironmentVariableW(L"COC2018VR_SIM_OUT", out.c_str());
    SetEnvironmentVariableW(L"COC2018VR_EXPLORE", options.has(L"--explore") ? options[L"--explore"].c_str() : nullptr);
    SetEnvironmentVariableW(L"COC2018VR_EXPLORE_OUT", out.c_str());
    std::optional<Session> session;
    if (options.has(L"--keep")) session.emplace(options[L"--session"]);
    SetEnvironmentVariableW(L"COC2018VR_SIM_NEXT", session ? session->headset_file().c_str() : nullptr);
    const Loaded loaded{read_whole(options[L"--plugin"]), read_whole(headset_library(options[L"--headset"])), script};

    Game game(options[L"--game"], kGameArguments, sound_note(options), options.has(L"--visible"), std::ref(log));
    game.wait_until("the window of the game did not open", kWindowSeconds, [&] { return game.has_window(); });
    log("the window is open, on the hidden desktop");
    game.wait(std::stod(options[L"--settle"]));

    if (without == L"uevr") {
        follow_with_keys(game, script);
    } else {
        // UEVR looks for the loader among the libraries already in the process.
        game.load_library(uevr / L"openxr_loader.dll");
        game.load_library(uevr / L"UEVRBackend.dll");
        game.wait_until("the simulated headset did not start. An elevated process does not see it", kHeadsetSeconds, [&] { return fs::exists(out / L"headset.log"); });
        log("the simulated headset started");
        wait_for_script(game, out, script);
    }
    log("the script finished");
    if (session) take_scripts(options, game, *session, loaded, turn, log);
    if (options.has(L"--quit")) game.wait_for_exit(std::stod(options[L"--quit"]));
    game.close();
}

// Returns how many error reports the game wrote.
int collect(const Options& options, const Turn& turn) {
    const fs::path& out = turn.out;
    fs::create_directories(out);
    const fs::path profile = options[L"--profile"], saved = options[L"--saved"], reports = saved / L"Logs";
    if (fs::exists(saved / L"SaveGames")) fs::copy(saved / L"SaveGames", out / L"saves", fs::copy_options::recursive);
    if (fs::exists(profile / L"config.txt")) fs::copy_file(profile / L"config.txt", out / L"uevr-config.txt", fs::copy_options::overwrite_existing);
    if (fs::exists(profile / L"log.txt")) {
        const std::string text = read_whole(profile / L"log.txt");
        std::ofstream(out / L"uevr-log.txt", std::ios::binary) << text.substr(std::min<std::size_t>(text.size(), turn.uevr_log_start));
    }
    if (fs::exists(profile / L"coc2018vr.ini")) fs::copy_file(profile / L"coc2018vr.ini", out / L"coc2018vr.ini", fs::copy_options::overwrite_existing);
    int count = 0;
    if (!fs::exists(reports)) return count;
    for (const auto& entry : fs::directory_iterator(reports)) {
        if (entry.last_write_time() < turn.started) continue;
        fs::create_directories(out / L"crash");
        fs::copy(entry.path(), out / L"crash" / entry.path().filename(), fs::copy_options::recursive | fs::copy_options::overwrite_existing);
        ++count;
    }
    return count;
}

// The files of a process that was just closed may stay locked for a moment.
void restore(const Backup& backup, const Log& log) {
    for (int attempt = 1;; ++attempt) {
        try {
            backup.restore();
            log("saves, configuration and UEVR profile are as before");
            return;
        } catch (const std::exception& error) {
            if (attempt == kRestoreAttempts) throw;
            log(std::string("not restored yet: ") + error.what());
            Sleep(1000);
        }
    }
}

// Windows only lets the sound of an open program be changed.
void give_sound_back(const Options& options, const Log& log) {
    Game game(options[L"--game"], kGameArguments, sound_note(options), options.has(L"--visible"), std::ref(log));
    game.wait_until("the game did not use the sound", kWindowSeconds, [&] { return game.has_sound(); });
    game.close();
}

// Undoes what a test that died left behind.
void recover(const Options& options, const fs::path& out, const std::vector<Folder>& folders, const Backup& backup, const Log& log) {
    const bool muted = fs::exists(sound_note(options));
    if (backup.exists()) {
        // The live files may be newer than the test, if someone played since.
        Backup(out / L"replaced", folders).take();
        log("the files that were there are now in the folder \"replaced\"");
    } else if (muted) {
        backup.take(); // the game is about to open
    } else {
        throw std::runtime_error("there is nothing to restore");
    }
    std::string failure;
    try {
        if (muted) give_sound_back(options, log);
    } catch (const std::exception& error) {
        failure = std::string("the game may still be muted in the volume mixer: ") + error.what();
    }
    restore(backup, log);
    if (!failure.empty()) throw std::runtime_error(failure);
}

void run(const Options& options, const fs::path& out, Log& log) {
    const HANDLE single = CreateMutexW(nullptr, TRUE, L"coc2018vr-game");
    if (!single || GetLastError() == ERROR_ALREADY_EXISTS) throw std::runtime_error("another test is running");
    if (is_running(fs::path(options[L"--game"]).filename())) throw std::runtime_error("the game is already open, and it is not this test's to close");

    const fs::path saved = options[L"--saved"];
    const std::vector<Folder> folders{{L"SaveGames", saved / L"SaveGames"}, {L"Config", saved / L"Config"}, {L"UEVR", options[L"--profile"]}};
    const Backup backup(options[L"--backup"], folders);
    if (options.has(L"--restore")) {
        recover(options, out, folders, backup, log);
        return;
    }
    if (backup.exists()) throw std::runtime_error(
        "an earlier test did not end, and its backup is in " + fs::path(options[L"--backup"]).string() + ". Use -Restore");

    const coc::sim::Script script = read_script(options[L"--script"]);
    backup.take();
    log("copied saves, configuration and UEVR profile");
    Turn turn{.out = out};
    std::string failure;
    try {
        play(options, turn, script, log);
    } catch (const std::exception& error) {
        failure = error.what();
        log("ERROR " + failure);
    }
    // Writing over the files of an open game would mix the two.
    if (is_running(fs::path(options[L"--game"]).filename())) throw std::runtime_error("the game is still open. The backup is in " + fs::path(options[L"--backup"]).string());
    // The game ended while it waited, after the result of the last script.
    if (turn.collected) turn = {.out = turn.out / L"after", .started = turn.started, .uevr_log_start = turn.uevr_log_start};
    try {
        const int reports = collect(options, turn);
        if (reports > 0) log(std::format("the game wrote {} error report(s)", reports));
        if (reports > 0 && failure.empty() && options.has(L"--quit")) failure = std::format("the game wrote {} error report(s)", reports);
    } catch (const std::exception& error) {
        log(std::string("ERROR not every log was copied: ") + error.what());
        // An error report may be among them.
        if (failure.empty() && options.has(L"--quit")) failure = "the error reports were not checked";
    }
    restore(backup, log);
    if (!failure.empty()) throw std::runtime_error(failure);
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    try {
        const Options options;
        const fs::path out = options[L"--out"];
        fs::create_directories(out);
        Log log(out / L"runner.log");
        // scripts/game.ps1 waits for a line that starts with "result".
        try {
            if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) throw std::runtime_error("no COM, so the game could not be muted");
            run(options, out, log);
            log("result: ok");
            return 0;
        } catch (const std::exception& error) {
            log(std::string("result: failed, ") + error.what());
            return 1;
        }
    } catch (const std::exception&) {
        return 2; // there is nowhere to write
    }
}
