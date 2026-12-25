#include "controls.hpp"

#include "joystick.hpp"

#include <uevr/API.hpp>

#include <cstring>

namespace coc {
namespace {

using uevr::API;
using VR = API::VR;

struct Actions {
    UEVR_ActionHandle a_left = VR::get_action_handle("/actions/default/in/AButtonLeft");
    UEVR_ActionHandle a_right = VR::get_action_handle("/actions/default/in/AButtonRight");
    UEVR_ActionHandle b_left = VR::get_action_handle("/actions/default/in/BButtonLeft");
    UEVR_ActionHandle b_right = VR::get_action_handle("/actions/default/in/BButtonRight");
    UEVR_ActionHandle trigger = VR::get_action_handle("/actions/default/in/Trigger");
};

const Actions& actions() {
    static const Actions actions;
    return actions;
}

bool down(UEVR_ActionHandle action) { return VR::is_action_active_any_joystick(action); }

bool trigger_of(bool left) {
    const Hand main = left ? Hand::left : Hand::right;
    return VR::is_action_active(actions().trigger, joystick_of(main, main_side(main)));
}

// -1, 0 or 1, so that the log does not follow a stick.
int side(SHORT value) { return value > 16000 ? 1 : value < -16000 ? -1 : 0; }

} // namespace

void Controls::point(const Settings& settings, const Room& room) {
    const bool left = settings.main_hand == Hand::left;
    const auto size = mouse_.size();
    const auto pose = VR::get_aim_pose(left ? VR::get_left_controller_index() : VR::get_right_controller_index());
    const Tracking& panel = room.panel_room();
    const Quat aim{pose.rotation.x, pose.rotation.y, pose.rotation.z, pose.rotation.w};
    const Vec3 from = rotate(panel.offset, Vec3{pose.position.x, pose.position.y, pose.position.z} - panel.origin);
    std::optional<Pixel> at;
    if (size) {
        const PanelShape shape{settings.panel_distance, settings.panel_height, settings.panel_curve,
                               static_cast<float>(size->x) / static_cast<float>(size->y)};
        if (const auto hit = hit_panel(shape, from, rotate(panel.offset * aim, {0, 0, -1}))) {
            at = Pixel{static_cast<int>(hit->u * static_cast<float>(size->x - 1)), static_cast<int>(hit->v * static_cast<float>(size->y - 1))};
        }
    }
    const auto out = pointer_.update(at, trigger_of(left) ? 1.0f : 0.0f, other_used_.exchange(false));
    if (out.move) mouse_.move(out.at);
    if (out.wake) mouse_.wake();
    if (out.press) {
        mouse_.press(true);
        API::get()->log_info("[coc2018vr] pointer: click at %d %d", out.at.x, out.at.y);
    }
    if (out.release) mouse_.press(false);
    pointing_ = at.has_value();
}

void Controls::tick(const Settings& settings, std::optional<Screen> screen, const Room& room) {
    left_handed_ = settings.main_hand == Hand::left;
    confirms_ = screen == Screen::loading;
    // The menu of UEVR keeps the controllers for itself.
    const bool works = screen && takes_pointer(*screen, settings.inspect_by_hand) && room.panel_open() && !API::get()->param()->functions->is_drawing_ui();
    if (works) return point(settings, room);
    pointing_ = false;
    pointer_.reset();
    mouse_.leave();
}

void Controls::read_gamepad(std::uint32_t result, std::uint32_t index, XINPUT_STATE& state) {
    if (result != ERROR_SUCCESS || index != VR::get_lowest_xinput_index() || API::get()->param()->functions->is_drawing_ui()) return;
    const bool left = left_handed_;
    const Actions& touch = actions();
    XINPUT_GAMEPAD& pad = state.Gamepad;
    pad.wButtons = relabel(pad.wButtons, faces_of(left ? Hand::left : Hand::right, {down(touch.a_left), down(touch.a_right)},
                                                  {down(touch.b_left), down(touch.b_right)}));
    // While the hand points, its trigger clicks. UEVR gives the one of the main
    // hand as the right one, whichever it is.
    const bool pulled = trigger_of(left);
    if (pointing_ && pulled) swallow_ = true;
    if (!pulled) swallow_ = false;
    if (swallow_) {
        pad.bRightTrigger = 0;
    } else if (confirms_ && pulled) { // the loading screen waits for a button
        pad.bRightTrigger = 0;
        pad.wButtons |= kPadA;
    }
    if (in_use(pad.wButtons, pad.bLeftTrigger, pad.bRightTrigger, {pad.sThumbLX, pad.sThumbLY, pad.sThumbRX, pad.sThumbRY})) other_used_ = true;

    if (!log_) return;
    XINPUT_GAMEPAD now = pad;
    now.sThumbLX = static_cast<SHORT>(side(pad.sThumbLX)), now.sThumbLY = static_cast<SHORT>(side(pad.sThumbLY));
    now.sThumbRX = static_cast<SHORT>(side(pad.sThumbRX)), now.sThumbRY = static_cast<SHORT>(side(pad.sThumbRY));
    now.bLeftTrigger = pad.bLeftTrigger > 127, now.bRightTrigger = pad.bRightTrigger > 127;
    if (std::memcmp(&now, &logged_, sizeof(now)) == 0) return;
    logged_ = now;
    API::get()->log_info("[coc2018vr] pad: buttons=%04x lt=%d rt=%d left=%d,%d right=%d,%d", now.wButtons, now.bLeftTrigger, now.bRightTrigger,
                         now.sThumbLX, now.sThumbLY, now.sThumbRX, now.sThumbRY);
}

} // namespace coc
