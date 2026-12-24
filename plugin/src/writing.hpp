// What the game writes during the action: reads it, to draw it in the room, and
// hides what it replaces. The only place that does. See docs/legendas.md.
#pragma once

#include "config.hpp"
#include "math.hpp"

#include <uevr/API.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace coc {

struct Prompt {
    Vec3 world; // where the object is
    std::wstring label; // empty for one that is only marked
};

struct Writing {
    std::wstring subtitle; // empty when nobody speaks
    std::vector<Prompt> prompts;
};

class GameWriting {
public:
    using Object = uevr::API::UObject;

    // On the game thread, once per frame. Draws says whether the mod can write
    // in the room, and playing whether the character is free in the world.
    Writing read(const Settings& settings, bool draws, bool playing, float seconds);

private:
    struct Found {
        Object* object;
        int index; // in the array of objects, to notice that it is gone
    };

    void find_widgets();
    std::wstring subtitle(bool hide);
    std::vector<Prompt> prompts();
    void crosshair(bool shown);

    std::vector<Found> subtitles_, cinematics_, huds_;
    float until_search_ = 0;
    bool hidden_ = false; // the subtitles of the game
    std::wstring last_; // subtitle, for the log
    std::size_t last_prompts_ = 0;
};

} // namespace coc
