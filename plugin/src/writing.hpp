// What the game writes during the action: reads it, to draw it in the room, and
// hides what it replaces. The only place that does. See docs/legendas.md.
#pragma once

#include "config.hpp"

#include <uevr/API.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace coc {

struct Writing {
    std::wstring subtitle; // empty when nobody speaks
};

class GameWriting {
public:
    using Object = uevr::API::UObject;

    // On the game thread, once per frame. Draws says whether the mod can write
    // in the room.
    Writing read(const Settings& settings, bool draws, float seconds);

private:
    struct Found {
        Object* object;
        int index; // in the array of objects, to notice that it is gone
    };

    void find_widgets();
    std::wstring subtitle(bool hide);

    std::vector<Found> subtitles_, cinematics_;
    float until_search_ = 0;
    bool hidden_ = false; // the subtitles of the game
    std::wstring last_; // subtitle, for the log
};

} // namespace coc
