#include "backup.hpp"

#include <windows.h>

#include <algorithm>
#include <fstream>
#include <map>
#include <stdexcept>

namespace fs = std::filesystem;

namespace coc::run {
namespace {

// Relative path of everything inside, and whether it is a folder. In order, so
// that a folder comes before what it contains.
std::map<fs::path, bool> list(const fs::path& root) {
    std::map<fs::path, bool> items;
    if (!fs::exists(root)) return items;
    for (const auto& entry : fs::recursive_directory_iterator(root)) {
        items[entry.path().lexically_relative(root)] = entry.is_directory();
    }
    return items;
}

bool same_file(const fs::path& a, const fs::path& b) {
    if (fs::file_size(a) != fs::file_size(b)) return false;
    std::ifstream first(a, std::ios::binary), second(b, std::ios::binary);
    if (!first || !second) throw std::runtime_error("could not read " + (first ? b : a).filename().string());
    std::vector<char> x(1 << 16), y(1 << 16);
    while (first && second) {
        first.read(x.data(), static_cast<std::streamsize>(x.size()));
        second.read(y.data(), static_cast<std::streamsize>(y.size()));
        if (first.gcount() != second.gcount() || !std::equal(x.begin(), x.begin() + first.gcount(), y.begin())) return false;
    }
    if (first.bad() || second.bad()) throw std::runtime_error("could not read " + a.filename().string());
    return true;
}

bool same_details(const fs::path& a, const fs::path& b) {
    const auto read_only = [](const fs::path& path) { return GetFileAttributesW(path.c_str()) & FILE_ATTRIBUTE_READONLY; };
    return fs::last_write_time(a) == fs::last_write_time(b) && read_only(a) == read_only(b);
}

// Makes `to` the same as `from`.
void mirror(const fs::path& from, const fs::path& to) {
    if (!fs::exists(from)) {
        fs::remove_all(to);
        return;
    }
    fs::create_directories(to);
    const auto wanted = list(from), present = list(to);
    // Backwards, so that a folder is empty when its turn comes.
    for (auto item = present.rbegin(); item != present.rend(); ++item) {
        const auto match = wanted.find(item->first);
        if (match == wanted.end() || match->second != item->second) fs::remove(to / item->first);
    }
    for (const auto& [path, folder] : wanted) {
        if (folder) {
            fs::create_directories(to / path);
        } else if (!fs::exists(to / path) || !same_file(from / path, to / path) || !same_details(from / path, to / path)) {
            SetFileAttributesW((to / path).c_str(), FILE_ATTRIBUTE_NORMAL); // a read-only file cannot be written over
            // Keeps the date and the attributes, unlike writing the contents.
            if (!CopyFileW((from / path).c_str(), (to / path).c_str(), FALSE)) {
                throw std::runtime_error("could not copy " + path.string() + ", error " + std::to_string(GetLastError()));
            }
        }
    }
}

} // namespace

bool same_tree(const fs::path& a, const fs::path& b) {
    if (fs::exists(a) != fs::exists(b)) return false;
    const auto items = list(a);
    return items == list(b) && std::ranges::all_of(items, [&](const auto& item) { return item.second || same_file(a / item.first, b / item.first); });
}

Backup::Backup(fs::path root, std::vector<Folder> folders) : root_(std::move(root)), folders_(std::move(folders)) {}

bool Backup::exists() const { return fs::exists(root_); }

void Backup::take() const {
    if (exists()) throw std::runtime_error("there is already a backup in " + root_.string());
    // Only a whole backup has the final name.
    fs::path draft = root_;
    draft += L".part";
    fs::remove_all(draft);
    fs::create_directories(draft);
    for (const Folder& folder : folders_) {
        mirror(folder.live, draft / folder.name);
        if (!same_tree(folder.live, draft / folder.name)) throw std::runtime_error("the backup of " + folder.live.string() + " is not equal");
    }
    fs::rename(draft, root_);
}

void Backup::restore() const {
    // Without this check, a missing backup would look like folders that did not
    // exist before the test, and those are removed.
    if (!exists()) throw std::runtime_error("there is no backup in " + root_.string());
    for (const Folder& folder : folders_) {
        mirror(root_ / folder.name, folder.live);
        if (!same_tree(root_ / folder.name, folder.live)) throw std::runtime_error(folder.live.string() + " is not equal to its backup");
    }
    // From here on it is no longer a whole backup.
    fs::path done = root_;
    done += L".part";
    fs::remove_all(done);
    fs::rename(root_, done);
    fs::remove_all(done);
}

} // namespace coc::run
