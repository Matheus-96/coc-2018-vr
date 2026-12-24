#include "player.hpp"

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

namespace coc {
namespace {

using uevr::API;
using VR = API::VR;
using Object = API::UObject;

constexpr float kStill = 0.2f; // units that are not worth moving the character
constexpr float kLost = 100.0f; // units in one frame that neither the player nor the character walks
constexpr float kSettled = 0.15f; // seconds until the state is trusted
constexpr int kTicksBetweenScales = 72; // UEVR looks for it by name
constexpr std::uint8_t kWalking = 1; // EMovementMode

template <typename T> T property(const Object* object, const wchar_t* name) {
    const T* const value = object ? object->get_property_data<T>(name) : nullptr;
    return value ? *value : T{};
}

bool ask(Object* object, const wchar_t* name) {
    bool answer = false;
    object->call_function(name, &answer);
    return answer;
}

Vec3 location_of(Object* actor) {
    Vec3 location;
    actor->call_function(L"K2_GetActorLocation", &location);
    return location;
}

Vec3 flat(Vec3 v) { return {v.x, v.y, 0}; }
Quat turn_of(float yaw) { return quat_from_rotator({0, yaw, 0}); }

Pose headset() {
    const auto pose = VR::get_pose(VR::get_hmd_index());
    return {{pose.position.x, pose.position.y, pose.position.z}, {pose.rotation.x, pose.rotation.y, pose.rotation.z, pose.rotation.w}};
}

void set_origin(Vec3 origin) { VR::set_standing_origin({origin.x, origin.y, origin.z}); }

// In a scene the camera is another object. The first field of ViewTarget is its target.
bool sees_through(const Object* pawn, const Object* controller) {
    return pawn && controller && property<Object*>(property<Object*>(controller, L"PlayerCameraManager"), L"ViewTarget") == pawn;
}

double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

} // namespace

Tracking Player::tracking() const {
    const auto origin = VR::get_standing_origin();
    const auto offset = VR::get_rotation_offset();
    return {{origin.x, origin.y, origin.z}, {offset.x, offset.y, offset.z, offset.w}, units_per_meter_};
}

// Unknown states count as a menu, where the character is left alone.
Play Player::find_play(Object* pawn) {
    struct {
        Object** data;
        int count, capacity;
    } stack{};
    const Object* const game = property<Object*>(API::get()->get_engine(), L"GameInstance");
    stack = property<decltype(stack)>(property<Object*>(game, L"StateManager"), L"StateStack");
    if (!stack.data || stack.count <= 0) {
        if (!state_missing_) API::get()->log_warn("[coc2018vr] body: the state of the game was not found");
        state_missing_ = true;
        return Play::other;
    }
    static const API::FName in_game(L"CyaStateInGame");
    const Object* const state = stack.data[stack.count - 1];
    if (!state || state->get_class()->get_fname()->comparison_index != in_game.comparison_index) return Play::other;
    if (ask(pawn, L"IsInputLocked")) return Play::held;
    // Opening a door locks nothing. A hiding place is in use while the player
    // is in it, and looks around.
    const bool using_object = property<Object*>(property<Object*>(pawn, L"InteractiveObjectComponent"), L"InteractiveObject") != nullptr;
    return using_object && !ask(pawn, L"IsInHideout") ? Play::held : Play::free;
}

void Player::recentre() {
    const Pose head = headset();
    const Tracking old = tracking();
    const Tracking fresh = recentred(head, old);
    body_.recentre(play_, heading(room_from_headset(head, old).rotation));
    VR::set_rotation_offset(UEVR_Quaternionf{fresh.offset.w, fresh.offset.x, fresh.offset.y, fresh.offset.z});
    set_origin(fresh.origin);
    height_set_ = true;
    API::get()->log_info("[coc2018vr] body: recentred");
}

// Puts the room around the player, wherever they are in it, without turning it.
void Player::settle(bool height) {
    const Pose head = headset();
    Tracking room = tracking();
    room.origin = room.origin + origin_shift(flat(neck_of(room_from_headset(head, room), room.units_per_meter)) * -1.0f, room);
    if (height) room.origin.y = head.position.y;
    set_origin(room.origin);
    settled_ = true;
    height_set_ = height_set_ || height;
}

Player::Sweep Player::sweep(Object* pawn, Vec3 wanted) {
    static auto* const function = pawn->get_class()->find_function(L"K2_AddActorWorldOffset");
    static const auto offset_of = [](const API::UStruct* type, const wchar_t* name) {
        const auto* const found = type ? type->find_property(name) : nullptr;
        return found ? found->get_offset() : -1;
    };
    static const int delta = offset_of(function, L"DeltaLocation"), swept = offset_of(function, L"bSweep"), hit = offset_of(function, L"SweepHitResult");
    static const int normal = hit < 0 ? -1 : offset_of(static_cast<API::FStructProperty*>(function->find_property(L"SweepHitResult"))->get_struct(), L"Normal");
    if (delta < 0 || swept < 0 || normal < 0) {
        if (!sweep_missing_) API::get()->log_warn("[coc2018vr] body: the character cannot be moved, steps in the room are off");
        sweep_missing_ = true;
        return {};
    }
    std::vector<std::byte> values(function->get_properties_size() + sizeof(void*));
    std::memcpy(values.data() + delta, &wanted, sizeof(wanted));
    values[swept] = std::byte{1};
    const Vec3 before = location_of(pawn);
    pawn->process_event(function, values.data());
    Sweep result{location_of(pawn) - before, {}};
    std::memcpy(&result.normal, values.data() + hit + normal, sizeof(result.normal));
    return result;
}

// Moves the character as far as the walls let it, and returns how far.
Vec3 Player::push(Object* pawn, Vec3 wanted) {
    const Sweep ahead = sweep(pawn, wanted);
    const Vec3 left = wanted - ahead.moved;
    if (length(left) < kStill || length(ahead.normal) < 0.5f) return ahead.moved;
    return ahead.moved + sweep(pawn, slide(left, ahead.normal)).moved;
}

void Player::step_under_head(Object* pawn) {
    const Tracking room = tracking();
    const Pose head = room_from_headset(headset(), room);
    const Quat world = turn_of(body_.room_yaw());
    const Vec3 neck = flat(camera_ + rotate(world, neck_of(head, room.units_per_meter)));
    // The first time in the game the player is already standing.
    if (!height_set_ || length(neck) > kLost) return settle(!height_set_);

    const bool walks = property<std::uint8_t>(property<Object*>(pawn, L"CharacterMovement"), L"MovementMode") == kWalking && !ask(pawn, L"IsMoveLocked");
    const Vec3 moved = walks && length(neck) > kStill ? flat(push(pawn, neck)) : Vec3{};
    // Where the character cannot walk, as in a hiding place, the game may put the
    // eyes away from the body. Pulling them back would put them in the furniture.
    reach_from_ = walks ? Vec3{} : flat(camera_);
    // The view moves with the character, so the head has to move back in the
    // room by as much. What a wall kept from it is lost beyond the reach.
    const Vec3 back = moved + beyond_reach(camera_ - reach_from_ + rotate(world, head.position) - moved);
    if (length(back) > 0) set_origin(room.origin + origin_shift(rotate(inverse(world), back * -1.0f), room));
}

// The room turned around its centre, and the player may be away from it.
void Player::turn_about_eyes(float yaw, float turn, float body_turn) {
    const Tracking room = tracking();
    const Vec3 head = room_from_headset(headset(), room).position;
    const Vec3 old_camera = camera_;
    camera_ = rotate(turn_of(body_turn), camera_);
    set_origin(room.origin + origin_shift(turned_about_the_eyes(head, old_camera, camera_, yaw, turn) - head, room));
}

// Only while the player moves the character.
bool Player::walk_and_turn(Object* pawn, Object* controller, float seconds) {
    Vec3 walk;
    pawn->call_function(L"GetLastMovementInputVector", &walk);
    const bool walking = length(walk) > 0;
    const bool looking = !ask(pawn, L"IsLookLocked");
    if (!body_.started()) return walking || (looking && std::fabs(stick_) > kStickCentre);

    turns_ = looking;
    float turn = 0;
    if (looking) {
        turn = turning_.update(stick_, settings_, seconds);
        const float yaw = body_.room_yaw();
        const Quat head = room_from_headset(headset(), tracking()).rotation;
        const Rotator control = property<Rotator>(controller, L"ControlRotation");
        Rotator wanted = body_.follow(control, head, turn, walking, seconds);
        controller->call_function(L"SetControlRotation", &wanted);
        if (turn != 0) turn_about_eyes(yaw, shortest(body_.room_yaw() - yaw), shortest(wanted.yaw - control.yaw));
    } else {
        turning_.wait();
        body_.rest();
    }
    step_under_head(pawn);
    return walking || turn != 0;
}

void Player::tick(const Settings& settings, float seconds) {
    const bool moving = move(settings, seconds);
    vignette_ = fade_.update(settings.vignette && moving, seconds);
}

bool Player::move(const Settings& settings, float seconds) {
    settings_ = settings;
    if (!settings.follow_head) body_.stop();

    Object* const pawn = API::get()->get_local_pawn(0);
    Object* const controller = API::get()->get_player_controller(0);
    const bool ours = sees_through(pawn, controller);
    if (ours && pawn != pawn_) {
        pawn_ = pawn;
        body_.stop();
        steady_.reset();
    }
    play_ = ours ? find_play(pawn) : Play::other;
    // The game looks free for some frames between a video and what follows it.
    free_for_ = play_ == Play::free ? free_for_ + seconds : 0;
    if (play_ == Play::free && free_for_ < kSettled) play_ = Play::held;
    if (recentre_.exchange(false)) recentre();
    if (play_ != Play::free || !body_.started()) {
        turns_ = false;
        turning_.wait();
    }
    if (!ours) return false;
    if (ticks_++ % kTicksBetweenScales == 0) {
        const std::string scale = VR::get_mod_value<std::string>("VR_WorldScale");
        const float value = std::strtof(scale.c_str(), nullptr);
        scale_ = value > 0 ? value : 1;
    }
    if (body_.started()) {
        if (!settled_) settle(false);
        // Taken somewhere else, it may have to look somewhere else.
        const Vec3 place = location_of(pawn);
        if (length(place - place_) > kLost) body_.rest();
        place_ = place;
    }
    if (play_ == Play::free) return walk_and_turn(pawn, controller, seconds);
    body_.rest();
    return false;
}

void Player::move_camera(Vec3& position, Rotator& rotation, float units_per_meter) {
    Object* const pawn = API::get()->get_local_pawn(0);
    Object* const controller = API::get()->get_player_controller(0);
    if (!sees_through(pawn, controller) || pawn != pawn_) {
        steady_.reset();
        body_.leave();
        return;
    }
    const View anchor{location_of(pawn), property<Rotator>(controller, L"ControlRotation")};
    const View game{position, rotation};
    const View steady = steady_.steady(game, anchor);
    const View seen = settings_.camera_shake ? game : steady;
    position = seen.position;
    rotation = seen.rotation;
    if (!settings_.follow_head) return;

    camera_ = steady.position - anchor.position;
    units_per_meter_ = units_per_meter * scale_;
    const Pose head = room_from_headset(headset(), tracking());
    if (!body_.started()) {
        body_.start(steady.rotation.yaw, anchor.rotation, heading(head.rotation));
        settled_ = false;
        API::get()->log_info("[coc2018vr] body: a character follows the head");
    }
    rotation = {0, body_.view_yaw(play_, steady.rotation.yaw), 0};
    if (play_ != Play::free) return;
    position = position - beyond_reach(position - anchor.position - reach_from_ + rotate(turn_of(rotation.yaw), head.position));
    // The shakes, that the player asked to keep.
    if (settings_.camera_shake) {
        rotation = {game.rotation.pitch - anchor.rotation.pitch, rotation.yaw + game.rotation.yaw - anchor.rotation.yaw, game.rotation.roll};
    }
}

void Player::read_gamepad(std::uint32_t result, std::uint32_t index, XINPUT_STATE& state) {
    if (index != VR::get_lowest_xinput_index()) return;
    // The menu of UEVR keeps the controllers for itself.
    const bool ours = result == ERROR_SUCCESS && !API::get()->param()->functions->is_drawing_ui();
    stick_ = ours ? static_cast<float>(state.Gamepad.sThumbRX) / 32767 : 0.0f;
    if (!ours) {
        menu_ = {};
        return;
    }
    if (turns_) state.Gamepad.sThumbRX = 0;
    static const auto touch_button = VR::get_action_handle("/actions/default/in/SystemButton");
    const bool touch = VR::is_action_active_any_joystick(touch_button);
    WORD& buttons = state.Gamepad.wButtons;
    const auto out = menu_.update(touch, buttons & XINPUT_GAMEPAD_START, now());
    buttons &= ~XINPUT_GAMEPAD_START;
    if (touch) buttons &= ~XINPUT_GAMEPAD_BACK;
    if (out.start) buttons |= XINPUT_GAMEPAD_START;
    if (out.back) buttons |= XINPUT_GAMEPAD_BACK;
    if (out.recentre) recentre_ = true;
}

} // namespace coc
