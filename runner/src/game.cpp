#include "game.hpp"

#include <chrono>
#include <format>
#include <stdexcept>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

namespace coc::run {
namespace {

constexpr wchar_t kDesktop[] = L"coc2018vr-game";
constexpr wchar_t kWindowClass[] = L"UnrealWindow";
constexpr DWORD kPollMs = 100;
constexpr double kLibrarySeconds = 60;
constexpr DWORD kCloseMs = 60000;

[[noreturn]] void fail(const std::string& what) { throw std::runtime_error(what + ", error " + std::to_string(GetLastError())); }

// Tests run in the session of the Windows services, where it has another name.
std::wstring window_station() {
    wchar_t name[256]{};
    if (!GetUserObjectInformationW(GetProcessWindowStation(), UOI_NAME, name, sizeof(name), nullptr)) fail("could not name the window station");
    return name;
}

struct Search {
    DWORD process{};
    const wchar_t* window_class{}; // any, when null
    HWND found{};
};

BOOL CALLBACK find_window(HWND window, LPARAM parameter) {
    auto& search = *reinterpret_cast<Search*>(parameter);
    DWORD process{};
    GetWindowThreadProcessId(window, &process);
    // IsWindowVisible is always false in the session of the services.
    if (process != search.process || !(GetWindowLongW(window, GWL_STYLE) & WS_VISIBLE)) return TRUE;
    wchar_t name[256]{};
    GetClassNameW(window, name, static_cast<int>(std::size(name)));
    if (!search.window_class || std::wstring(name) == search.window_class) search.found = window;
    return !search.found;
}

} // namespace

Game::Game(const fs::path& program, const std::wstring& arguments, const fs::path& sound_note, bool visible, Log log) : log_(std::move(log)) {
    try {
        // The process cannot outlive the job, nor the job this program.
        job_ = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!job_ || !SetInformationJobObject(job_, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) fail("could not create the job");

        if (!visible) desktop_ = CreateDesktopW(kDesktop, nullptr, nullptr, 0, GENERIC_ALL, nullptr);
        if (!visible && !desktop_) fail("could not create the hidden desktop");

        std::wstring place = window_station() + L"\\" + kDesktop;
        STARTUPINFOW startup{sizeof(startup)};
        if (!visible) startup.lpDesktop = place.data();
        std::wstring command = L"\"" + program.wstring() + L"\" " + arguments;
        if (!CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS, nullptr,
                            program.parent_path().c_str(), &startup, &process_)) {
            fail("could not open the game");
        }
        if (!AssignProcessToJobObject(job_, process_.hProcess)) fail("could not put the game in the job");
        silence_ = Silence(process_.dwProcessId, sound_note);
        if (ResumeThread(process_.hThread) == static_cast<DWORD>(-1)) fail("could not start the game");
        log_("opened the game, process " + std::to_string(process_.dwProcessId));
    } catch (...) {
        close();
        throw;
    }
}

Game::~Game() {
    try {
        close();
    } catch (const std::exception& error) {
        log_(std::string("ERROR ") + error.what());
    }
}

bool Game::ended() const { return WaitForSingleObject(process_.hProcess, 0) == WAIT_OBJECT_0; }

void Game::watch() {
    if (const int muted = silence_.update()) {
        log_("muted " + std::to_string(muted) + " audio session(s)" + (silence_.found_muted() ? ", which the player had already muted" : ""));
    }
    if (!desktop_) return;
    Search shown{process_.dwProcessId};
    EnumWindows(find_window, reinterpret_cast<LPARAM>(&shown));
    if (shown.found) throw std::runtime_error("the game opened a window on the desktop of the user");
}

void Game::check() {
    watch();
    if (!ended()) return;
    DWORD code{};
    GetExitCodeProcess(process_.hProcess, &code);
    throw std::runtime_error("the game ended by itself, code " + std::to_string(code));
}

void Game::wait_until(const std::string& what, double seconds, const std::function<bool()>& condition) {
    const auto limit = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
    for (;;) {
        check();
        if (condition()) return;
        if (std::chrono::steady_clock::now() >= limit) throw std::runtime_error("time is up: " + what);
        Sleep(kPollMs);
    }
}

void Game::wait(double seconds) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
    wait_until("waiting", seconds + 60, [&] { return std::chrono::steady_clock::now() >= end; });
}

