// A program on a hidden desktop, or on the one of the user, muted, that closes together with this one.
#pragma once

#include "audio.hpp"

#include <windows.h>

#include <filesystem>
#include <functional>
#include <string>

namespace coc::run {

class Game {
public:
    using Log = std::function<void(const std::string&)>;

    // Exceptions are the errors of every function.
    // For the note, see Silence. Visible is only for when the user asks for it.
    Game(const std::filesystem::path& program, const std::wstring& arguments, const std::filesystem::path& sound_note, bool visible, Log log);
    ~Game();
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    // Waits until the condition holds. Meanwhile, keeps the game muted and
    // fails if it ends or, unless it is visible, shows itself on the desktop of
    // the user.
    void wait_until(const std::string& what, double seconds, const std::function<bool()>& condition);
    void wait(double seconds);
    // The main window of an Unreal game, not the picture it shows while loading.
    bool has_window() const;
    // Goes through the messages of the window, so it needs no focus.
    void send_key(WORD key, bool down) const;
    bool has_sound() const { return silence_.has_session(); }
    void load_library(const std::filesystem::path& library);
    // Waits for the game to end by itself and logs how long it took.
    void wait_for_exit(double seconds);
    // Gives the sound back and ends the process. Does nothing the second time.
    void close();

private:
    bool ended() const;
    void watch();
    void check();

    Log log_;
    HDESK desktop_{}; // null when the game is visible
    HANDLE job_{};
    PROCESS_INFORMATION process_{};
    Silence silence_{0, {}};
};

} // namespace coc::run
