#include "inspecting.hpp"

#include "joystick.hpp"
#include "objects.hpp"

#include <cstddef>
#include <cstdint>

namespace coc {
namespace {

using uevr::API;
using VR = API::VR;

constexpr std::int32_t kGone = 1 << 28 | 1 << 29; // unreachable or pending kill

struct Displays {
    std::byte* data;
    int count, capacity;
};

} // namespace

// The inspector is in a map of its own, which the game loads with the level.
// Not with get_first_object_matching: it makes UEVR follow every object of the
// game from then on, and stops the image for half a second to start.
bool Inspecting::find() {
    auto* const type = API::get()->find_uobject<API::UClass>(L"Class /Script/Cya.CyaItemInspector");
    if (!type) return false;
    const auto* const pattern = type->get_class_default_object();
    const auto* const array = API::FUObjectArray::get();
    Object* found = nullptr;
    for (int i = 0, count = array->get_object_count(); i < count && !found; ++i) {
        const auto* const item = array->get_item(i);
        if (!item || !item->object || (item->flags & kGone)) continue;
        if (item->object->get_class() == type && item->object != pattern) found = item->object;
    }
    if (!found) return false;
    auto* const list = static_cast<API::FArrayProperty*>(type->find_property(L"Items"));
    auto* const element = list ? static_cast<API::FStructProperty*>(list->get_inner()) : nullptr;
    auto* const display = element ? element->get_struct() : nullptr;
    auto* const enabled = display ? display->find_property(L"bEnabled") : nullptr;
    auto* const rotation = display ? display->find_property(L"Rotation") : nullptr;
    if (!enabled || !rotation) return false;
    enabled_ = static_cast<const API::FBoolProperty*>(enabled);
    enabled_at_ = enabled->get_offset();
    rotation_at_ = rotation->get_offset();
    size_ = display->get_struct_size();
    inspector_ = found;
    return true;
}

void Inspecting::tick(const Settings& settings, const GameScreen& screen, const Room& room) {
    // As soon as the game leaves it, its map may go and the inspector with it.
    const bool inspecting = settings.inspect_by_hand && screen.now() == screen.stable() && (screen.now() == Screen::inspection || screen.now() == Screen::document);
    if (!inspecting) {
        inspector_ = nullptr;
        searched_ = logged_ = false;
        return turn_.reset();
    }
    if (!searched_) {
        searched_ = true;
        if (!find()) API::get()->log_warn("[coc2018vr] inspection: off, the inspector of the game was not found");
    }
    if (settings.main_hand != hand_) {
        hand_ = settings.main_hand;
        logged_ = false;
        turn_.reset(); // the other hand is somewhere else
    }
    static const auto grip = VR::get_action_handle("/actions/default/in/Grip");
    const bool left = settings.main_hand == Hand::left;
    // The grip lets go of the object, to take the hand back without turning it.
    const bool turns = inspector_ && room.panel_open() && !API::get()->param()->functions->is_drawing_ui() &&
                       !VR::is_action_active(grip, joystick_of(settings.main_hand, main_side(settings.main_hand)));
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
