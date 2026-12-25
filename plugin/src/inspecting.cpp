#include "inspecting.hpp"

#include "gamepad.hpp"
#include "objects.hpp"

namespace coc {
namespace {

using uevr::API;
using VR = API::VR;

struct Displays {
    std::byte* data;
    int count, capacity;
};

} // namespace

// The inspector is in a map of its own, which the game loads with the level.
bool Inspecting::find() {
    auto* const type = API::get()->find_uobject<API::UClass>(L"Class /Script/Cya.CyaItemInspector");
    inspector_ = type ? type->get_first_object_matching() : nullptr;
    if (!inspector_) return false;
    auto* const list = static_cast<API::FArrayProperty*>(inspector_->get_class()->find_property(L"Items"));
    auto* const element = list ? static_cast<API::FStructProperty*>(list->get_inner()) : nullptr;
    auto* const display = element ? element->get_struct() : nullptr;
    auto* const enabled = display ? display->find_property(L"bEnabled") : nullptr;
    auto* const rotation = display ? display->find_property(L"Rotation") : nullptr;
    if (!enabled || !rotation) return false;
    enabled_ = static_cast<const API::FBoolProperty*>(enabled);
    enabled_at_ = enabled->get_offset();
    rotation_at_ = rotation->get_offset();
    size_ = display->get_struct_size();
    return true;
}

void Inspecting::tick(const Settings& settings, std::optional<Screen> screen, const Room& room) {
    const bool inspecting = screen == Screen::inspection || screen == Screen::document;
    if (!inspecting) {
        inspector_ = nullptr;
        logged_ = false;
    }
    static const auto grip = VR::get_action_handle("/actions/default/in/Grip");
    const bool left = settings.main_hand == Hand::left;
    // The grip lets go of the object, to take the hand back without turning it.
    const bool turns = inspecting && room.panel_open() && !API::get()->param()->functions->is_drawing_ui() &&
                       !VR::is_action_active(grip, left ? VR::get_left_joystick_source() : VR::get_right_joystick_source()) &&
                       (inspector_ || find());
    const auto pose = turns ? VR::get_aim_pose(left ? VR::get_left_controller_index() : VR::get_right_controller_index()) : VR::Pose{};
    Object* const camera = turns ? property<Object*>(inspector_, L"SceneCapture2D") : nullptr;
    if (!camera || (pose.position.x == 0 && pose.position.y == 0 && pose.position.z == 0)) return turn_.reset(); // or off

    Rotator view;
    camera->call_function(L"K2_GetActorRotation", &view);
    const auto list = property<Displays>(inspector_, L"Items");
    for (int i = 0; i < list.count && list.data; ++i) {
        std::byte* const display = list.data + i * size_;
        if (!enabled_->get_value_from_propbase(display + enabled_at_)) continue;
        auto& rotation = *reinterpret_cast<Rotator*>(display + rotation_at_);
        const Quat hand{pose.rotation.x, pose.rotation.y, pose.rotation.z, pose.rotation.w};
        rotation = turn_.update(rotation, view, hand, room.panel_room().offset);
        if (!logged_) API::get()->log_info("[coc2018vr] inspection: the object turns with the %s hand", left ? "left" : "right");
        logged_ = true;
        return; // the one on display
    }
    turn_.reset();
}

} // namespace coc
