// Opens the game with UEVR, the plugin and the simulated headset, follows a
// script and closes it. Started by scripts/game.ps1. See docs/testes-no-jogo.md.
#include "backup.hpp"
#include "game.hpp"
#include "script.hpp"

#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>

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

class Log {
public:
    explicit Log(const fs::path& path) : file_(_wfsopen(path.c_str(), L"w", _SH_DENYWR)) {
        if (!file_) throw std::runtime_error("could not write " + path.string());
    }
    ~Log() { std::fclose(file_); }
    Log(const Log&) = delete;
    Log& operator=(const Log&) = delete;

    void operator()(const std::string& text) const {
        SYSTEMTIME now;
        GetLocalTime(&now);
        std::fprintf(file_, "%02d:%02d:%02d.%03d %s\n", now.wHour, now.wMinute, now.wSecond, now.wMilliseconds, text.c_str());
        std::fflush(file_);
    }

private:
    std::FILE* file_;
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

std::string read_text(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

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
    const auto parsed = coc::sim::parse_script(read_text(path));
    if (!parsed.errors.empty()) throw std::runtime_error("script, " + parsed.errors[0]);
    return parsed.script;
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

void play(const Options& options, const fs::path& out, const coc::sim::Script& script, const Log& log) {
    const std::wstring without = options.has(L"--without") ? options[L"--without"] : L"";
    const fs::path profile = options[L"--profile"], uevr = options[L"--uevr"], headset_log = out / L"headset.log";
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

    Game game(options[L"--game"], kGameArguments, sound_note(options), std::ref(log));
    game.wait_until("the window of the game did not open", kWindowSeconds, [&] { return game.has_window(); });
    log("the window is open, on the hidden desktop");
    game.wait(std::stod(options[L"--settle"]));

    if (without == L"uevr") {
        follow_with_keys(game, script);
    } else {
        // UEVR looks for the loader among the libraries already in the process.
        game.load_library(uevr / L"openxr_loader.dll");
        game.load_library(uevr / L"UEVRBackend.dll");
        game.wait_until("the simulated headset did not start. An elevated process does not see it", kHeadsetSeconds, [&] { return fs::exists(headset_log); });
        log("the simulated headset started");
        game.wait_until("the script did not finish", script.end + kSpareSeconds,
                        [&] { return read_text(headset_log).find(" script finished") != std::string::npos; });
    }
    log("the script finished");
    if (options.has(L"--quit")) game.wait_for_exit(std::stod(options[L"--quit"]));
    game.close();
}

// Returns how many error reports the game wrote.
int collect(const Options& options, const fs::path& out, fs::file_time_type started) {
    const fs::path profile = options[L"--profile"], saved = options[L"--saved"], reports = saved / L"Logs";
    if (fs::exists(saved / L"SaveGames")) fs::copy(saved / L"SaveGames", out / L"saves", fs::copy_options::recursive);
    for (const wchar_t* name : {L"log.txt", L"config.txt"}) {
        if (fs::exists(profile / name)) fs::copy_file(profile / name, out / (std::wstring(L"uevr-") + name), fs::copy_options::overwrite_existing);
    }
    if (fs::exists(profile / L"coc2018vr.ini")) fs::copy_file(profile / L"coc2018vr.ini", out / L"coc2018vr.ini", fs::copy_options::overwrite_existing);
    int count = 0;
    if (!fs::exists(reports)) return count;
    for (const auto& entry : fs::directory_iterator(reports)) {
        if (entry.last_write_time() < started) continue;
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
    Game game(options[L"--game"], kGameArguments, sound_note(options), std::ref(log));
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

void run(const Options& options, const fs::path& out, const Log& log) {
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
    const auto started = fs::file_time_type::clock::now();
    std::string failure;
    try {
        play(options, out, script, log);
    } catch (const std::exception& error) {
        failure = error.what();
        log("ERROR " + failure);
    }
    // Writing over the files of an open game would mix the two.
    if (is_running(fs::path(options[L"--game"]).filename())) throw std::runtime_error("the game is still open. The backup is in " + fs::path(options[L"--backup"]).string());
    try {
        const int reports = collect(options, out, started);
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
        const Log log(out / L"runner.log");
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
