// What the game is showing, from the names of its stack of states.
// See docs/mapa-do-jogo.md.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace coc {

enum class Screen { game, menu, inventory, document, dialogue, scene, video, inspection, sequence, loading };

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

// How a screen is seen: the world around the player, the world behind the panel
// that has the interface, or the whole image of the game flat on the panel.
enum class Show { world, panel, flat };

// A conversation and a scene that takes the camera go to the panel unless the
// player wants them in 3D.
Show show_of(Screen screen, bool dialogue_3d, bool scene_3d);
// Whether the interface of the game is brought in front of the player.
bool opens_panel(Screen screen);
// Where the main hand points: the menus, and what is inspected unless the hand
// turns it.
bool takes_pointer(Screen screen, bool inspect_by_hand);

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
