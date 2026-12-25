#include "player.hpp"

#include "gamepad.hpp"
#include "objects.hpp"

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>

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
constexpr double kAnswers = 0.3; // seconds the game has to take what it was told
constexpr float kHeadRadius = 12; // units, of what looks for the ceiling
constexpr float kLooksUp = 200; // units over the feet where a ceiling matters

Vec3 location_of(Object* actor) {
    Vec3 location;
    actor->call_function(L"K2_GetActorLocation", &location);
    return location;
}

Vec3 flat(Vec3 v) { return {v.x, v.y, 0}; }
Quat turn_of(float yaw) { return quat_from_rotator({0, yaw, 0}); }

// From the middle of the character down to its feet. The game shrinks it to crouch.
float feet_below(Object* pawn) { return property<float>(property<Object*>(pawn, L"CapsuleComponent"), L"CapsuleHalfHeight"); }

int offset_of(const API::UStruct* type, const wchar_t* name) {
    const auto* const found = type ? type->find_property(name) : nullptr;
    return found ? found->get_offset() : -1;
}

// Anything else counts as a menu, where the character is left alone.
Play play_in(const GameScreen& screen) {
    if (screen.now() == Screen::sequence) return Play::held;
    if (screen.now() != Screen::game) return Play::other;
    return screen.using_object() ? Play::held : Play::free;
}

double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

} // namespace

Tracking Player::tracking() const { return room_.tracking(units_per_meter_); }

void Player::recentre() {
    const Pose head = headset();
    const Tracking old = tracking();
    const Tracking fresh = recentred(head, old);
    // Behind the panel of a menu is what the character sees, which must not turn.
    const bool behind_panel = room_.panel_open() && play_ == Play::other && sees_through(API::get()->get_local_pawn(0), API::get()->get_player_controller(0));
    body_.recentre(behind_panel ? Play::held : play_, heading(room_from_headset(head, old).rotation));
    room_.set_offset(fresh.offset);
    room_.set_origin(fresh.origin);
    height_set_ = recentred_ = true;
    facing_ = 0;
    API::get()->log_info("[coc2018vr] body: recentred");
}

// Puts the room around the player, wherever they are in it, without turning it.
void Player::settle(bool height) {
    const Pose head = headset();
    Tracking room = tracking();
    room.origin = room.origin + origin_shift(flat(neck_of(room_from_headset(head, room), room.units_per_meter)) * -1.0f, room);
    if (height) room.origin.y = head.position.y;
    room_.set_origin(room.origin);
    settled_ = true;
    height_set_ = height_set_ || height;
}

Player::Sweep Player::sweep(Object* pawn, Vec3 wanted) {
    static auto* const function = pawn->get_class()->find_function(L"K2_AddActorWorldOffset");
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
    // The game peeks around a corner with the camera alone, so that the character
    // stays behind it. Going under the eyes would show it.
    const Vec3 leaned = lean_.offset(camera_, property<Rotator>(API::get()->get_player_controller(0), L"ControlRotation").yaw, property<float>(pawn, L"LeanWeight") != 0);
    const Vec3 neck = flat(camera_ - leaned + rotate(world, neck_of(head, room.units_per_meter)));
    // The first time in the game the player is already standing.
    if (!height_set_ || length(neck) > kLost) return settle(!height_set_);

    const bool walks = property<std::uint8_t>(property<Object*>(pawn, L"CharacterMovement"), L"MovementMode") == kWalking && !ask(pawn, L"IsMoveLocked");
    const Vec3 moved = walks && length(neck) > kStill ? flat(push(pawn, neck)) : Vec3{};
    // Where the character cannot walk, as in a hiding place, the game may put the
    // eyes away from the body. Pulling them back would put them in the furniture.
    reach_from_ = walks ? leaned : flat(camera_);
    // The view moves with the character, so the head has to move back in the
    // room by as much. What a wall kept from it is lost beyond the reach.
    const Vec3 back = moved + beyond_reach(camera_ - reach_from_ + rotate(world, head.position) - moved);
    if (length(back) > 0) room_.set_origin(room.origin + origin_shift(rotate(inverse(world), back * -1.0f), room));
}

