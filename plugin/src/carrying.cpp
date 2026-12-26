#include "carrying.hpp"

#include "joystick.hpp"
#include "objects.hpp"
#include "trace.hpp"

#include <algorithm>
#include <cstring>

namespace coc {
namespace {

using uevr::API;
using VR = API::VR;
using Object = API::UObject;

struct Array {
    void* data;
    int count, capacity;
};

constexpr float kPulse = 0.03f, kFrequency = 160, kStrength = 0.3f; // seconds, hertz, from 0 to 1
constexpr std::uint8_t kKeepRelative = 0, kKeepWorld = 1, kSnap = 2; // the rules to attach and detach
constexpr std::uint8_t kHidden = 1; // ECyaItemState

// What the mod knows about each kind of thing, by the name of its class.
struct Model {
    const wchar_t* name;
    Spot spot;
    Solid solid;
    Rotator on_body;
};
const Model kModels[] = {
    {L"Lighter", Spot::chest, {{0, 0, 0}, 2, {0, 1, 0}}, {}},
    {L"WeaponSheet", Spot::weapon, {{0, 0, 0}, 3, {0, 1, 0}}, {}},
    {L"Lamp", Spot::light, {{0, 0, -18}, 8, {0, 1, 0}}, {}},
    {L"Torch", Spot::light, {{0, 0, 0}, 3, {0, 1, 0}}, {}},
};

int index_of(const Object* object) { return *reinterpret_cast<const int*>(reinterpret_cast<const std::byte*>(object) + 0xC); }

bool exists(const Object* object, int index) {
    const auto* const item = API::FUObjectArray::get()->get_item(index);
    return item && item->object == object;
}

std::uint8_t state_of(Object* item) { return property<std::uint8_t>(item, L"CurrentState"); }

Object* root_of(Object* actor) { return property<Object*>(actor, L"RootComponent"); }

void show(Object* actor, bool visible) {
    if (actor->get_bool_property(L"bHidden") != visible) return;
    bool hidden = !visible;
    actor->call_function(L"SetActorHiddenInGame", &hidden);
}

void attach(Object* actor, Object* parent, const wchar_t* socket) {
    Object* const root = root_of(actor);
    if (!root || !parent) return;
    if (property<Object*>(root, L"AttachParent") == parent) {
        const auto* const now = root->get_property_data<API::FName>(L"AttachSocketName");
        if (now && now->to_string() == socket) return;
    }
    struct {
        Object* parent;
        API::FName socket;
        std::uint8_t location, rotation, scale;
        bool weld;
    } call{parent, API::FName{socket}, kSnap, kSnap, kKeepRelative, false};
    actor->call_function(L"K2_AttachToComponent", &call);
}

void detach(Object* actor) {
    Object* const root = root_of(actor);
    if (!root || !property<Object*>(root, L"AttachParent")) return;
    struct {
        std::uint8_t location, rotation, scale;
    } call{kKeepWorld, kKeepWorld, kKeepRelative};
    actor->call_function(L"K2_DetachFromActor", &call);
}

void move(Object* actor, const Pose& pose) {
    static auto* const function = actor->get_class()->find_function(L"K2_SetActorLocationAndRotation");
    static const int location = offset_of(function, L"NewLocation"), rotation = offset_of(function, L"NewRotation"), teleport = offset_of(function, L"bTeleport");
    if (location < 0 || rotation < 0 || teleport < 0) return;
    const Rotator turn = rotator_from_quat(pose.rotation);
    std::vector<std::byte> values(function->get_properties_size() + sizeof(void*));
    std::memcpy(values.data() + location, &pose.position, sizeof(pose.position));
    std::memcpy(values.data() + rotation, &turn, sizeof(turn));
    values[teleport] = std::byte{1};
    actor->process_event(function, values.data());
}

Pose pose_of(Object* actor) {
    Vec3 location;
    Rotator rotation;
    actor->call_function(L"K2_GetActorLocation", &location);
    actor->call_function(L"K2_GetActorRotation", &rotation);
    return {location, quat_from_rotator(rotation)};
}

std::string narrow(const std::wstring& text) {
    std::string result;
    for (const wchar_t c : text) result += c < 128 ? static_cast<char>(c) : '?';
    return result;
}

const wchar_t* socket_of(int side) { return side == kLeft ? L"Bip001-PropL" : L"Bip001-PropR"; }

const char* word_of(const Belonging& thing) {
    switch (thing.at) {
    case Belonging::At::hand: return thing.side == kLeft ? "in the left hand" : "in the right hand";
    case Belonging::At::floor: return "let go";
    default: return "on the body";
    }
}

} // namespace

// Only what is in the inventory, with the actor that the game already made for
// it. The map may have others of the same class that are not of the player.
bool Carrying::read_items(Object* inventory) {
    const Array list = property<Array>(inventory, L"Items");
    std::vector<Object*> sheets, actors;
    for (int i = 0; i < list.count && list.data; ++i) {
        sheets.push_back(static_cast<Object**>(list.data)[i]);
        actors.push_back(property<Object*>(sheets.back(), L"EquipItem"));
    }
    if (sheets == sheets_ && actors == actors_) return !items_.empty();
    sheets_ = sheets;
    actors_ = actors;

    const auto old = std::move(items_);
    items_.clear();
    std::vector<Belonging> all;
    for (std::size_t i = 0; i < sheets.size(); ++i) {
        if (!sheets[i] || !actors[i]) continue;
        const std::wstring name = sheets[i]->get_class()->get_fname()->to_string();
        const auto model = std::ranges::find_if(kModels, [&](const Model& each) { return name.find(each.name) != std::wstring::npos; });
        if (model == std::end(kModels)) continue;
        items_.push_back({sheets[i], actors[i], index_of(actors[i]), narrow(name), model->on_body});
        all.push_back({.id = actors[i], .spot = model->spot, .solid = model->solid});
        if (std::ranges::find(old, actors[i], &Item::actor) == old.end()) API::get()->log_info("[coc2018vr] objects: the character has %s", items_.back().name.c_str());
    }
    // What the game took back is not to stay where the mod left it.
    for (const Item& item : old) {
        if (std::ranges::find(actors, item.actor) == actors.end() && exists(item.actor, item.index)) show(item.actor, false);
    }
    things_.own(all);
    logged_.clear();
    return !items_.empty();
}

std::vector<Seen> Carrying::look(Object* inventory) const {
    std::vector<Seen> seen(items_.size());
    auto* const type = inventory->get_class();
    // A fixed array: one for each hand of the game, inside the inventory itself.
    static auto* const slots = static_cast<API::FStructProperty*>(type->find_property(L"Slots"));
    static auto* const slot = slots ? slots->get_struct() : nullptr;
    static const int first = offset_of(type, L"Slots"), sheet = offset_of(slot, L"ID"), hidden = offset_of(slot, L"Hidden"), size = slot ? slot->get_properties_size() : 0;
    static const bool known = first >= 0 && sheet >= 0 && hidden >= 0;
    static bool told = false;
    if (!known && !told) API::get()->log_warn("[coc2018vr] objects: what the game has in its hands was not found"), told = true;
    std::array<bool, 2> busy{};
    for (std::uint8_t i = 0; i < busy.size(); ++i) {
        struct {
            std::uint8_t slot;
            bool answer;
        } call{i, false};
        inventory->call_function(L"IsAnimating", &call);
        busy[i] = call.answer;
    }
    for (std::size_t i = 0; i < items_.size(); ++i) {
        for (int j = 0; j < static_cast<int>(busy.size()) && known; ++j) {
            const auto* const data = reinterpret_cast<const std::byte*>(inventory) + first + j * size;
            Object* there;
            std::memcpy(&there, data + sheet, sizeof(there));
            if (there == items_[i].sheet) seen[i].shown = data[hidden] == std::byte{0};
        }
        seen[i].busy = busy[things_.all()[i].spot == Spot::weapon ? 1 : 0];
        if (things_.all()[i].at == Belonging::At::hand) seen[i].pose = pose_of(items_[i].actor);
    }
    return seen;
}

void Carrying::place(const Belonging& thing, const Item& item, const Settings& settings, Object* pawn, bool playing, const std::optional<Torso>& torso) {
    switch (thing.at) {
    case Belonging::At::hand:
        show(item.actor, true);
        attach(item.actor, property<Object*>(pawn, L"FirstPersonMesh"), socket_of(thing.side));
        break;
    case Belonging::At::floor:
        detach(item.actor);
        move(item.actor, thing.fall.pose());
        show(item.actor, true);
        break;
    case Belonging::At::body:
        show(item.actor, playing && torso);
        if (!playing || !torso) break;
        // The character carries it, so that it does not lag behind when walking.
        attach(item.actor, property<Object*>(pawn, L"CapsuleComponent"), L"None");
        const Quat turn = torso->facing * quat_from_rotator(item.on_body);
        const Vec3 centre = place_of(thing.spot, *torso, main_side(settings.main_hand), settings.holster_height, thing.row);
        move(item.actor, {centre - rotate(turn, thing.solid.centre), turn});
        break;
    }
}

// As if the mod was never here.
void Carrying::give_back(PlayerHands& hands, Object* mesh) {
    for (std::size_t i = 0; i < items_.size(); ++i) {
        if (!exists(items_[i].actor, items_[i].index) || things_.all()[i].at == Belonging::At::hand) continue;
        // A light on the floor is, for the game, in the hand.
        if (state_of(items_[i].actor) != kHidden && mesh) {
            attach(items_[i].actor, mesh, socket_of(kLeft));
            continue;
        }
        show(items_[i].actor, false);
        detach(items_[i].actor);
    }
    items_.clear();
    sheets_.clear();
    actors_.clear();
    logged_.clear();
    things_.clear();
    for (const int side : {kLeft, kRight}) hands.set_borrowed(side, false);
}

void Carrying::tick(const Settings& settings, const GameScreen& screen, PlayerHands& hands, std::array<bool, 2> at_things, float seconds) {
    Object* const pawn = API::get()->get_local_pawn(0);
    Object* const controller = API::get()->get_player_controller(0);
    Object* inventory = nullptr;
    if (settings.physical_items && settings.hands && pawn && controller && property<Object*>(pawn, L"FirstPersonMesh")) pawn->call_function(L"GetInventory", &inventory);
    if (!inventory) {
        weapon_.reset();
        if (!items_.empty()) give_back(hands, property<Object*>(pawn, L"FirstPersonMesh"));
        return;
    }
    weapon_.reset();
    if (!read_items(inventory)) return;

    static const auto grip = VR::get_action_handle("/actions/default/in/Grip");
    Now now;
    now.playing = screen.own_view() && !screen.using_object() && screen.now() == Screen::game && screen.stable() == Screen::game && !API::get()->param()->functions->is_drawing_ui();
    now.seconds = screen.stable() == Screen::game ? seconds : 0;
    now.torso = hands.torso();
    now.main_side = main_side(settings.main_hand);
    now.height = settings.holster_height;
    for (const int side : {kLeft, kRight}) {
        if (const auto& hand = hands.place(side)) now.hands[side].palm = Pose{hand->palm, hand->rotation};
        now.hands[side].grip = VR::is_action_active(grip, joystick_of(settings.main_hand, side));
        now.hands[side].at_thing = settings.grip_uses && at_things[side];
    }
    const auto asked = things_.update(now, look(inventory), [pawn](Vec3 from, Vec3 to, float radius) { return trace_ball(pawn, from, to, radius); });

    logged_.resize(items_.size(), Belonging::At::body);
    std::array<bool, 2> borrowed{};
    for (std::size_t i = 0; i < items_.size(); ++i) {
        const Belonging& thing = things_.all()[i];
        const Item& item = items_[i];
        place(thing, item, settings, pawn, now.playing, now.torso);
        // Lights are of the left hand of the game, and weapons of the right one.
        if (thing.at == Belonging::At::hand && thing.side != (thing.spot == Spot::weapon ? kRight : kLeft)) borrowed[thing.side] = true;
        if (std::ranges::find(asked, thing.id) != asked.end()) {
            struct {
                Object* type;
            } call{item.sheet->get_class()};
            controller->call_function(L"Request_Item", &call);
        }
        if (now.playing && thing.spot == Spot::weapon && thing.at == Belonging::At::hand && state_of(item.actor) != kHidden) {
            weapon_ = Weapon{item.actor, item.sheet, inventory, thing.side};
        }
        if (thing.at != logged_[i]) API::get()->log_info("[coc2018vr] objects: %s is %s", item.name.c_str(), word_of(thing));
        logged_[i] = thing.at;
    }
    for (const int side : {kLeft, kRight}) {
        hands.set_borrowed(side, borrowed[side]);
        if (things_.arrived(side)) API::get()->param()->vr->trigger_haptic_vibration(0, kPulse, kFrequency, kStrength, joystick_of(settings.main_hand, side));
    }
}

} // namespace coc
