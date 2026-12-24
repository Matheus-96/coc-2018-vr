#include "room.hpp"

namespace coc {
namespace {

using VR = uevr::API::VR;

void give(const Tracking& tracking) {
    VR::set_rotation_offset(UEVR_Quaternionf{tracking.offset.w, tracking.offset.x, tracking.offset.y, tracking.offset.z});
    VR::set_standing_origin({tracking.origin.x, tracking.origin.y, tracking.origin.z});
}

} // namespace

Pose headset() {
    const auto pose = VR::get_pose(VR::get_hmd_index());
    return {{pose.position.x, pose.position.y, pose.position.z}, {pose.rotation.x, pose.rotation.y, pose.rotation.z, pose.rotation.w}};
}

Tracking Room::tracking(float units_per_meter) const {
    if (open_) return {game_.origin, game_.offset, units_per_meter};
    const auto origin = VR::get_standing_origin();
    const auto offset = VR::get_rotation_offset();
    return {{origin.x, origin.y, origin.z}, {offset.x, offset.y, offset.z, offset.w}, units_per_meter};
}

void Room::set_origin(Vec3 origin) {
    if (open_) game_.origin = origin;
    else VR::set_standing_origin({origin.x, origin.y, origin.z});
}

void Room::set_offset(Quat offset) {
    if (open_) game_.offset = offset;
    else VR::set_rotation_offset(UEVR_Quaternionf{offset.w, offset.x, offset.y, offset.z});
}

void Room::open_panel() {
    game_ = tracking(kDefaultUnitsPerMeter);
    panel_ = recentred(headset(), game_);
    open_ = true;
    follow_.stop();
    give(panel_);
}

void Room::follow_panel(float allowed, float seconds) {
    if (!open_) return;
    const Pose head = headset();
    const float angle = heading(room_from_headset(head, panel_).rotation);
    const float turn = follow_.update(angle, allowed, seconds);
    if (turn == 0) return;
    panel_ = turned_to(head, panel_, angle, turn);
    give(panel_);
}

void Room::close_panel() {
    if (!open_) return;
    open_ = false;
    give(game_);
}

void Room::move_camera(Vec3& position, Rotator& rotation, float units_per_meter) const {
    if (!open_) return;
    Tracking from = game_;
    from.units_per_meter = units_per_meter;
    const CameraPose moved = seen_from({position, quat_from_rotator(rotation)}, from, panel_);
    position = moved.position;
    rotation = rotator_from_quat(moved.rotation);
}

} // namespace coc
