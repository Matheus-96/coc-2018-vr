// Runs the real program with a fake game.
// Usage: runner_test <runner> <fake game> <fake uevr dll> <empty folder to work in>
#include "backup.hpp"

#include "../../plugin/tests/check.hpp"

#include <windows.h>
#include <tlhelp32.h>

#include <fstream>
#include <string>

namespace fs = std::filesystem;

namespace {

fs::path g_runner, g_game, g_uevr, g_root;

void write(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

std::string read(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

bool contains(const fs::path& file, const std::string& text) {
    const bool found = read(file).find(text) != std::string::npos;
    if (!found) std::printf("missing in %s: %s\n%s\n", file.string().c_str(), text.c_str(), read(file).c_str());
    return found;
}

int count_processes(const std::wstring& name) {
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W entry{sizeof(entry)};
    int count = 0;
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry)) count += name == entry.szExeFile;
    CloseHandle(snapshot);
    return count;
}

PROCESS_INFORMATION start(const fs::path& program, const std::wstring& arguments) {
    std::wstring command = L"\"" + program.wstring() + L"\" " + arguments;
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    CHECK(CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process));
    return process;
}

DWORD finish(const PROCESS_INFORMATION& process) {
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code{};
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hProcess);
    CloseHandle(process.hThread);
    return code;
}

// The files of a player, and a run of the program over them.
struct Case {
    explicit Case(const std::string& name) : root(g_root / name), before(g_root / (name + "-before")) {
        fs::remove_all(root);
        fs::remove_all(before);
        write(root / "Saved/SaveGames/slot0.sav", "player");
        write(root / "Saved/Config/Engine.ini", "[a]\n");
        write(root / "profile/config.txt", "VR_RenderingMethod=1\nVR_WorldScale=1.0\n");
        write(root / "profile/log.txt", "an earlier session");
        write(root / "script.txt", "1 capture a\n");
        write(root / "mod/config.txt", "VR_RenderingMethod=0\nVR_New=a=b\n");
        write(root / "mod/coc2018vr.ini", "main_hand = left\n");
        write(root / "profile/coc2018vr.ini", "of the player");
        write(root / "coc2018vr.dll", "plugin");
        fs::create_directories(root / "uevr");
        for (const char* library : {"openxr_loader.dll", "UEVRBackend.dll"}) fs::copy_file(g_uevr, root / "uevr" / library);
        fs::copy(root, before, fs::copy_options::recursive);
    }

    std::wstring arguments(const std::wstring& more = {}) const {
        const auto option = [&](const wchar_t* name, const fs::path& value) { return std::wstring(L" --") + name + L" \"" + value.wstring() + L"\""; };
        return option(L"game", g_game) + option(L"uevr", root / "uevr") + option(L"plugin", root / "coc2018vr.dll") +
               option(L"headset", root / "headset.json") + option(L"script", root / "script.txt") +
               option(L"uevr-options", root / "mod/config.txt") + option(L"config", root / "mod/coc2018vr.ini") + option(L"out", root / "out") +
               option(L"saved", root / "Saved") + option(L"profile", root / "profile") + option(L"backup", root / "backup") + L" --settle 0" + more;
    }

    DWORD run(const char* mode, const std::wstring& more = {}) const {
        SetEnvironmentVariableA("FAKE_GAME", mode);
        SetEnvironmentVariableW(L"FAKE_SAVED", (root / "Saved").c_str());
        return finish(start(g_runner, arguments(more)));
    }

    void check_left_as_found() const {
        CHECK(coc::run::same_tree(root / "Saved", before / "Saved"));
        CHECK(coc::run::same_tree(root / "profile", before / "profile"));
        CHECK(!fs::exists(root / "backup"));
        CHECK(count_processes(g_game.filename()) == 0);
    }

    fs::path root, before;
};

