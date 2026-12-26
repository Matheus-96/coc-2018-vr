// Uses things of the game with the hands: the grip does to what the hand is at,
// or points at, what the button of the game does to what the eyes are on.
// See docs/maos.md.
#pragma once

#include "carrying.hpp"
#include "config.hpp"
#include "game_screen.hpp"
#include "player_hands.hpp"
#include "reach.hpp"

#include <uevr/API.hpp>

#include <windows.h>
#include <Xinput.h>

#include <array>
#include <atomic>
#include <map>
#include <vector>

namespace coc {

class Using {
public:
    // On the game thread, once per frame, before the game and after the hands.
    void tick(const Settings& settings, const GameScreen& screen, const PlayerHands& hands, const Carrying& carrying);
    // Whether the hand is at something that its grip would use.
    bool at_thing(int side) const { return reaches_[side].at() != nullptr; }
    // After the game used what it had to.
    void after_tick();
    // What the game is about to read, after UEVR put the Touch in it.
    void read_gamepad(std::uint32_t result, std::uint32_t index, XINPUT_STATE& state);

private:
    using Object = uevr::API::UObject;
    struct Array {
        Object** data;
        int count, capacity;
    };
    // What is asked only once of each thing in reach of the character.
    struct Known {
        std::vector<Object*> meshes;
        bool document = false;
        WORD button = 0; // that the game uses it with
    };

    const Known& know(Object* interaction);
    void focus(Object* manager, Object* interaction);
    void widen(Object* interaction, const wchar_t* limit, float needed);

    struct Widened {
        Object* interaction;
        const wchar_t* limit;
        float value; // of the game
    };

    std::map<Object*, Known> known_;
    std::vector<Widened> widened_; // only during the tick of the game
    std::array<Reach, 2> reaches_;
    std::array<Grip, 2> grips_;
    std::atomic<WORD> pressed_ = 0, taken_ = 0; // buttons of the game
};

} // namespace coc
