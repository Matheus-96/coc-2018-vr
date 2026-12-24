// Reads from the game what it is showing. The only place that does.
// See screen.hpp for what it means.
#pragma once

#include "screen.hpp"

#include <uevr/API.hpp>

#include <optional>
#include <vector>

namespace coc {

class GameScreen {
public:
    using Object = uevr::API::UObject;

    // On the game thread, once per frame, before anything that uses the rest.
    void tick(float seconds);

    // Of this frame. Empty if the game did not say.
    std::optional<Screen> now() const { return now_; }
    bool own_view() const { return own_view_; } // the character's, and not of another camera
    bool using_object() const { return using_object_; } // as a door that opens
    // The one that lasted, and whether it is new in this frame.
    std::optional<Screen> stable() const { return watch_.current(); }
    bool changed() const { return changed_; }

private:
    bool read_states();
    bool reads_document(const Object* state);

    GameFacts facts_;
    std::vector<int> names_; // of the classes of the states, to notice a change
    const void* sheet_ = nullptr; // of the item inspected. Only to be compared
    std::optional<Screen> now_;
    bool own_view_ = false, using_object_ = false, changed_ = false;
    ScreenWatch watch_;
    bool missing_ = false; // already in the log
};

// Also for who needs the pawn: in a scene the camera is another object.
bool sees_through(const uevr::API::UObject* pawn, const uevr::API::UObject* controller);

} // namespace coc