void runs_a_script() {
    const Case test("ok");
    CHECK(test.run("") == 0);
    CHECK(contains(test.root / "out/runner.log", "result: ok"));
    CHECK(contains(test.root / "out/seen.txt", "loader first"));
    CHECK(contains(test.root / "out/seen.txt", "runtime " + (test.root / "headset.json").string()));
    // The profile of the test, in place while the game was open.
    CHECK(contains(test.root / "out/uevr-config.txt", "VR_WorldScale=1.0"));
    CHECK(contains(test.root / "out/uevr-config.txt", "VR_RenderingMethod=0"));
    CHECK(contains(test.root / "out/uevr-config.txt", "VR_New=a=b"));
    CHECK(read(test.root / "out/uevr-config.txt").find("VR_RenderingMethod=1") == std::string::npos);
    CHECK(read(test.root / "out/coc2018vr.ini") == "main_hand = left\n");
    CHECK(!fs::exists(test.root / "out/uevr-log.txt"));
    test.check_left_as_found();
}

void explores_only_when_asked() {
    // One left in the environment must not turn the tool on.
    SetEnvironmentVariableW(L"COC2018VR_EXPLORE", L"left over");
    const Case off("no explore");
    CHECK(off.run("") == 0);
    CHECK(contains(off.root / "out/seen.txt", "explore \n"));
    SetEnvironmentVariableW(L"COC2018VR_EXPLORE", nullptr);

    const Case on("explore");
    CHECK(on.run("", L" --explore requests.txt") == 0);
    CHECK(contains(on.root / "out/seen.txt", "explore requests.txt\n"));
}

void closes_and_restores_after_a_crash() {
    const Case test("crash");
    CHECK(test.run("crash") == 1);
    CHECK(contains(test.root / "out/runner.log", "result: failed, the game ended by itself, code 3"));
    test.check_left_as_found();
}

void waits_for_the_game_to_quit() {
    const Case test("quit");
    CHECK(test.run("quits", L" --quit 10") == 0);
    CHECK(contains(test.root / "out/runner.log", "the game quit by itself in "));
    CHECK(contains(test.root / "out/runner.log", "result: ok"));
    CHECK(read(test.root / "out/saves/slot0.sav") == "tested");
    test.check_left_as_found();

    const Case stuck("stuck");
    CHECK(stuck.run("", L" --quit 2") == 1);
    CHECK(contains(stuck.root / "out/runner.log", "result: failed, the game did not quit in 2 s"));
    stuck.check_left_as_found();
}

void refuses_an_exit_with_an_error_report() {
    const Case test("quit with error");
    CHECK(test.run("quits badly", L" --quit 10") == 1);
    CHECK(contains(test.root / "out/runner.log", "result: failed, the game wrote 1 error report(s)"));
    CHECK(fs::exists(test.root / "out/crash/UE4CC-new/CrashContext.runtime-xml"));
}

void runs_without_the_plugin() {
    const Case test("without plugin");
    write(test.root / "profile/plugins/coc2018vr.dll", "installed by the player");
    write(test.before / "profile/plugins/coc2018vr.dll", "installed by the player");
    SetEnvironmentVariableA("FAKE_EXPECT_NO", (test.root / "profile/plugins/coc2018vr.dll").string().c_str());
    CHECK(test.run("", L" --without plugin") == 0);
    SetEnvironmentVariableA("FAKE_EXPECT_NO", nullptr);
    CHECK(contains(test.root / "out/seen.txt", "plugin absent"));
    test.check_left_as_found();
}

// The keyboard takes the place of the controllers.
void runs_without_uevr() {
    const Case test("without uevr");
    write(test.root / "script.txt", "0.5 left stick 0 1\n1 left stick 0 0\n2 right a 1\n");
    fs::copy_file(test.root / "script.txt", test.before / "script.txt", fs::copy_options::overwrite_existing);
    CHECK(test.run("", L" --without uevr --quit 5") == 0);
    CHECK(!fs::exists(test.root / "out/seen.txt"));
    test.check_left_as_found();
}

void uses_other_saves() {
    const Case test("other saves");
    write(test.root / "other/slot7.sav", "from another test");
    CHECK(test.run("", L" --saves \"" + (test.root / "other").wstring() + L"\"") == 0);
    CHECK(read(test.root / "out/saves/slot7.sav") == "from another test");
    CHECK(read(test.root / "other/slot7.sav") == "from another test");
    test.check_left_as_found();
}

