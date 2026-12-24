#include "engine_memory.hpp"

#include "check.hpp"

#include <vector>

using namespace coc;
using Result = ViewExtensionsFix::Result;

namespace {

struct Engine {
    alignas(16) std::byte bytes[0x1000]{};
    ViewExtensions& list() { return *reinterpret_cast<ViewExtensions*>(bytes + kViewExtensionsOffset); }
};

int g_allocations = 0;
ViewExtensions::Item g_game_memory[16];

void* allocate(std::size_t size) {
    ++g_allocations;
    return size <= sizeof(g_game_memory) ? g_game_memory : nullptr;
}

} // namespace

int main() {
    int object = 0, references = 0;
    ViewExtensions::Item uevr[]{{&object, &references}, {&object, nullptr}};

    {
        Engine engine;
        ViewExtensionsFix fix;
        CHECK(fix.update(nullptr, allocate) == Result::nothing);
        CHECK(fix.update(&engine, allocate) == Result::nothing); // UEVR is not there yet
        engine.list() = {uevr, 0, 8};
        CHECK(fix.update(&engine, allocate) == Result::nothing);
        CHECK(g_allocations == 0);

        engine.list() = {uevr, 2, 8};
        CHECK(fix.update(&engine, allocate) == Result::moved);
        CHECK(engine.list().items == g_game_memory);
        CHECK(engine.list().count == 2 && engine.list().capacity == 2);
        CHECK(g_game_memory[0].object == &object && g_game_memory[0].references == &references);
        CHECK(g_game_memory[1].object == &object && g_game_memory[1].references == nullptr);
        CHECK(uevr[0].object == &object);

        CHECK(fix.update(&engine, allocate) == Result::nothing);
        CHECK(g_allocations == 1);

        // UEVR sets itself up again.
        engine.list() = {uevr, 1, 1};
        CHECK(fix.update(&engine, allocate) == Result::moved);
        CHECK(engine.list().items == g_game_memory && engine.list().count == 1);
    }

    // Something else in that place stays as it is, and is not looked at again.
    const auto unreadable = reinterpret_cast<ViewExtensions::Item*>(std::uintptr_t{0x10});
    ViewExtensions::Item empty{};
    for (const ViewExtensions list : {ViewExtensions{uevr, -1, 4}, ViewExtensions{uevr, 2, 1}, ViewExtensions{uevr, 1000, 1000},
                                      ViewExtensions{unreadable, 1, 1}, ViewExtensions{&empty, 1, 1}}) {
        Engine engine;
        ViewExtensionsFix fix;
        engine.list() = list;
        CHECK(fix.update(&engine, allocate) == Result::unexpected);
        CHECK(engine.list().items == list.items && engine.list().count == list.count && engine.list().capacity == list.capacity);
        CHECK(fix.update(&engine, allocate) == Result::nothing);
    }

    {
        Engine engine;
        ViewExtensionsFix fix;
        engine.list() = {uevr, 1, 1};
        CHECK(fix.update(&engine, [](std::size_t) -> void* { return nullptr; }) == Result::no_memory);
        CHECK(engine.list().items == uevr);
        CHECK(fix.update(&engine, allocate) == Result::nothing);
    }
    return test_result();
}
