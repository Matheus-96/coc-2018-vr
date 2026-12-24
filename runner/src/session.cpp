#include "session.hpp"

#include <windows.h>

#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace coc::run {

fs::path path_of(const Command& command, const std::string& name) {
    const auto found = command.find(name);
    if (found == command.end()) return {};
    return fs::path(std::u8string(found->second.begin(), found->second.end()));
}

std::string utf8(const fs::path& path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

std::string read_whole(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

void write_whole(const fs::path& path, const std::string& text) {
    fs::path draft = path;
    draft += L".new";
    std::ofstream stream(draft, std::ios::binary | std::ios::trunc);
    stream << text;
    stream.close();
    if (!stream) throw std::runtime_error("could not write " + draft.string());
    fs::rename(draft, path);
}

Session::Session(fs::path folder) : folder_(std::move(folder)) {
    fs::create_directories(folder_);
    for (const wchar_t* name : {L"ready", L"next.txt", L"headset.txt"}) fs::remove(folder_ / name);
}

Session::~Session() {
    std::error_code ignored;
    for (const wchar_t* name : {L"ready", L"next.txt", L"headset.txt"}) fs::remove(folder_ / name, ignored);
    fs::remove(folder_, ignored); // stays if there is anything else in it
}

void Session::set_ready(bool ready) const {
    if (ready) write_whole(folder_ / L"ready", std::to_string(GetCurrentProcessId()) + "\n");
    else fs::remove(folder_ / L"ready");
}

std::optional<Command> Session::take() const {
    const fs::path path = folder_ / L"next.txt";
    if (!fs::exists(path)) return std::nullopt;
    std::istringstream lines(read_whole(path));
    fs::remove(path);
    Command command;
    for (std::string line; std::getline(lines, line);) {
        if (line.ends_with('\r')) line.pop_back();
        const auto equals = line.find('=');
        if (equals != std::string::npos) command[line.substr(0, equals)] = line.substr(equals + 1);
    }
    return command;
}

} // namespace coc::run
