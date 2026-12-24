#include "game_screen.hpp"

#include "objects.hpp"

namespace coc {
namespace {

using uevr::API;
using Object = API::UObject;

std::string narrow(const std::wstring& text) {
    std::string result;
    for (const wchar_t c : text) result += c < 128 ? static_cast<char>(c) : '?';
    return result;
}

} // namespace

bool sees_through(const Object* pawn, const Object* controller) {
    // The first field of ViewTarget is its target.
    return pawn && controller && property<Object*>(property<Object*>(controller, L"PlayerCameraManager"), L"ViewTarget") == pawn;
}

// A document and any other object are inspected in the same state.
bool GameScreen::reads_document(const Object* state) {
    const auto* const sheet = property<API::UClass*>(state, L"ItemSheetClass");
    if (!sheet) return false;
    if (sheet == sheet_) return facts_.reading;
    sheet_ = sheet;
    const std::string name = narrow(sheet->get_fname()->to_string());
    API::get()->log_info("[coc2018vr] screen: inspecting %s", name.c_str());
    return is_document(name);
}

bool GameScreen::read_states() {
    struct {
        Object** data;
        int count, capacity;
    } stack{};
    const Object* const game = property<Object*>(API::get()->get_engine(), L"GameInstance");
    stack = property<decltype(stack)>(property<Object*>(game, L"StateManager"), L"StateStack");
    if (!stack.data || stack.count <= 0) return false;

    std::vector<int> names;
    for (int i = 0; i < stack.count; ++i) names.push_back(stack.data[i] ? stack.data[i]->get_class()->get_fname()->comparison_index : 0);
    if (names != names_) {
        facts_.states.clear();
        for (int i = 0; i < stack.count; ++i) facts_.states.push_back(stack.data[i] ? narrow(stack.data[i]->get_class()->get_fname()->to_string()) : "");
        names_ = std::move(names);
        sheet_ = nullptr;
    }
    const bool inspecting = facts_.states.back().starts_with("CyaStateInspect");
    facts_.reading = inspecting && reads_document(stack.data[stack.count - 1]);
    return true;
}

void GameScreen::tick(float seconds) {
    Object* const pawn = API::get()->get_local_pawn(0);
    own_view_ = sees_through(pawn, API::get()->get_player_controller(0));
    using_object_ = false;
    if (!read_states()) {
        if (own_view_ && !missing_) {
            API::get()->log_warn("[coc2018vr] screen: the state of the game was not found");
            missing_ = true;
        }
        now_.reset();
    } else {
        const bool in_game = facts_.states.back() == "CyaStateInGame";
        facts_.own_view = own_view_;
        facts_.input_locked = in_game && own_view_ && ask(pawn, L"IsInputLocked");
        now_ = find_screen(facts_);
        if (now_ == Screen::game) {
            // Opening a door locks nothing. A hiding place is in use while the
            // player is in it, and looks around.
            using_object_ = property<Object*>(property<Object*>(pawn, L"InteractiveObjectComponent"), L"InteractiveObject") && !ask(pawn, L"IsInHideout");
        }
    }
    changed_ = watch_.update(now_, seconds);
    if (changed_) API::get()->log_info("[coc2018vr] screen: %s", name_of(*watch_.current()));
}

} // namespace coc