void refuses_a_bad_script() {
    const Case test("bad script");
    write(test.root / "script.txt", "1 left triger 1\n");
    CHECK(test.run("") == 1);
    CHECK(contains(test.root / "out/runner.log", "result: failed, script, line 1: unknown control"));
    test.check_left_as_found();
}

void leaves_a_game_it_did_not_open() {
    const Case test("already open");
    SetEnvironmentVariableA("FAKE_GAME", "no window");
    SetEnvironmentVariableW(L"FAKE_SAVED", (g_root / "elsewhere").c_str());
    const PROCESS_INFORMATION other = start(g_game, L"");
    CHECK(test.run("") == 1);
    CHECK(contains(test.root / "out/runner.log", "result: failed, the game is already open"));
    CHECK(WaitForSingleObject(other.hProcess, 0) == WAIT_TIMEOUT);
    TerminateProcess(other.hProcess, 0);
    finish(other);
    test.check_left_as_found();
}

// Killed in the middle, it takes the game along. The next run does not go over
// the only good copy, and -Restore puts it back without losing what was there.
void recovers_from_its_own_death() {
    const Case test("killed");
    SetEnvironmentVariableA("FAKE_GAME", "never finishes");
    SetEnvironmentVariableW(L"FAKE_SAVED", (test.root / "Saved").c_str());
    const PROCESS_INFORMATION runner = start(g_runner, test.arguments());
    while (read(test.root / "out/runner.log").find("headset started") == std::string::npos &&
           WaitForSingleObject(runner.hProcess, 100) == WAIT_TIMEOUT) {}
    CHECK(count_processes(g_game.filename()) == 1);
    TerminateProcess(runner.hProcess, 9);
    finish(runner);
    for (int i = 0; i < 50 && count_processes(g_game.filename()) > 0; ++i) Sleep(100);
    CHECK(count_processes(g_game.filename()) == 0);

    CHECK(test.run("") == 1);
    CHECK(contains(test.root / "out/runner.log", "result: failed, an earlier test did not end"));
    CHECK(read(test.root / "Saved/SaveGames/slot0.sav") == "tested");
    CHECK(test.run("", L" --restore 1") == 0);
    CHECK(read(test.root / "out/replaced/SaveGames/slot1.sav") == "new");
    test.check_left_as_found();
}

// A game that stays open, and the commands scripts/game.ps1 would send to it.
struct OpenGame {
    OpenGame(const Case& files, const std::wstring& seconds) : test(files) {
        write(test.root / "headset.dll", "headset");
        SetEnvironmentVariableA("FAKE_GAME", "");
        SetEnvironmentVariableW(L"FAKE_SAVED", (test.root / "Saved").c_str());
        runner = start(g_runner, test.arguments(L" --keep " + seconds + L" --session \"" + (test.root / "session").wstring() + L"\""));
        wait_result("out");
    }

    // The first result, or nothing if it does not come.
    std::string wait_result(const std::string& out) const {
        for (int i = 0; i < 300; ++i, Sleep(50)) {
            const std::string text = read(test.root / out / "runner.log");
            const auto found = text.find("result: ");
            if (found != std::string::npos && text.find('\n', found) != std::string::npos) return text.substr(found, text.find('\n', found) - found - (text[text.find('\n', found) - 1] == '\r'));
        }
        return {};
    }

    std::string send(const std::string& out, const std::string& more) const {
        const auto line = [&](const char* name, const char* file) { return std::string(name) + "=" + (test.root / file).string() + "\n"; };
        write(test.root / "session/next.new", line("out", out.c_str()) + line("plugin", "coc2018vr.dll") + line("headset", "headset.json") +
                                                  line("config", "mod/coc2018vr.ini") + more);
        fs::rename(test.root / "session/next.new", test.root / "session/next.txt");
        return wait_result(out);
    }

    const Case& test;
    PROCESS_INFORMATION runner{};
};

