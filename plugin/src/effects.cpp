#include "effects.hpp"

#include <string>

namespace coc {
namespace {

using uevr::API;
using Object = API::UObject;

// Looking for a variable goes through thousands of names.
constexpr int kTicksBetweenSearches = 60;

struct ArrayHeader {
    void* data;
    int count, capacity;
};

template <typename T> T property(const Object* object, const wchar_t* name) {
    const T* const value = object ? object->get_property_data<T>(name) : nullptr;
    return value ? *value : T{};
}

// Of the actors that came with the map of the player.
Object* find_actor(const Object* level, const wchar_t* name) {
    const auto* const array = API::FUObjectArray::get();
    const int count = array->get_object_count();
    for (int i = 0; i < count; ++i) {
        const auto* const item = array->get_item(i);
        if (item && item->object && item->object->get_outer() == level && item->object->get_fname()->to_string() == name) return item->object;
    }
    return nullptr;
}

Object* camera_manager() { return property<Object*>(API::get()->get_player_controller(0), L"PlayerCameraManager"); }

} // namespace

void Effects::set_quality(Quality& quality, bool on) const {
    if (on && !quality.original) return; // never touched
    if (!quality.variable) {
        auto* const console = ticks_ % kTicksBetweenSearches == 0 ? API::get()->get_console_manager() : nullptr;
        quality.variable = console ? console->find_variable(quality.name) : nullptr;
        if (!quality.variable) return;
    }
    const int current = quality.variable->get_int();
    const int wanted = on ? *quality.original : 0;
    if (current != wanted) {
        // As if typed in the console, which nothing else in the game overrules.
        API::get()->execute_command(std::wstring(quality.name) + L" " + std::to_wstring(wanted));
        API::get()->log_info("[coc2018vr] effects: %ls from %d to %d", quality.name, current, quality.variable->get_int());
    }
    if (on) quality.original.reset();
    else if (!quality.original) quality.original = current;
}

// The shakes that the game plays on the camera of the player.
void Effects::set_shakes(bool on) {
    if (on && !shakes_off_) return; // never touched
    Object* const manager = camera_manager();
    Object* const modifier = property<Object*>(manager, L"CachedCameraShakeMod");
    if (!modifier) return;
    // Each load of the game brings a new one.
    bool disabled = false;
    modifier->call_function(L"IsDisabled", &disabled);
    if (on) {
        if (disabled) modifier->call_function(L"EnableModifier", nullptr);
        shakes_off_ = false;
        return;
    }
    bool immediately = true;
    if (!disabled) {
        modifier->call_function(L"DisableModifier", &immediately);
        shakes_off_ = true;
        API::get()->log_info("[coc2018vr] effects: camera shakes off");
    }
    // Nothing else would remove them, now that they do not run.
    if (property<ArrayHeader>(modifier, L"ActiveShakes").count > 0) manager->call_function(L"StopAllCameraShakes", &immediately);
}

// The fog behind the main menu is drawn on the screen, not in the world. The
// screen is the image of both eyes, so each one shows other clouds, and only the
// left one a beam of light. Without it the background is black.
void Effects::hide_menu_fog() {
    const Object* const controller = API::get()->get_player_controller(0);
    const Object* const level = controller ? controller->get_outer() : nullptr;
    const Object* const world = level ? level->get_outer() : nullptr;
    const int map = world ? world->get_fname()->comparison_index : 0;
    // Each map has its own controller, but it may be where the last one was.
    if (controller == controller_ && map == map_) return;
    controller_ = controller;
    map_ = map;
    if (!world || world->get_fname()->to_string() != L"MainMenu_P") return;
    Object* const fog = find_actor(level, L"Sphere_5");
    if (!fog) return;
    bool hidden = true;
    fog->call_function(L"SetActorHiddenInGame", &hidden);
    API::get()->log_info("[coc2018vr] effects: fog of the main menu hidden");
}

void Effects::tick(const Settings& settings) {
    for (Quality& quality : qualities_) set_quality(quality, quality.wanted && settings.*quality.wanted);
    set_shakes(settings.camera_shake);
    hide_menu_fog();
    steady_ = !settings.camera_shake;
    ++ticks_;
}

void Effects::move_camera(Vec3& position, Rotator& rotation) {
    if (!steady_) return;
    auto* const controller = API::get()->get_player_controller(0);
    auto* const pawn = API::get()->get_local_pawn(0);
    // In a scene the camera is another object. The first field of ViewTarget is its target.
    if (!pawn || !controller || property<Object*>(camera_manager(), L"ViewTarget") != pawn) {
        pawn_ = nullptr;
        return;
    }
    if (pawn != pawn_) view_.reset();
    pawn_ = pawn;
    View anchor{{}, property<Rotator>(controller, L"ControlRotation")};
    pawn->call_function(L"K2_GetActorLocation", &anchor.position);
    const View steady = view_.steady({position, rotation}, anchor);
    position = steady.position;
    rotation = steady.rotation;
}

} // namespace coc
