// Memory of the engine that UEVR fills in. See docs/saida-do-jogo.md.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

namespace coc {

// Where UEngine keeps the list of view extensions, in Unreal 4.15.2 as built
// for this game.
inline constexpr std::size_t kViewExtensionsOffset = 0x978;

// The list that Unreal calls TArray, with the shared pointers it holds.
struct ViewExtensions {
    struct Item {
        void* object;
        void* references;
    };
    Item* items;
    std::int32_t count;
    std::int32_t capacity;
};

// UEVR adds itself to the view extensions with memory of its own. When the game
// closes, it gives the list to its own allocator, which does not know that
// memory, and stops with an error. This moves the list to memory of the game.
class ViewExtensionsFix {
public:
    enum class Result { nothing, moved, unexpected, no_memory };
    // Memory from the allocator of the game, or null.
    using Allocate = std::function<void*(std::size_t)>;

    // To be called on the game thread. Cheap when there is nothing to do.
    // After anything unexpected it leaves the list alone for good.
    Result update(void* engine, const Allocate& allocate);

private:
    const ViewExtensions::Item* seen_{};
    bool stopped_{};
};

} // namespace coc
