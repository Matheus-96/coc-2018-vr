#include "player_hands.hpp"

#include "aim.hpp"
#include "joystick.hpp"
#include "objects.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace coc {
namespace {

using uevr::API;
using VR = API::VR;
using Object = API::UObject;

constexpr int kMaximumBones = 1024;
constexpr std::uint8_t kInWorld = 0, kInMesh = 2; // ERelativeTransformSpace
constexpr float kMeshFaces = 90; // degrees, from the X of the mesh to where the character looks
constexpr float kNudge = 0.002f; // units
constexpr float kLooksDown = -0.5f; // of where the head points, up: 30 degrees

std::string narrow(const std::wstring& text) {
    std::string result;
    for (const wchar_t c : text) result += c < 128 ? static_cast<char>(c) : '?';
    return result;
}

bool readable(const void* address, std::size_t size) {
    MEMORY_BASIC_INFORMATION info{};
    if (!address || !VirtualQuery(address, &info, sizeof(info)) || info.State != MEM_COMMIT || (info.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    return static_cast<const std::byte*>(address) + size <= static_cast<const std::byte*>(info.BaseAddress) + info.RegionSize;
}

Bone socket(Object* mesh, API::FName name, std::uint8_t space) {
    struct {
        API::FName name;
        std::uint64_t space; // one byte, and the result aligned to 16
        Bone result;
    } call{name, space, {}};
    mesh->call_function(L"GetSocketTransform", &call);
    return call.result;
}

// The body that is seen copies the pose of another one, that is hidden.
Object* leader_of(Object* mesh) {
    struct Weak {
        int index, serial;
    };
    const Weak leader = property<Weak>(mesh, L"MasterPoseComponent");
    const auto* const item = leader.serial ? API::FUObjectArray::get()->get_item(leader.index) : nullptr;
    return item && item->object && item->serial_number == leader.serial ? static_cast<Object*>(item->object) : mesh;
}

bool active(UEVR_ActionHandle action, Hand main, int side) {
    return VR::is_action_active(action, joystick_of(main, side));
}

} // namespace

std::array<PlayerHands::Array, 2> PlayerHands::poses(const Object* leader) const {
    std::array<Array, 2> result;
    std::memcpy(result.data(), reinterpret_cast<const std::byte*>(leader) + poses_at_, sizeof(result));
    return result;
}

// Whether one of the two poses is what the game says that it is.
bool PlayerHands::matches(Object* leader) const {
    const auto lists = poses(leader);
    const std::array<Bone, 2> asked{socket(leader, hand_names_[kLeft], kInMesh), socket(leader, hand_names_[kRight], kInMesh)};
    return std::ranges::any_of(lists, [&](const Array& list) {
        if (list.count != skeleton_->count || list.capacity < list.count || !readable(list.data, list.count * sizeof(Bone))) return false;
        const auto* const bones = static_cast<const Bone*>(list.data);
        const auto same = [&](int side) {
            const Bone& bone = bones[skeleton_->hands[side].hand];
            return length(bone.position - asked[side].position) < 0.1f && std::fabs(bone.scale.x - 1) < 0.1f;
        };
        return length(asked[kLeft].position - asked[kRight].position) > 1 && same(kLeft) && same(kRight);
    });
}

// Once for each mesh, which changes with the clothes and the character.
bool PlayerHands::find_bones(Object* leader) {
    const auto& api = API::get();
    skeleton_.reset();
    poses_ = {};
    std::vector<std::string> names;
    std::vector<int> parents;
    std::array<API::FName, 2> hands;
    for (int i = 0; i < kMaximumBones; ++i) {
        struct {
            std::int64_t index; // four bytes, and the name aligned to eight
            API::FName name;
        } bone{i, {}};
        leader->call_function(L"GetBoneName", &bone);
        const std::string name = narrow(bone.name.to_string());
        if (name.empty() || name == "None") break;
        struct {
            API::FName child, parent;
        } family{bone.name, {}};
        leader->call_function(L"GetParentBone", &family);
        const auto parent = std::ranges::find(names, narrow(family.parent.to_string()));
        parents.push_back(parent == names.end() ? -1 : static_cast<int>(parent - names.begin()));
        names.push_back(name);
        if (name == "Bip001-L-Hand") hands[kLeft] = bone.name;
        if (name == "Bip001-R-Hand") hands[kRight] = bone.name;
    }
    skeleton_ = find_skeleton(names, parents);
    if (!skeleton_) {
        api->log_warn("[coc2018vr] hands: off, a mesh with %d bones has no hands", static_cast<int>(names.size()));
        return false;
    }
    hand_names_ = hands;
    // The two poses are not properties. They come after the mesh and the
    // component that this one follows, which are.
    const auto* const model = leader->get_class()->find_property(L"SkeletalMesh");
    poses_at_ = model ? model->get_offset() + 0x10 : 0;
    if (!model || !matches(leader)) {
        api->log_warn("[coc2018vr] hands: off, the pose of the mesh was not found");
        skeleton_.reset();
        return false;
    }
    api->log_info("[coc2018vr] hands: on, a mesh with %d bones%s", skeleton_->count, skeleton_->arms ? "" : " and no whole arms, which stay hidden");
    return true;
}

// The game goes on from its own pose: the camera and others read it.
void PlayerHands::restore(Object* leader) {
    if (!leader || leader != known_leader_ || !skeleton_) return;
    const auto lists = poses(leader);
    for (std::size_t i = 0; i < poses_.size(); ++i) {
        Pose& pose = poses_[i];
        const bool ours = pose.data && pose.data == lists[i].data && lists[i].count == skeleton_->count &&
                          std::memcmp(pose.data, pose.after.data(), pose.after.size() * sizeof(Bone)) == 0;
        if (ours) std::ranges::copy(pose.before, pose.data);
        pose.data = nullptr;
    }
}

void PlayerHands::show_mesh(Object* mesh, bool visible) {
    struct {
        bool visible, children;
    } call{visible, false};
    mesh->call_function(L"SetVisibility", &call);
    hidden_ = visible ? nullptr : mesh;
}

// What the game attached to the hands.
void PlayerHands::read_items(Object* mesh) {
    std::vector<Item> found;
    holding_ = {};
    const Array children = property<Array>(mesh, L"AttachChildren");
    for (int i = 0; i < children.count && children.data; ++i) {
        Object* const child = static_cast<Object**>(children.data)[i];
        const auto* const name = child ? child->get_property_data<API::FName>(L"AttachSocketName") : nullptr;
        if (!name) continue;
        const std::wstring place = name->to_string();
        const bool left = place == L"Bip001-PropL";
        if (!left && place != L"Bip001-PropR") continue;
        const Vec3 where = property<Vec3>(child, L"RelativeLocation");
        const auto known = std::ranges::find(items_, child, &Item::component);
        const bool same = known != items_.end() && length(known->where - where) < 4 * kNudge;
        found.push_back({child, same ? known->where : where});
        Object* owner = nullptr;
        child->call_function(L"GetOwner", &owner);
        if (owner && !owner->get_bool_property(L"bHidden")) holding_[left ? kLeft : kRight] = true;
    }
    items_ = std::move(found);
}

// They follow the hand by themselves only when the animation moves it. Moving
// them a hair makes the game look where the hand is.
void PlayerHands::move_items() {
    for (const Item& item : items_) {
        const Vec3 now = property<Vec3>(item.component, L"RelativeLocation");
        const Vec3 wanted = item.where + Vec3{now.x > item.where.x ? -kNudge : kNudge, 0, 0};
        static auto* const function = item.component->get_class()->find_function(L"K2_SetRelativeLocation");
        static const auto* const target = function ? function->find_property(L"NewLocation") : nullptr;
        if (!target) return;
        std::vector<std::byte> values(function->get_properties_size() + sizeof(void*));
        std::memcpy(values.data() + target->get_offset(), &wanted, sizeof(wanted));
        item.component->process_event(function, values.data());
    }
}

void PlayerHands::tick(const Settings& settings, const GameScreen& screen, Show show, float seconds) {
    settings_ = settings;
    Object* const pawn = API::get()->get_local_pawn(0);
    Object* const mesh = property<Object*>(pawn, L"FirstPersonMesh");
    Object* const leader = mesh ? leader_of(mesh) : nullptr;
    restore(leader);
    mesh_ = leader_ = nullptr;

    if (hidden_ && hidden_ != mesh) hidden_ = nullptr;
    // Behind a menu the game may stand still, with the hands where they were.
    const bool hide = settings.hands && show == Show::panel && screen.own_view();
    if (mesh && hide != (hidden_ != nullptr)) show_mesh(mesh, !hide);

    const bool wanted = settings.hands && mesh && screen.own_view() && screen.stable() == Screen::game;
    if (!wanted) {
        places_ = {};
        torso_.reset();
        items_.clear();
        return;
    }
    const void* const model = property<Object*>(leader, L"SkeletalMesh");
    if (leader != known_leader_ || model != known_model_) {
        known_leader_ = leader;
        known_model_ = model;
        find_bones(leader);
    }
    if (!skeleton_) return;
    mesh_ = mesh;
    leader_ = leader;
    seconds_ += seconds;
    read_items(mesh);
    static const auto trigger = VR::get_action_handle("/actions/default/in/Trigger"), grip = VR::get_action_handle("/actions/default/in/Grip");
    for (const int side : {kLeft, kRight}) {
        grasps_[side] = fingers_[side].update(active(trigger, settings.main_hand, side), active(grip, settings.main_hand, side), seconds);
        grasps_[side].keep = holding_[side] && !borrowed_[side];
    }
}

void PlayerHands::draw(Vec3 camera, Rotator turn, const Tracking& room) {
    if (!mesh_) return;
    const Quat around = quat_from_rotator(turn);
    const Bone component = world_of(mesh_);
    const Quat back = inverse(component.rotation);
    const float units = room.units_per_meter / 100; // of a centimetre
    const HandOffset offset{Vec3{settings_.hand_forward, settings_.hand_out, settings_.hand_up} * units, {settings_.hand_pitch, settings_.hand_yaw, settings_.hand_roll}};

    std::array<std::optional<HandPose>, 2> hands;
    for (const int side : {kLeft, kRight}) {
        places_[side].reset();
        const auto index = side == kLeft ? VR::get_left_controller_index() : VR::get_right_controller_index();
        const auto read = [&](const VR::Pose& pose) {
            const auto in_room = room_from_headset({{pose.position.x, pose.position.y, pose.position.z}, {pose.rotation.x, pose.rotation.y, pose.rotation.z, pose.rotation.w}}, room);
            return coc::Pose{camera + rotate(around, in_room.position), around * in_room.rotation};
        };
        const auto raw = VR::get_grip_pose(index);
        if (raw.position.x == 0 && raw.position.y == 0 && raw.position.z == 0) continue; // off
        coc::Pose grip = adjusted(read(raw), offset, side);
        const coc::Pose aim = read(VR::get_aim_pose(index));
        if (barrels_[side]) grip.rotation = hand_for(aim.rotation, *barrels_[side]);
        places_[side] = Place{grip.position, grip.rotation, aim.position, rotate(aim.rotation, {1, 0, 0})};
        hands[side] = HandPose{rotate(back, grip.position - component.position), back * grip.rotation, settings_.hand_size / 100 * units, grasps_[side]};
    }

    const coc::Pose head = room_from_headset(headset(), room);
    const Quat body = component.rotation * quat_from_rotator({0, kMeshFaces, 0});
    std::optional<Shoulders> shoulders = shoulders_under({camera + rotate(around, head.position), around * head.rotation}, body, room.units_per_meter);
    const bool looks_down = rotate(head.rotation, {1, 0, 0}).z < kLooksDown;
    const float chest = turn.yaw + facing_.update(heading(head.rotation), shortest(heading(body) - turn.yaw), looks_down, std::exchange(seconds_, 0.0f));
    torso_ = torso_of(shoulders_under({camera + rotate(around, head.position), around * head.rotation}, quat_from_rotator({0, chest, 0}), room.units_per_meter), room.units_per_meter);
    if (!settings_.arms) shoulders.reset();
    else {
        for (Vec3& shoulder : shoulders->at) shoulder = rotate(back, shoulder - component.position);
        shoulders->body = rotate(back, shoulders->body - component.position);
        shoulders->chest = back * shoulders->chest;
        shoulders->size = settings_.arm_size / 100 * units;
    }

    const auto lists = poses(leader_);
    for (std::size_t i = 0; i < poses_.size(); ++i) {
        Pose& pose = poses_[i];
        auto* const data = static_cast<Bone*>(lists[i].data);
        if (lists[i].count != skeleton_->count || !data) continue;
        const std::span<Bone> bones(data, lists[i].count);
        // For the second eye, and if the game asks for the view in between, what
        // is there may be ours already.
        const bool ours = pose.data == data && std::memcmp(data, pose.after.data(), bones.size_bytes()) == 0;
        if (!ours) pose.before.assign(bones.begin(), bones.end());
        pose.after = pose.before;
        pose_hands(pose.after, *skeleton_, hands, shoulders);
        std::ranges::copy(pose.after, data);
        pose.data = data;
    }
    move_items();
    if (barrel_) muzzle_ = world_of(barrel_);
}

} // namespace coc
