// How a test that keeps the game open is asked for the next script, through
// files in one folder. scripts/game.ps1 writes the commands. See
// docs/testes-no-jogo.md.
#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>

namespace coc::run {

// Lines "name=value", in UTF-8.
using Command = std::map<std::string, std::string>;

std::filesystem::path path_of(const Command& command, const std::string& name); // empty if it is not there

// Whoever reads the file sees all of it or nothing.
void write_whole(const std::filesystem::path& path, const std::string& text);
std::string utf8(const std::filesystem::path& path);
std::string read_whole(const std::filesystem::path& path);

class Session {
public:
    // Forgets what an earlier test left in the folder.
    explicit Session(std::filesystem::path folder);
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    // The file "ready" exists while a command would be taken.
    void set_ready(bool ready) const;
    std::optional<Command> take() const;

    // Read by the simulated headset. See look_for_next_script in runtime.cpp.
    std::filesystem::path headset_file() const { return folder_ / L"headset.txt"; }

private:
    std::filesystem::path folder_;
};

} // namespace coc::run
