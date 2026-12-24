// What the game is showing, from the names of its stack of states.
// See docs/mapa-do-jogo.md.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace coc {

enum class Screen { game, menu, inventory, document, dialogue, scene, inspection, sequence, loading };

const char* name_of(Screen screen);

struct GameFacts {
    std::vector<std::string> states; // the last one is on top
    bool own_view = true; // seen by the character, and not by another camera
    bool input_locked = false;
    bool reading = false; // what is inspected is a document
};

// Whether an item is something to read. The game does not say: a painting and a
// letter are both a clue. What it calls the item does.
bool is_document(std::string_view sheet);

// Empty when there are no states. One that is not known counts as a menu.
std::optional<Screen> find_screen(const GameFacts& facts);

// The screens that are read on the panel, in place of the world.
bool on_panel(Screen screen);

// Believes in another screen only after it lasts: while the game changes from
// one to the other, it shows some that are not there.
class ScreenWatch {
public:
    // Once per frame. True when the screen changed.
    bool update(std::optional<Screen> seen, float seconds);
    std::optional<Screen> current() const { return current_; }

private:
    std::optional<Screen> current_, next_;
    float lasted_ = 0;
};

} // namespace coc
