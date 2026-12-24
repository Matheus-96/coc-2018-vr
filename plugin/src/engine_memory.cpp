#include "engine_memory.hpp"

#include <windows.h>

#include <array>
#include <cstring>

namespace coc {
namespace {

// Far more than the one that UEVR adds.
constexpr std::int32_t kMaximum = 16;

} // namespace

ViewExtensionsFix::Result ViewExtensionsFix::update(void* engine, const Allocate& allocate) {
    if (stopped_ || !engine) return Result::nothing;
    auto& list = *reinterpret_cast<ViewExtensions*>(static_cast<std::byte*>(engine) + kViewExtensionsOffset);
    // An empty list may still have memory. UEVR is not in it yet.
    if (!list.items || list.count == 0 || list.items == seen_) return Result::nothing;

    // In another version of the game this may be something else, so the pointer
    // is not trusted.
    std::array<ViewExtensions::Item, kMaximum> items;
    const bool plausible = list.count > 0 && list.count <= kMaximum && list.capacity >= list.count;
    const std::size_t size = plausible ? list.count * sizeof(ViewExtensions::Item) : 0;
    SIZE_T read{};
    if (!plausible || !ReadProcessMemory(GetCurrentProcess(), list.items, items.data(), size, &read) || read != size || !items[0].object) {
        stopped_ = true;
        return Result::unexpected;
    }

    auto* const moved = static_cast<ViewExtensions::Item*>(allocate(size));
    if (!moved) {
        stopped_ = true;
        return Result::no_memory;
    }
    std::memcpy(moved, items.data(), size);
    // The old block is left to UEVR, which allocated it.
    list.items = moved;
    list.capacity = list.count;
    seen_ = moved;
    return Result::moved;
}

} // namespace coc
