// Puts the game's files back as they were before a test. See docs/testes-no-jogo.md.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace coc::run {

struct Folder {
    std::wstring name; // inside the backup
    std::filesystem::path live;
};

// True when both have the same files, with the same contents, and the same
// folders. A folder that does not exist is not the same as an empty one.
bool same_tree(const std::filesystem::path& a, const std::filesystem::path& b);

// The errors of every function are exceptions. A backup that could not be put
// back stays on the disk.
class Backup {
public:
    Backup(std::filesystem::path root, std::vector<Folder> folders);

    // A backup on the disk means that a test did not end, and that the live
    // files may be the ones it left.
    bool exists() const;
    // Copies the live folders and compares the copy. Refuses to replace a backup.
    void take() const;
    // Changes only what is different, compares the result and drops the backup.
    void restore() const;

private:
    std::filesystem::path root_;
    std::vector<Folder> folders_;
};

} // namespace coc::run