DWORD process_of(const std::wstring& name) {
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W entry{sizeof(entry)};
    DWORD found = 0;
    for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry)) {
        if (name == entry.szExeFile) found = entry.th32ProcessID;
    }
    CloseHandle(snapshot);
    return found;
}

void follows_several_scripts() {
    const Case test("kept open");
    const std::string script = "script=" + (test.root / "script.txt").string() + "\n";
    write(test.root / "bad.txt", "1 left triger 1\n");
    write(test.root / "large.txt", "size 10 10\n");
    write(test.root / "requests.txt", "1 view\n");
    const OpenGame open(test, L"60");
    CHECK(contains(test.root / "out/runner.log", "result: ok"));
    CHECK(fs::exists(test.root / "session/ready"));
    CHECK(read(test.root / "out/saves/slot0.sav") == "tested");
    const DWORD game = process_of(g_game.filename());
    CHECK(game != 0);

    const std::string bad = "script=" + (test.root / "bad.txt").string() + "\n", large = "script=" + (test.root / "large.txt").string() + "\n";
    CHECK(open.send("bad script", bad) == "result: failed, script, line 1: unknown control");
    CHECK(open.send("large", large) == "result: failed, the size of the image cannot change with the game open");
    CHECK(open.send("bad requests", script + "explore=" + (test.root / "bad.txt").string() + "\n").starts_with("result: failed, requests, line 1: "));
    CHECK(!fs::exists(test.root / "bad script/headset.log"));

    // The log of UEVR goes on, and each result has only its part.
    write(test.root / "profile/log.txt", "first\n");
    CHECK(open.send("second", script + "explore=" + (test.root / "requests.txt").string() + "\n") == "result: ok");
    CHECK(contains(test.root / "second/seen.txt", "explore " + (test.root / "requests.txt").string()));
    CHECK(read(test.root / "second/uevr-log.txt").empty());
    CHECK(open.send("third", script) == "result: ok");
    CHECK(contains(test.root / "third/seen.txt", "explore \n"));
    CHECK(process_of(g_game.filename()) == game);

    write(test.root / "coc2018vr.dll", "another build");
    CHECK(open.send("other build", script).starts_with("result: failed, the build is not the one the game has open"));
    CHECK(process_of(g_game.filename()) == game);

    CHECK(open.send("closed", "close=1\n") == "result: ok");
    CHECK(finish(open.runner) == 0);
    CHECK(!fs::exists(test.root / "session"));
    test.check_left_as_found();
}

void closes_a_forgotten_game() {
    const Case test("forgotten");
    const OpenGame open(test, L"1");
    CHECK(finish(open.runner) == 0);
    CHECK(contains(test.root / "out/runner.log", "no other script came in time"));
    test.check_left_as_found();
}

void restores_when_a_kept_game_ends() {
    const Case test("kept and crashed");
    const OpenGame open(test, L"60");
    const HANDLE game = OpenProcess(PROCESS_TERMINATE, FALSE, process_of(g_game.filename()));
    CHECK(TerminateProcess(game, 3));
    CloseHandle(game);
    CHECK(finish(open.runner) == 1);
    CHECK(contains(test.root / "out/runner.log", "result: failed, the game ended by itself, code 3"));
    test.check_left_as_found();
}

} // namespace

int main(int count, char** arguments) {
    if (count != 5) return 2;
    g_runner = fs::absolute(arguments[1]);
    g_game = fs::absolute(arguments[2]);
    g_uevr = fs::absolute(arguments[3]);
    g_root = fs::absolute(arguments[4]);
    runs_a_script();
    explores_only_when_asked();
    closes_and_restores_after_a_crash();
    waits_for_the_game_to_quit();
    refuses_an_exit_with_an_error_report();
    runs_without_the_plugin();
    runs_without_uevr();
    uses_other_saves();
    refuses_a_bad_script();
    leaves_a_game_it_did_not_open();
    recovers_from_its_own_death();
    follows_several_scripts();
    closes_a_forgotten_game();
    restores_when_a_kept_game_ends();
    return test_result();
}
