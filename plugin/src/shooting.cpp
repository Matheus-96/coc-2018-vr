#include "shooting.hpp"

#include "joystick.hpp"
#include "objects.hpp"
#include "trace.hpp"

#include <algorithm>

namespace coc {
namespace {

using uevr::API;
using VR = API::VR;
using Object = API::UObject;

constexpr std::uint8_t kSlot = 1; // of the weapon, in the inventory
constexpr std::uint8_t kAlly = 0; // ECyaTeam. The game never fires at one
constexpr float kRange = 100; // metres
constexpr float kBetween = 0.25f; // seconds, from a shot into nothing to the next one
constexpr float kSearch = 0.5f; // seconds
constexpr int kSettled = 3; // frames, until the weapon is where the hand is drawn
constexpr float kKick = 0.12f, kKickFrequency = 70, kKickStrength = 1; // seconds, hertz, from 0 to 1
constexpr float kClick = 0.02f, kClickFrequency = 200, kClickStrength = 0.4f;

int index_of(const Object* object) { return *reinterpret_cast<const int*>(reinterpret_cast<const std::byte*>(object) + 0xC); }

bool exists(const Object* object, int index) {
    const auto* const item = API::FUObjectArray::get()->get_item(index);
    return item && item->object == object;
}

Vec3 place_of(Object* component) {
    Vec3 place;
    component->call_function(L"K2_GetComponentLocation", &place);
    return place;
}

// Asks the game for something of one slot of the inventory, or to fire or load it.
bool with_slot(Object* inventory, const wchar_t* what) {
    struct {
        std::uint8_t slot;
        bool answer;
    } call{kSlot, false};
    inventory->call_function(what, &call);
    return call.answer;
}

} // namespace

void Shooting::find_people(Object* pawn) {
    people_.clear();
    static auto* const type = API::get()->find_uobject<API::UClass>(L"Class /Script/Cya.CyaCharacter");
    static auto* const library = API::get()->find_uobject<API::UClass>(L"Class /Script/Engine.GameplayStatics");
    if (!type || !library) return;
    struct {
        Object* world;
        Object* type;
        Object** found;
        int count, capacity;
    } call{pawn, type, nullptr, 0, 0};
    library->get_class_default_object()->call_function(L"GetAllActorsOfClass", &call);
    for (int i = 0; i < call.count && call.found; ++i) {
        Object* const actor = call.found[i];
        if (actor && actor != pawn && property<Object*>(actor, L"GunTarget_Head") && property<Object*>(actor, L"CapsuleComponent")) people_.push_back({actor, index_of(actor)});
    }
    if (call.found) API::FMalloc::get()->free(call.found);
}

std::vector<Standing> Shooting::standing() {
    std::erase_if(people_, [](const Person& each) { return !exists(each.actor, each.index) || each.actor->get_bool_property(L"bHidden") || !ask(each.actor, L"IsAlive"); });
    std::vector<Standing> result;
    for (const Person& each : people_) {
        Object* const capsule = property<Object*>(each.actor, L"CapsuleComponent");
        result.push_back({place_of(capsule) - Vec3{0, 0, property<float>(capsule, L"CapsuleHalfHeight")}, place_of(property<Object*>(each.actor, L"GunTarget_Head"))});
    }
    return result;
}

std::optional<std::size_t> Shooting::person_of(Object* thing) const {
    Object* const owner = property<Object*>(thing, L"Owner");
    const auto found = std::ranges::find_if(people_, [&](const Person& each) { return each.actor == thing || (owner && each.actor == owner); });
    return found == people_.end() ? std::nullopt : std::optional<std::size_t>(found - people_.begin());
}

void Shooting::fire(const Carrying::Weapon& weapon, const Aimed& aimed, Vec3 from, Vec3 ahead, float reach, Object* wall) {
    const auto& api = API::get();
    Object* const gun = property<Object*>(api->get_local_pawn(0), L"GunComponent");
    static auto* const type = gun ? gun->get_class() : nullptr;
    static const int target = offset_of(type, L"GunTarget");
    int* const bullets = weapon.sheet->get_property_data<int>(L"Ammunition");
    if (!gun || target < 0 || !bullets) return;
    auto& chosen = *reinterpret_cast<Object**>(reinterpret_cast<std::byte*>(gun) + target);
    const bool fight = chosen != nullptr;
    const int before = *bullets;

    Object* const who = aimed.who ? people_[*aimed.who].actor : nullptr;
    if (who && property<std::uint8_t>(who, L"Team") != kAlly) {
        chosen = who;
        const bool fired = with_slot(weapon.inventory, L"Fire");
        api->log_info("[coc2018vr] shot: at %ls, %.0f units away%s, %d bullets left", who->get_fname()->to_string().c_str(), length(aimed.at - from), fired ? "" : ", and the game did not fire", *bullets);
        if (fired) return;
        chosen = nullptr;
    }
    // The game has no shot into nothing. It costs a bullet only in a fight, as one
    // that the game misses: outside of it, the player could go without any.
    bool missed = true;
    weapon.actor->call_function(L"OnDoFire", &missed);
    if (fight) --*bullets;
    if (!who) hit_thing(weapon.actor, api->get_local_pawn(0), from, from + ahead * reach);
    api->log_info("[coc2018vr] shot: at %s, %.0f units away, on %ls, %d bullets left of %d", who ? "an ally" : "nobody", length(aimed.at - from), wall ? wall->get_fname()->to_string().c_str() : L"nothing", *bullets, before);
}

void Shooting::tick(const Settings& settings, PlayerHands& hands, const Carrying& carrying, float seconds) {
    line_.reset();
    const auto& weapon = carrying.weapon();
    const auto place = weapon ? hands.place(weapon->side) : std::nullopt;
    Object* const barrel = weapon ? property<Object*>(weapon->actor, L"Fire") : nullptr;
    for (const int side : {kLeft, kRight}) hands.point_with(side, barrel && weapon->side == side ? held_[side] : std::nullopt);
    if (weapon && !barrel && !told_) API::get()->log_warn("[coc2018vr] shot: this weapon has no barrel, and fires as in the game"), told_ = true;
    armed_ = barrel != nullptr;
    hands.follow(barrel);
    if (!barrel || !place) {
        last_ = nullptr;
        return;
    }
    with_other_ = weapon->side != main_side(settings.main_hand);

    frames_ = last_ == weapon->actor && last_side_ == weapon->side ? frames_ + 1 : 0;
    last_ = weapon->actor;
    last_side_ = weapon->side;
    static const auto trigger = VR::get_action_handle("/actions/default/in/Trigger");
    const auto joystick = joystick_of(settings.main_hand, weapon->side);
    const bool pulled = VR::is_action_active(trigger, joystick), pressed = pulled && !pulled_;
    pulled_ = pulled;
    wait_ -= seconds;
    if (frames_ < kSettled || !hands.muzzle()) return;

    const Bone muzzle = *hands.muzzle();
    // Its animations move it in the hand, and the hand is not to answer to them.
    const bool ready = !with_slot(weapon->inventory, L"IsAnimating");
    if (ready) held_[weapon->side] = inverse(place->rotation) * muzzle.rotation;

    Object* const pawn = API::get()->get_local_pawn(0);
    const auto torso = hands.torso();
    const float units = torso ? torso->units_per_meter : kDefaultUnitsPerMeter, reach = kRange * units;
    if ((search_ -= seconds) <= 0) find_people(pawn), search_ = kSearch;
    const Vec3 ahead = rotate(muzzle.rotation, {1, 0, 0});
    const auto wall = trace_bullet(pawn, muzzle.position, muzzle.position + ahead * reach);
    Aimed aimed = aimed_at(muzzle.position, ahead, standing(), wall ? length(wall->at - muzzle.position) : reach, units);
    // An arm, or what is in it, can be away from the body, and still is of them.
    if (!aimed.who && wall && wall->actor) aimed.who = person_of(wall->actor);
    line_ = Line{muzzle.position, aimed.at};

    if (!pressed || !ready || wait_ > 0) return;
    const auto shake = [&](float time, float frequency, float strength) { API::get()->param()->vr->trigger_haptic_vibration(0, time, frequency, strength, joystick); };
    wait_ = kBetween;
    if (property<int>(weapon->sheet, L"Ammunition") > 0) {
        fire(*weapon, aimed, muzzle.position, ahead, reach, wall ? wall->actor : nullptr);
        shake(kKick, kKickFrequency, kKickStrength);
    } else {
        const bool loads = with_slot(weapon->inventory, L"Reload");
        if (!loads) weapon->actor->call_function(L"OnFireEmpty", nullptr);
        shake(kClick, kClickFrequency, kClickStrength);
        API::get()->log_info("[coc2018vr] shot: no bullets, %s", loads ? "and the game loads it" : "nor any to load");
    }
}

void Shooting::read_gamepad(std::uint32_t result, std::uint32_t index, XINPUT_STATE& state) const {
    if (!armed_ || result != ERROR_SUCCESS || index != VR::get_lowest_xinput_index() || API::get()->param()->functions->is_drawing_ui()) return;
    // UEVR gives the trigger of the main hand as the right one.
    state.Gamepad.bRightTrigger = 0;
    if (with_other_) state.Gamepad.bLeftTrigger = 0;
}

} // namespace coc
