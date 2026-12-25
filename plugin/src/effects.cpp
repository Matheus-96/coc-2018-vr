#include "effects.hpp"

#include <cstddef>
#include <string>

namespace coc {
namespace {

using uevr::API;
using Object = API::UObject;

// Looking for a variable goes through thousands of names.
constexpr int kTicksBetweenSearches = 60;
constexpr std::int32_t kGone = 1 << 28 | 1 << 29; // unreachable or pending kill

struct ArrayHeader {
    void* data;
    int count, capacity;
};

// WeightedBlendable of Unreal: a material drawn over the image, and how much.
struct Blendable {
    float weight;
    Object* material;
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

// Fear tints the image, covers it with smoke and blacks it out, with the materials
// of a sheet that the game adds while it lasts. Not through their weights: less of
// them lets in what their base draws, a white smoke. See docs/perfil.md.
void Effects::soften_fear(float part) {
    Object* const manager = property<Object*>(camera_manager(), L"PostProcessManager");
    const auto entries = property<ArrayHeader>(manager, L"Entries");
    bool present = false;
    if (entries.data && entries.count > 0) {
        static const int kind = API::FName(L"PP_Sanity_C").comparison_index;
        const auto* const list = static_cast<const API::FArrayProperty*>(manager->get_class()->find_property(L"Entries"));
        const auto* const entry = static_cast<const API::FStructProperty*>(list->get_inner())->get_struct();
        const auto* const place = entry->find_property(L"PostProcessSheet");
        for (int i = 0; place && i < entries.count; ++i) {
            const auto* const address = static_cast<const std::byte*>(entries.data) + i * entry->get_struct_size() + place->get_offset();
            Object* const sheet = *reinterpret_cast<Object* const*>(address);
            if (!sheet || sheet->get_class()->get_fname()->comparison_index != kind) continue;
            present = true;
            soften_sheet(sheet, part);
        }
    }
    const auto find_phobias = [] { return API::get()->find_uobject<Object>(L"MaterialParameterCollection /Game/Game/PostProcess/Psychosys/MPC_Psychosis.MPC_Psychosis"); };
    if (!present) {
        // These values outlive the sheet. Left smaller, they would be the whole of
        // the next fear.
        if (fear_ && phobia_values_ && (phobia_values_ = find_phobias())) soften_phobias(1);
        materials_.clear();
        phobias_ = {};
        phobia_values_ = nullptr;
        fear_ = false;
        return;
    }
    if (!fear_) {
        fear_ = true;
        phobia_values_ = find_phobias();
        API::get()->log_info("[coc2018vr] effects: fear at %.0f%%%s", part * 100, phobia_values_ ? "" : ", without the phobias");
    }
    if (phobia_values_) soften_phobias(part);
}

void Effects::soften_sheet(Object* sheet, float part) {
    const auto* const settings = static_cast<const API::FStructProperty*>(sheet->get_class()->find_property(L"Settings"));
    const auto* const place = settings ? settings->get_struct()->find_property(L"WeightedBlendables") : nullptr;
    if (!place) return;
    const auto& materials = *reinterpret_cast<const ArrayHeader*>(reinterpret_cast<const std::byte*>(sheet) + settings->get_offset() + place->get_offset());
    static auto* const type = API::get()->find_uobject<API::UClass>(L"Class /Script/Engine.MaterialInstanceDynamic");
    static const std::array<API::FName, 2> names{API::FName(L"FADE"), API::FName(L"PANIC")};
    for (int i = 0; materials.data && type && i < materials.count; ++i) {
        Object* const material = static_cast<const Blendable*>(materials.data)[i].material;
        if (!material || !material->is_a(type)) continue;
        for (std::size_t name = 0; name < names.size(); ++name) {
            struct {
                API::FName name;
                float value;
            } call{names[name], 0};
            material->call_function(L"K2_GetScalarParameterValue", &call);
            const float wanted = materials_[material][name].of(call.value, part);
            if (wanted == call.value) continue;
            call.value = wanted;
            material->call_function(L"SetScalarParameterValue", &call);
        }
    }
}

void Effects::soften_phobias(float part) {
    static auto* const type = API::get()->find_uobject<API::UClass>(L"Class /Script/Engine.KismetMaterialLibrary");
    Object* const library = type ? type->get_class_default_object() : nullptr;
    static const std::array<API::FName, 3> names{API::FName(L"Claustrophobia"), API::FName(L"Scotophobia"), API::FName(L"Thanatophobia")};
    for (std::size_t i = 0; library && i < names.size(); ++i) {
        struct {
            Object* context;
            Object* values;
            API::FName name;
            float value;
        } call{API::get()->get_local_pawn(0), phobia_values_, names[i], 0};
        library->call_function(L"GetScalarParameterValue", &call);
        // The first bends the image around the middle of both eyes together, so
        // each one sees another. Less of it would not help.
        const float wanted = phobias_[i].of(call.value, i == 0 && part < 1 ? 0 : part);
        if (wanted == call.value) continue;
        call.value = wanted;
        library->call_function(L"SetScalarParameterValue", &call);
    }
}

// Losing some of the most sanity that the player can have is a flash and a
// distortion of a second. The game makes an actor for it, 0.2 s before.
void Effects::soften_loss(float part) {
    auto* const pawn = API::get()->get_local_pawn(0);
    Object* manager = nullptr;
    if (pawn) pawn->call_function(L"GetSanityManager", &manager);
    const float most = property<float>(manager, L"SanityMax");
    if (manager && most != most_sanity_) {
        most_sanity_ = most;
        loss_ = find_loss();
        flash_ = distortion_ = {};
        if (loss_.object) API::get()->log_info("[coc2018vr] effects: loss of sanity at %.0f%%", part * 100);
    }
    if (!loss_.object) return;
    const auto* const item = API::FUObjectArray::get()->get_item(loss_.index);
    if (!item || item->object != loss_.object || (item->flags & kGone)) {
        loss_ = {};
        return;
    }
    Object* const effect = property<Object*>(loss_.object, L"BP_SanMax");
    const auto soften = [&](const wchar_t* name, Share& share, float wanted) {
        Object* const component = property<Object*>(effect, name);
        if (auto* const weight = component ? component->get_property_data<float>(L"BlendWeight") : nullptr) *weight = share.of(*weight, wanted);
    };
    soften(L"PP_Ef", flash_, part);
    soften(L"PP_Mat", distortion_, part < 1 ? 0.0f : 1.0f); // also around the middle of both eyes
}

Effects::Loss Effects::find_loss() const {
    static const int kind = API::FName(L"Feedback_MaxSanityChange_C").comparison_index;
    const auto* const array = API::FUObjectArray::get();
    for (int i = 0, count = array->get_object_count(); i < count; ++i) {
        const auto* const item = array->get_item(i);
        if (!item || !item->object || (item->flags & kGone)) continue;
        // Its children only change what it says to do.
        for (const API::UStruct* type = item->object->get_class(); type; type = type->get_super_struct()) {
            if (type->get_fname()->comparison_index != kind) continue;
            if (item->object->get_class()->get_class_default_object() != item->object) return {reinterpret_cast<Object*>(item->object), i};
            break;
        }
    }
    return {};
}

void Effects::soften_sanity(const Settings& settings) {
    const float part = settings.sanity_effects / 100;
    soften_fear(part);
    soften_loss(part);
}

void Effects::tick(const Settings& settings) {
    for (Quality& quality : qualities_) set_quality(quality, quality.wanted && settings.*quality.wanted);
    set_shakes(settings.camera_shake);
    hide_menu_fog();
    ++ticks_;
}

} // namespace coc