// Until the player has the character again, after coming out.
bool Player::hides(Object* pawn) {
    const bool hidden = ask(pawn, L"IsInHideout");
    if (hidden != hidden_) API::get()->log_info("[coc2018vr] body: %s", hidden ? "goes into a hiding place" : "is out of the hiding place");
    return std::exchange(hidden_, hidden) || hidden;
}

// Tells the game to crouch or to stand up. It is the game that keeps the
// character down while there is no room over it, and that crouches at the button.
void Player::crouch(Object* pawn) {
    Object* const movement = property<Object*>(pawn, L"CharacterMovement");
    static auto* const tell = movement->get_class()->find_function(L"SetDesiredCrouch");
    static const int value = offset_of(tell, L"bValue"), immediate = offset_of(tell, L"bImmediate");
    static const bool known = value >= 0 && immediate >= 0 && movement->get_class()->find_property(L"bWantsToCrouch") && pawn->get_class()->find_property(L"bIsCrouched");
    if (!known) {
        if (!crouch_missing_) API::get()->log_warn("[coc2018vr] crouch: the character cannot be told to crouch, only the button does it");
        crouch_missing_ = true;
        return;
    }
    // Until the game takes what it was told, it still has the old answer, which
    // would look like the button.
    const bool asked = movement->get_bool_property(L"bWantsToCrouch");
    const double time = now();
    if (asked != crouch_told_ && time < crouch_waits_) return;
    crouch_waits_ = 0;
    const float lowered = tracking().origin.y - headset().position.y;
    const bool wanted = crouch_.update(lowered, height_set_ ? settings_.crouch_depth / 100 : 0, asked, crouch_pressed_.exchange(false));
    if (wanted == asked) {
        crouch_told_ = wanted;
        return;
    }
    std::vector<std::byte> values(tell->get_properties_size() + sizeof(void*));
    values[value] = std::byte{wanted};
    values[immediate] = std::byte{0};
    movement->process_event(tell, values.data());
    // Some places do not let the character crouch. There it is told again, quietly.
    if (wanted != crouch_told_) API::get()->log_info("[coc2018vr] crouch: %s, the head is %.0f cm lower", wanted ? "down" : "up", lowered * 100);
    crouch_told_ = wanted;
    crouch_waits_ = time + kAnswers;
}

// Over the feet, what the head of a character that crouches would hit first.
float Player::ceiling_over(Object* pawn, float feet) {
    static auto* const library = API::get()->find_uobject<API::UClass>(L"Class /Script/Engine.KismetSystemLibrary");
    static auto* const function = library ? library->find_function(L"SphereTraceSingle") : nullptr;
    static const int world = offset_of(function, L"WorldContextObject"), start = offset_of(function, L"Start"), end = offset_of(function, L"End");
    static const int radius = offset_of(function, L"Radius"), self = offset_of(function, L"bIgnoreSelf"), hit = offset_of(function, L"OutHit"), answer = offset_of(function, L"ReturnValue");
    static const int place = hit < 0 ? -1 : offset_of(static_cast<API::FStructProperty*>(function->find_property(L"OutHit"))->get_struct(), L"Location");
    if (world < 0 || start < 0 || end < 0 || radius < 0 || self < 0 || place < 0 || answer < 0) return Crouch::kNoCeiling;

    const Vec3 middle = location_of(pawn);
    const Vec3 from = middle + flat(camera_);
    const Vec3 to = from + Vec3{0, 0, kLooksUp - feet};
    // The channel is the first one, of what blocks the view.
    std::vector<std::byte> values(function->get_properties_size() + sizeof(void*));
    std::memcpy(values.data() + world, &pawn, sizeof(pawn));
    std::memcpy(values.data() + start, &from, sizeof(from));
    std::memcpy(values.data() + end, &to, sizeof(to));
    std::memcpy(values.data() + radius, &kHeadRadius, sizeof(kHeadRadius));
    values[self] = std::byte{1};
    library->get_class_default_object()->process_event(function, values.data());
    if (values[answer] == std::byte{0}) return Crouch::kNoCeiling;
    Vec3 stopped;
    std::memcpy(&stopped, values.data() + hit + place, sizeof(stopped));
    return stopped.z + kHeadRadius - middle.z + feet;
}

