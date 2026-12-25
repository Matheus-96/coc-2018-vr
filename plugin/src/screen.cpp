#include "screen.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <string_view>

namespace coc {
namespace {

constexpr float kStable = 0.15f; // seconds
// The game stops for seconds while it loads, which is one frame and proves nothing.
constexpr float kLongestFrame = 0.05f;
// In the names of the items of the whole game that are read. The last ones are
// the titles of books.
constexpr std::array<std::string_view, 23> kReading{"letter", "note", "file", "book", "diary", "article", "document", "report", "prescription", "healthrecord", "ledger", "orders", "memories", "history", "map", "bible", "seaway", "message", "_case", "moby_dick", "under_the_seas", "monstrorum", "islands"};

} // namespace

const char* name_of(Screen screen) {
    switch (screen) {
    case Screen::game: return "game";
    case Screen::menu: return "menu";
    case Screen::inventory: return "inventory";
    case Screen::document: return "document";
    case Screen::dialogue: return "dialogue";
    case Screen::scene: return "scene";
    case Screen::video: return "video";
    case Screen::inspection: return "inspection";
    case Screen::sequence: return "sequence";
    case Screen::loading: return "loading";
    }
    return "unknown";
}

bool is_document(std::string_view sheet) {
    std::string name(sheet);
    std::ranges::transform(name, name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return std::ranges::any_of(kReading, [&](std::string_view word) { return name.find(word) != std::string::npos; });
}

std::optional<Screen> find_screen(const GameFacts& facts) {
    if (facts.states.empty()) return std::nullopt;
    const std::string_view top = facts.states.back();
    if (top == "CyaStateLoading") return Screen::loading;
    if (top.starts_with("CyaStateInspect")) return facts.reading ? Screen::document : Screen::inspection;
    if (top.starts_with("CyaStateDB")) return Screen::inventory;
    const auto is_scene = [](std::string_view state) { return state == "CyaStateCinematic" || state == "CyaStateCutscene"; };
    // A video, and the lines that run with it.
    if ((is_scene(top) || top.starts_with("CyaStateDialogue")) && std::ranges::find(facts.states, "CyaStateCinematic") != facts.states.end()) return Screen::video;
    if (is_scene(top)) return Screen::scene;
    if (top.starts_with("CyaStateDialogue")) {
        // The lines of a scene are a dialogue on top of it.
        return std::ranges::any_of(facts.states, is_scene) ? Screen::scene : Screen::dialogue;
    }
    if (top != "CyaStateInGame") return Screen::menu;
    if (!facts.own_view) return Screen::scene;
    return facts.input_locked ? Screen::sequence : Screen::game;
}

Show show_of(Screen screen, bool dialogue_3d, bool scene_3d) {
    switch (screen) {
    case Screen::game:
    case Screen::sequence: return Show::world;
    case Screen::dialogue: return dialogue_3d ? Show::world : Show::flat;
    case Screen::scene: return scene_3d ? Show::world : Show::flat;
    default: return Show::panel;
    }
}

bool opens_panel(Screen screen) { return screen != Screen::game && screen != Screen::sequence; }

bool takes_pointer(Screen screen, bool inspect_by_hand) {
    if (screen == Screen::document || screen == Screen::inspection) return !inspect_by_hand;
    return screen == Screen::menu || screen == Screen::inventory;
}

bool ScreenWatch::update(std::optional<Screen> seen, float seconds) {
    if (!seen || seen == current_) {
        next_.reset();
        return false;
    }
    if (seen != next_) {
        next_ = seen;
        lasted_ = 0;
        return false;
    }
    lasted_ += std::min(seconds, kLongestFrame);
    if (lasted_ < kStable) return false;
    current_ = seen;
    next_.reset();
    return true;
}

} // namespace coc
