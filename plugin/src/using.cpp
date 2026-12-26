#include "using.hpp"

#include "joystick.hpp"
#include "objects.hpp"

#include <algorithm>
#include <ranges>
#include <string>

namespace coc {
namespace {

using uevr::API;
using VR = API::VR;
using Object = API::UObject;

constexpr float kPulse = 0.03f, kFrequency = 160, kStrength = 0.5f; // seconds, hertz, from 0 to 1

constexpr float kMargin = 10; // units, as the character may move in the frame

std::string name_of(const Object* object) {
    std::string result;
    if (object) {
        for (const wchar_t c : object->get_fname()->to_string()) result += c < 128 ? static_cast<char>(c) : '?';
    }
    return result;
}

Vec3 location_of(Object* actor) {
    Vec3 location;
    actor->call_function(L"K2_GetActorLocation", &location);
    return location;
}

Object* owner_of(Object* interaction) {
    Object* owner = nullptr;
    interaction->call_function(L"GetAttachParentActor", &owner);
    return owner;
}

// Negative if it has no shape.
float distance_to(Object* mesh, Vec3 point) {
    struct {
        Vec3 point, closest;
        API::FName bone;
        float distance;
    } call{point, {}, {}, -1};
    mesh->call_function(L"GetClosestPointOnCollision", &call);
    return call.distance;
}

} // namespace

const Using::Known& Using::know(Object* interaction) {
    const auto [place, fresh] = known_.try_emplace(interaction);
    Known& known = place->second;
    if (!fresh) return known;
    switch (property<std::uint8_t>(interaction, L"Interaction")) {
    case 0: known.button = kPadA; break;
    case 1: known.button = kPadX; break;
    default: break; // not seen: left to the buttons
    }
    Object* const owner = owner_of(interaction);
    if (!owner) return known;
    known.document = is_document(name_of(property<Object*>(owner, L"ItemClass")));
    static auto* const mesh = API::get()->find_uobject<API::UClass>(L"Class /Script/Engine.MeshComponent");
    if (!mesh) return known;
    struct {
        API::UClass* type;
        Array result;
    } call{mesh, {}};
    owner->call_function(L"GetComponentsByClass", &call);
    if (call.result.data) {
        known.meshes.assign(call.result.data, call.result.data + call.result.count);
        API::FMalloc::get()->free(call.result.data); // the list is ours
    }
    return known;
}

// The game chooses what the eyes are on, in every frame. Its button then uses
// what is in this list.
void Using::focus(Object* manager, Object* interaction) {
    auto* const list = manager->get_property_data<Array>(L"Focus");
    if (!list) return;
    if (list->capacity < 1) {
        auto* const data = static_cast<Object**>(API::FMalloc::get()->malloc(4 * sizeof(Object*)));
        if (!data) return;
        *list = {data, 0, 4};
    }
    list->data[0] = interaction;
    list->count = 1;
}

// The game refuses what the eyes are not on, or are too far from, even with the
// hand on it: a low drawer, for who stands and looks ahead.
void Using::widen(Object* interaction, const wchar_t* limit, float needed) {
    auto* const value = interaction->get_property_data<float>(limit);
    if (!value || needed <= *value) return;
    widened_.push_back({interaction, limit, *value});
    *value = needed;
}

void Using::after_tick() {
    if (widened_.empty()) return;
    // Something that was picked up may be gone: only what is still listed is safe.
    const Array list = property<Array>(property<Object*>(API::get()->get_player_controller(0), L"InteractionManager"), L"Interactions");
    for (const Widened& each : std::ranges::reverse_view(widened_)) {
        if (!list.data || std::find(list.data, list.data + list.count, each.interaction) == list.data + list.count) continue;
        if (auto* const value = each.interaction->get_property_data<float>(each.limit)) *value = each.value;
    }
    widened_.clear();
}

void Using::tick(const Settings& settings, const GameScreen& screen, const PlayerHands& hands, const Carrying& carrying) {
    Object* const manager = property<Object*>(API::get()->get_player_controller(0), L"InteractionManager");
    const bool allowed = settings.grip_uses && manager && screen.own_view() && !screen.using_object() && screen.now() == Screen::game && screen.stable() == Screen::game &&
                         !API::get()->param()->functions->is_drawing_ui();
    // Inside a hiding place the only thing to use is its door, which the game
    // lists as a button of the screen, whatever the eyes are on.
    auto* const pawn = API::get()->get_local_pawn(0);
    const bool hidden = allowed && pawn && ask(pawn, L"IsInHideout");
    const Array reachable = allowed ? property<Array>(manager, hidden ? L"FooterInteractions" : L"Interactions") : Array{};
    const std::vector<Object*> list(reachable.data, reachable.data + (reachable.data ? reachable.count : 0));
    std::erase_if(known_, [&](const auto& entry) { return std::ranges::find(list, entry.first) == list.end(); });

    Vec3 eyes;
    if (auto* const camera = allowed ? property<Object*>(API::get()->get_player_controller(0), L"PlayerCameraManager") : nullptr) camera->call_function(L"GetCameraLocation", &eyes);

    static const auto grip_action = VR::get_action_handle("/actions/default/in/Grip");
    WORD pressed = 0, taken = 0;
    for (const int side : {kLeft, kRight}) {
        const auto& hand = hands.place(side);
        std::vector<Thing> things;
        for (Object* const interaction : list) {
            if (!hand || !interaction) continue;
            const Known& known = know(interaction);
            if (!known.button) continue;
            const Vec3 place = location_of(interaction);
            Thing thing{interaction, length(place - hand->palm), angle_to(hand->from, hand->ahead, place), known.document};
            thing.in_range = hidden || length(place - eyes) <= property<float>(interaction, L"InteractRadius");
            // All of it is around the player there, and only the door is to open.
            for (Object* const mesh : hidden ? std::vector<Object*>{} : known.meshes) {
                const float distance = distance_to(mesh, hand->palm);
                if (distance >= 0) thing.distance = std::min(thing.distance, distance);
            }
            things.push_back(thing);
        }
        Reach& reach = reaches_[side];
        if (hand) reach.update(things);
        else reach.reset();
        if (reach.arrived()) {
            API::get()->param()->vr->trigger_haptic_vibration(0, kPulse, kFrequency, kStrength, joystick_of(settings.main_hand, side));
            API::get()->log_info("[coc2018vr] using: the %s hand is at %s", side == kLeft ? "left" : "right", name_of(owner_of(const_cast<Object*>(static_cast<const Object*>(reach.at())))).c_str());
        }

        Grip& grip = grips_[side];
        const bool held = grip.holds();
        grip.update(VR::is_action_active(grip_action, joystick_of(settings.main_hand, side)), reach.target(), allowed && !carrying.takes_grip(side));
        if (grip.missed()) {
            const auto closest = std::ranges::min_element(things, {}, &Thing::distance);
            if (closest != things.end()) API::get()->log_info("[coc2018vr] using: the %s grip is at nothing, the closest is %.0f units away and %.0f degrees aside", side == kLeft ? "left" : "right", closest->distance, closest->angle);
        }
        const auto used = std::ranges::find(list, grip.holds());
        if (grip.holds() && used != list.end()) {
            if (!hidden) {
                focus(manager, *used);
                widen(*used, L"InteractRadius", length(location_of(*used) - eyes) + kMargin);
                widen(*used, L"InteractionConeHalfAngle", 180);
            }
            pressed |= know(*used).button;
            if (!held) API::get()->log_info("[coc2018vr] using: the %s grip uses %s, %.0f units away", side == kLeft ? "left" : "right", name_of(owner_of(*used)).c_str(), length(location_of(*used) - hand.value_or(PlayerHands::Place{}).palm));
        }
        if (grip.taken() || carrying.takes_grip(side)) taken |= shoulder_of(settings.main_hand, side);
    }
    pressed_ = pressed;
    taken_ = taken;
}

void Using::read_gamepad(std::uint32_t result, std::uint32_t index, XINPUT_STATE& state) {
    if (result != ERROR_SUCCESS || index != VR::get_lowest_xinput_index()) return;
    state.Gamepad.wButtons = static_cast<WORD>((state.Gamepad.wButtons & ~taken_) | pressed_);
}

} // namespace coc
