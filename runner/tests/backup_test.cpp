// Usage: backup_test <empty folder to work in>
#include "backup.hpp"

#include "../../plugin/tests/check.hpp"

#include <windows.h>

#include <chrono>
#include <fstream>
#include <string>

namespace fs = std::filesystem;
using namespace coc::run;

namespace {

void write(const fs::path& path, const std::string& text) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

std::string read(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

template <typename Function> bool throws(Function function) {
    try {
        function();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

struct Case {
    explicit Case(const fs::path& root) : live(root / "live"), backup(root / "backup", {{L"Saves", live / "Saves"}, {L"New", live / "New"}}) {
        fs::remove_all(root);
        write(live / "Saves/slot0.sav", "player");
        write(live / "Saves/same.sav", "rewritten");
        fs::last_write_time(live / "Saves/same.sav", old);
        write(live / "Saves/deep/config.ini", "old");
        fs::create_directories(live / "Saves/empty");
    }
    fs::path live;
    Backup backup;
    static inline const fs::file_time_type old = fs::file_time_type::clock::now() - std::chrono::hours(24);
};

void puts_everything_back(const fs::path& root) {
    const Case test(root);
    const auto written = fs::last_write_time(test.live / "Saves/slot0.sav");
    test.backup.take();
    CHECK(test.backup.exists());

    write(test.live / "Saves/slot0.sav", "tested"); // the same size
    write(test.live / "Saves/same.sav", "rewritten"); // with the same contents
    write(test.live / "Saves/slot1.sav", "made by the test");
    write(test.live / "Saves/empty/more/file", "x");
    fs::remove_all(test.live / "Saves/deep");
    write(test.live / "New/file", "x"); // did not exist at all
    test.backup.restore();

    CHECK(read(test.live / "Saves/slot0.sav") == "player");
    CHECK(fs::last_write_time(test.live / "Saves/slot0.sav") == written);
    CHECK(fs::last_write_time(test.live / "Saves/same.sav") == Case::old);
    CHECK(read(test.live / "Saves/deep/config.ini") == "old");
    CHECK(!fs::exists(test.live / "Saves/slot1.sav"));
    CHECK(fs::is_empty(test.live / "Saves/empty"));
    CHECK(!fs::exists(test.live / "New"));
    CHECK(!test.backup.exists());
}

void never_replaces_a_backup(const fs::path& root) {
    const Case test(root);
    test.backup.take();
    write(test.live / "Saves/slot0.sav", "tested");
    CHECK(throws([&] { test.backup.take(); }));
    test.backup.restore();
    CHECK(read(test.live / "Saves/slot0.sav") == "player");
}

void without_a_backup_nothing_changes(const fs::path& root) {
    const Case test(root);
    CHECK(throws([&] { test.backup.restore(); }));
    CHECK(read(test.live / "Saves/slot0.sav") == "player");
}

void keeps_the_backup_when_a_file_is_locked(const fs::path& root) {
    const Case test(root);
    test.backup.take();
    write(test.live / "Saves/slot0.sav", "tested");
    const HANDLE lock = CreateFileW((test.live / "Saves/slot0.sav").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(throws([&] { test.backup.restore(); }));
    CHECK(test.backup.exists());
    CloseHandle(lock);
    test.backup.restore();
    CHECK(read(test.live / "Saves/slot0.sav") == "player");
}

// Players lock Engine.ini this way, to keep their own graphics settings.
void handles_read_only_files(const fs::path& root) {
    const Case test(root);
    const fs::path file = test.live / "Saves/slot0.sav";
    SetFileAttributesW(file.c_str(), FILE_ATTRIBUTE_READONLY);
    test.backup.take();
    SetFileAttributesW(file.c_str(), FILE_ATTRIBUTE_NORMAL);
    write(file, "tested");
    SetFileAttributesW(file.c_str(), FILE_ATTRIBUTE_READONLY);
    write(test.live / "Saves/slot1.sav", "made by the test");
    SetFileAttributesW((test.live / "Saves/slot1.sav").c_str(), FILE_ATTRIBUTE_READONLY);
    CHECK(!throws([&] { test.backup.restore(); }));
    CHECK(read(file) == "player");
    CHECK(GetFileAttributesW(file.c_str()) & FILE_ATTRIBUTE_READONLY);
    CHECK(!fs::exists(test.live / "Saves/slot1.sav"));
    CHECK(!test.backup.exists());

    // The game took the attribute away and left the contents.
    test.backup.take();
    SetFileAttributesW(file.c_str(), FILE_ATTRIBUTE_NORMAL);
    CHECK(!throws([&] { test.backup.restore(); }));
    CHECK(GetFileAttributesW(file.c_str()) & FILE_ATTRIBUTE_READONLY);
}

void compares_trees(const fs::path& root) {
    fs::remove_all(root);
    write(root / "a/file", "1");
    write(root / "b/file", "1");
    CHECK(same_tree(root / "a", root / "b"));
    write(root / "b/file", "2");
    CHECK(!same_tree(root / "a", root / "b"));
    write(root / "b/file", "1");
    fs::create_directories(root / "b/folder");
    CHECK(!same_tree(root / "a", root / "b"));
    CHECK(same_tree(root / "neither", root / "nor"));
    fs::create_directories(root / "nor");
    CHECK(!same_tree(root / "neither", root / "nor"));
}

} // namespace

int main(int count, char** arguments) {
    if (count != 2) return 2;
    const fs::path root = arguments[1];
    puts_everything_back(root / "back");
    never_replaces_a_backup(root / "twice");
    without_a_backup_nothing_changes(root / "none");
    keeps_the_backup_when_a_file_is_locked(root / "locked");
    handles_read_only_files(root / "read only");
    compares_trees(root / "trees");
    return test_result();
}
