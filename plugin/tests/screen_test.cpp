#include "screen.hpp"

#include "check.hpp"

using namespace coc;

namespace {

constexpr float kFrame = 1.0f / 72;

void finding() {
    const auto find = [](std::vector<std::string> states) { return find_screen({.states = std::move(states)}); };
    CHECK(!find({}));
    CHECK(find({"CyaStateInGame"}) == Screen::game);
    CHECK(find({"CyaStatePreGame", "CyaStatePressStart"}) == Screen::menu);
    CHECK(find({"CyaStatePreGame", "CyaStateMainMenu", "CyaStateNewGame"}) == Screen::menu);
    CHECK(find({"CyaStateInGame", "CyaStatePause"}) == Screen::menu);
    CHECK(find({"CyaStateInGame", "CyaStateNobodySaw"}) == Screen::menu);
    CHECK(find({"CyaStateLoading"}) == Screen::loading);
    CHECK(find({"CyaStateInGame", "CyaStateDB", "CyaStateDB_Inventory", "CyaStateDB_Inventory_Base"}) == Screen::inventory);
    CHECK(find({"CyaStateInGame", "CyaStateDB", "CyaStateDB_Case", "CyaStateDB_Case_Diary"}) == Screen::inventory);
    CHECK(find({"CyaStateInGame", "CyaStateInspect_Default"}) == Screen::inspection);
    CHECK(find_screen({.states = {"CyaStateInGame", "CyaStateInspect_Default"}, .reading = true}) == Screen::document);
    CHECK(find({"CyaStateInGame", "CyaStateDialogue"}) == Screen::dialogue);
    CHECK(find({"CyaStateInGame", "CyaStateDialogue", "CyaStateDialogueChoice"}) == Screen::dialogue);
    CHECK(find({"CyaStateInGame", "CyaStateCinematic"}) == Screen::video);
    CHECK(find({"CyaStateInGame", "CyaStateCinematic", "CyaStateDialogue"}) == Screen::video);
    CHECK(find({"CyaStateInGame", "CyaStateCutscene"}) == Screen::scene);
    CHECK(find({"CyaStateInGame", "CyaStateCutscene", "CyaStateDialogue"}) == Screen::scene);
    CHECK(find({"CyaStateInGame", "CyaStateCutscene", "CyaStatePause"}) == Screen::menu);
    CHECK(find_screen({.states = {"CyaStateInGame"}, .own_view = false}) == Screen::scene);
    CHECK(find_screen({.states = {"CyaStateInGame"}, .input_locked = true}) == Screen::sequence);
    // A menu locks the character too, and is still a menu.
    CHECK(find_screen({.states = {"CyaStateInGame", "CyaStatePause"}, .input_locked = true}) == Screen::menu);

    // Where each screen is seen, with the choices of the player.
    for (const Screen screen : {Screen::menu, Screen::inventory, Screen::document, Screen::inspection, Screen::loading, Screen::video}) {
        CHECK(show_of(screen, false, false) == Show::panel);
        CHECK(show_of(screen, true, true) == Show::panel);
        CHECK(opens_panel(screen));
    }
    for (const Screen screen : {Screen::game, Screen::sequence}) {
        CHECK(show_of(screen, false, false) == Show::world);
        CHECK(!opens_panel(screen));
    }
    CHECK(show_of(Screen::dialogue, false, true) == Show::flat);
    CHECK(show_of(Screen::dialogue, true, false) == Show::world);
    CHECK(show_of(Screen::scene, true, false) == Show::flat);
    CHECK(show_of(Screen::scene, false, true) == Show::world);
    // In 3D too, the lines and the choices are on a panel in front.
    CHECK(opens_panel(Screen::dialogue));
    CHECK(opens_panel(Screen::scene));
    // Where the pointer of the hand works.
    for (const bool by_hand : {true, false}) {
        for (const Screen screen : {Screen::menu, Screen::inventory}) CHECK(takes_pointer(screen, by_hand));
        for (const Screen screen : {Screen::document, Screen::inspection}) CHECK(takes_pointer(screen, by_hand) == !by_hand);
        for (const Screen screen : {Screen::game, Screen::sequence, Screen::dialogue, Screen::scene, Screen::video, Screen::loading}) CHECK(!takes_pointer(screen, by_hand));
    }
}

void reading() {
    for (const char* sheet : {"M01S05_HawkinsFile_C", "M01S05_Case01_C", "M02S08_CatNote_C", "M06S13_FullerLetter_C", "M05S07_PuritanDiary4_C", "M08S11_MalleusMonstrorumOpened_C", "M04S09_PierceHealthRecord_C", "M03S02_seaway_C"}) CHECK(is_document(sheet));
    for (const char* sheet : {"M01S05_Painting_C", "ItemSheet_Lighter_C", "ItemSheet_Cylinder_SandersRecord_C", "M06S13_PhotoSarahSanders_C", "S03M03_CharlesLocket_C", "M02S08_PegLeg_C", ""}) CHECK(!is_document(sheet));
}

// How many changes there were.
int hold(ScreenWatch& watch, std::optional<Screen> screen, float seconds) {
    int changes = 0;
    for (float time = 0; time < seconds; time += kFrame) changes += watch.update(screen, kFrame);
    return changes;
}

void watching() {
    ScreenWatch watch;
    CHECK(!watch.current());
    CHECK(hold(watch, Screen::game, 0.13f) == 0 && !watch.current());
    CHECK(hold(watch, Screen::game, 0.1f) == 1 && watch.current() == Screen::game);
    CHECK(hold(watch, Screen::game, 1) == 0);

    // The blinks of the game, also when they come one after the other.
    for (int i = 0; i < 100; ++i) {
        CHECK(!watch.update(Screen::menu, kFrame) && !watch.update(Screen::menu, kFrame));
        CHECK(!watch.update(i % 2 ? Screen::game : Screen::inventory, kFrame));
    }
    CHECK(watch.current() == Screen::game);
    CHECK(hold(watch, std::nullopt, 1) == 0 && watch.current() == Screen::game);

    CHECK(hold(watch, Screen::inventory, 0.2f) == 1 && watch.current() == Screen::inventory);

    // One long frame is still one frame.
    CHECK(!watch.update(Screen::loading, 5) && !watch.update(Screen::loading, 5));
    CHECK(watch.current() == Screen::inventory);
    CHECK(hold(watch, Screen::loading, 0.2f) == 1);
}

} // namespace

int main() {
    finding();
    reading();
    watching();
    return test_result();
}