void Player::follow_crouch(Object* pawn, float seconds) {
    const float feet = feet_below(pawn);
    const bool crouched = pawn->get_bool_property(L"bIsCrouched");
    if (!crouch_started_) crouch_.start(crouched);
    crouch_started_ = true;
    if (hidden_) return crouch_.rest(seconds);
    crouch_.tick(crouched, camera_.z + feet, crouched ? ceiling_over(pawn, feet) : Crouch::kNoCeiling, units_per_meter_, seconds);
}

// The room turned around its centre, and the player may be away from it.
void Player::turn_about_eyes(float yaw, float turn, float body_turn) {
    const Tracking room = tracking();
    const Vec3 head = room_from_headset(headset(), room).position;
    const Vec3 old_camera = camera_;
    camera_ = rotate(turn_of(body_turn), camera_);
    room_.set_origin(room.origin + origin_shift(turned_about_the_eyes(head, old_camera, camera_, yaw, turn) - head, room));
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
    if (!hidden_) crouch(pawn);
    return walking || turn != 0;
}

void Player::tick(const Settings& settings, const GameScreen& screen, Show show, float seconds) {
    recentred_ = false;
    show_ = show;
    const auto shown = screen.stable();
    const bool cut = shown == Screen::dialogue || shown == Screen::scene || shown == Screen::video;
    if (cut && !cut_) {
        body_.keep_view();
        facing_ = heading(room_from_headset(headset(), tracking()).rotation);
    }
    cut_ = cut;
    const bool moving = move(settings, screen, seconds);
    vignette_ = fade_.update(settings.vignette && moving, seconds);
}

bool Player::move(const Settings& settings, const GameScreen& screen, float seconds) {
    settings_ = settings;
    if (!settings.follow_head) body_.stop();

    Object* const pawn = API::get()->get_local_pawn(0);
    Object* const controller = API::get()->get_player_controller(0);
    const bool ours = screen.own_view();
    if (ours && pawn != pawn_) {
        pawn_ = pawn;
        body_.stop();
        steady_.reset();
        crouch_started_ = crouch_told_ = false;
        crouch_waits_ = 0;
    }
    play_ = ours ? play_in(screen) : Play::other;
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
        if (length(place - place_) > kLost) {
            body_.rest();
            body_.let_go();
        }
        place_ = place;
        // The character turns around to look out, and again to leave. The player
        // does that alone.
        if (hides(pawn) && play_ != Play::free) body_.keep_view();
        follow_crouch(pawn, seconds);
    }
    if (play_ == Play::free) return walk_and_turn(pawn, controller, seconds);
    body_.rest();
    return false;
}

void Player::move_camera(Vec3& position, Rotator& rotation, float units_per_meter) {
    // Flat on the panel, the image is the one of the game, whole.
    const bool flat_image = show_ == Show::flat;
    // Around the player, what the camera of the scene faces is put where the head
    // was facing, level, and only the head moves it from there.
    if (flat_image || (cut_ && show_ == Show::world && settings_.follow_head)) {
        steady_.reset();
        body_.leave();
        if (!flat_image) rotation = {0, shortest(rotation.yaw - facing_), 0};
        return;
    }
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
    if (crouch_started_) position.z += crouch_.lift({camera_.z + feet_below(pawn), head.position.z});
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

void Player::see_buttons(std::uint32_t result, std::uint32_t index, const XINPUT_STATE& state) {
    if (index != VR::get_lowest_xinput_index() || result != ERROR_SUCCESS) return;
    const bool down = state.Gamepad.wButtons & kPadB;
    if (down && !crouch_down_) crouch_pressed_ = true;
    crouch_down_ = down;
}

} // namespace coc
