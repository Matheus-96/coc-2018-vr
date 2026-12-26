// Puts the things of the character in the hands, on the body or on the floor, as
// belongings.hpp says. The inventory of the game is never changed: only what its
// own button does, and where the thing is drawn. See docs/objetos.md.
#pragma once

#include "belongings.hpp"
#include "config.hpp"
#include "game_screen.hpp"
#include "player_hands.hpp"

#include <uevr/API.hpp>

#include <array>
#include <string>
#include <vector>

namespace coc {

class Carrying {
public:
    // On the game thread, once per frame, after the hands.
    void tick(const Settings& settings, const GameScreen& screen, PlayerHands& hands, std::array<bool, 2> at_things, float seconds);
    bool takes_grip(int side) const { return things_.takes_grip(side); }

    using Object = uevr::API::UObject;
    // The one in a hand while the player plays, for this frame.
    struct Weapon {
        Object* actor;
        Object* sheet;
        Object* inventory;
        int side; // of the hand
    };
    const std::optional<Weapon>& weapon() const { return weapon_; }

private:
    // Of the game, for each belonging and in the same order.
    struct Item {
        Object* sheet;
        Object* actor;
        int index; // of the actor among all the objects, to know if it is still there
        std::string name;
        Rotator on_body; // from the chest
    };

    bool read_items(Object* inventory);
    std::vector<Seen> look(Object* inventory) const;
    void place(const Belonging& thing, const Item& item, const Settings& settings, Object* pawn, bool playing, const std::optional<Torso>& torso);
    void give_back(PlayerHands& hands, Object* mesh);

    Belongings things_;
    std::vector<Item> items_;
    std::vector<Object*> sheets_, actors_; // all of the inventory, to see a change
    std::vector<Belonging::At> logged_;
    std::optional<Weapon> weapon_;
};

} // namespace coc
