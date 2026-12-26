// Fires the weapon in the hand to where its barrel points, with the trigger of
// that hand. The game only knows how to fire at whoever it chose at the middle of
// the view: the mod chooses instead, and the game does the rest. See
// docs/luzes-e-armas.md.
#pragma once

#include "aim.hpp"
#include "carrying.hpp"

#include <windows.h>
#include <xinput.h>

#include <uevr/API.hpp>

#include <array>
#include <atomic>
#include <optional>
#include <vector>

namespace coc {

class Shooting {
public:
    // In the world.
    struct Line {
        Vec3 from, to;
    };

    // On the game thread, once per frame, after the things in the hands.
    void tick(const Settings& settings, PlayerHands& hands, const Carrying& carrying, float seconds);
    // The game is not to fire by itself.
    void read_gamepad(std::uint32_t result, std::uint32_t index, XINPUT_STATE& state) const;
    // From the barrel to what a shot would hit. Empty without a weapon in a hand.
    const std::optional<Line>& line() const { return line_; }

private:
    using Object = uevr::API::UObject;
    struct Person {
        Object* actor;
        int index; // among all the objects, to know if it is still there
    };

    void find_people(Object* pawn);
    std::vector<Standing> standing();
    void fire(const Carrying::Weapon& weapon, const Aimed& aimed, Vec3 from, Vec3 ahead, float reach, Object* wall);
    // Whose it is, of the ones standing.
    std::optional<std::size_t> person_of(Object* thing) const;

    std::vector<Person> people_; // of the map, alive or not
    std::array<std::optional<Quat>, 2> held_; // the barrel, as seen from each hand
    const void* last_ = nullptr; // the weapon of the last frame
    int last_side_ = 0, frames_ = 0; // in that hand
    float search_ = 0, wait_ = 0; // seconds
    bool pulled_ = false, told_ = false;
    std::optional<Line> line_;
    std::atomic<bool> armed_ = false, with_other_ = false; // the trigger of the other hand fires
};

} // namespace coc