bool Game::has_window() const {
    Search search{process_.dwProcessId, kWindowClass};
    EnumDesktopWindows(desktop_, find_window, reinterpret_cast<LPARAM>(&search));
    return search.found;
}

void Game::send_key(WORD key, bool down) const {
    bool sent = false;
    // Windows only takes messages from a thread of the same desktop, and a
    // thread that already did something else may not move to another one.
    std::thread([&] {
        Search search{process_.dwProcessId, kWindowClass};
        if (desktop_ && !SetThreadDesktop(desktop_)) return;
        EnumDesktopWindows(desktop_, find_window, reinterpret_cast<LPARAM>(&search));
        LPARAM details = 1 | static_cast<LPARAM>(MapVirtualKeyW(key, MAPVK_VK_TO_VSC)) << 16;
        if (key >= VK_PRIOR && key <= VK_DOWN) details |= 1 << 24; // the arrows, not the numeric keypad
        if (!down) details |= 3LL << 30;
        sent = search.found && PostMessageW(search.found, down ? WM_KEYDOWN : WM_KEYUP, key, details);
    }).join();
    if (!sent) throw std::runtime_error("could not send a key to the game");
}

void Game::wait_for_exit(double seconds) {
    const auto start = std::chrono::steady_clock::now();
    const auto elapsed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); };
    while (!ended()) {
        if (elapsed() >= seconds) throw std::runtime_error(std::format("the game did not quit in {:.0f} s", seconds));
        watch();
        Sleep(kPollMs);
    }
    DWORD code{};
    GetExitCodeProcess(process_.hProcess, &code);
    log_(std::format("the game quit by itself in {:.1f} s, code {}", elapsed(), code));
    if (code) throw std::runtime_error("the game quit with an error, code " + std::to_string(code));
}

void Game::load_library(const fs::path& library) {
    const std::string name = library.filename().string();
    if (!fs::exists(library)) throw std::runtime_error("there is no " + library.string());
    const std::wstring path = library.wstring();
    const std::size_t size = (path.size() + 1) * sizeof(wchar_t);
    // Not freed on failure: the process is about to be closed.
    void* const remote = VirtualAllocEx(process_.hProcess, nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remote || !WriteProcessMemory(process_.hProcess, remote, path.c_str(), size, nullptr)) fail("could not write into the game");
    // Windows loads kernel32 at the same address in every process.
    const auto entry = reinterpret_cast<LPTHREAD_START_ROUTINE>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"));
    const HANDLE thread = CreateRemoteThread(process_.hProcess, nullptr, 0, entry, remote, 0, nullptr);
    if (!thread) fail("could not start a thread in the game");
    try {
        wait_until(name + " did not load", kLibrarySeconds, [&] { return WaitForSingleObject(thread, 0) == WAIT_OBJECT_0; });
    } catch (...) {
        CloseHandle(thread);
        throw;
    }
    DWORD module{};
    GetExitCodeThread(thread, &module);
    CloseHandle(thread);
    VirtualFreeEx(process_.hProcess, remote, 0, MEM_RELEASE);
    if (module == 0) throw std::runtime_error("the game refused " + name);
    log_("loaded " + name);
}

void Game::close() {
    std::string failure;
    if (process_.hProcess) {
        // Stopped first, so that nothing is heard between the two steps.
        using Suspend = LONG(NTAPI*)(HANDLE);
        const auto suspend = reinterpret_cast<Suspend>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtSuspendProcess"));
        if (suspend) suspend(process_.hProcess);
        log_(silence_.undo() ? "the sound is as before" : "ERROR the game may still be muted in the volume mixer");
        TerminateJobObject(job_, 1);
        TerminateProcess(process_.hProcess, 1); // in case it never got into the job
        if (WaitForSingleObject(process_.hProcess, kCloseMs) == WAIT_OBJECT_0) log_("the game is closed");
        else failure = "the game did not close, process " + std::to_string(process_.dwProcessId);
        CloseHandle(process_.hThread);
        CloseHandle(process_.hProcess);
        process_ = {};
    }
    if (desktop_) CloseDesktop(desktop_);
    if (job_) CloseHandle(job_);
    desktop_ = nullptr;
    job_ = nullptr;
    if (!failure.empty()) throw std::runtime_error(failure);
}

} // namespace coc::run
