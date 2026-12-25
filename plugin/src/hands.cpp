#include "hands.hpp"

#include <algorithm>
#include <cmath>

namespace coc {
namespace {

constexpr float kDegrees = 0.0174532925f;
constexpr float kFingerSpeed = 10; // from open to closed, per second
// From the wrist to what a hand holds.
constexpr float kAlongPalm = 7.5f, kOffPalm = 3.0f;
// How much each joint bends when closed, in degrees, from the palm to the tip.
constexpr std::array<float, 3> kThumb{8, 25, 35}, kFinger{50, 70, 45};

Bone relative(const Bone& child, const Bone& parent) {
    const Quat back = inverse(parent.rotation);
    Bone result = child;
    result.rotation = back * child.rotation;
    result.position = rotate(back, child.position - parent.position);
    return result;
}

Bone placed(const Bone& local, const Bone& parent, float size) {
    Bone result = local;
    result.rotation = parent.rotation * local.rotation;
    result.position = parent.position + rotate(parent.rotation, local.position * size);
    result.scale = {size, size, size};
    return result;
}

// Where the hand goes, given how its own bones say it is built.
Bone hand_at(const HandPose& pose, const Bone& hand, const Bone& index, const Bone& middle, const Bone& little, int side) {
    // In the axes of the hand: along the fingers, to the side of the thumb, and
    // out of the palm.
    const Vec3 along = unit(relative(middle, hand).position);
    Vec3 thumb = relative(index, hand).position - relative(little, hand).position;
    thumb = unit(thumb - along * dot(thumb, along));
    // A closed hand holds the controller with its thumb forward, the fingers
    // down, and the palm to the other hand.
    const Quat from = quat_from_axes(along, thumb), to = quat_from_axes({0, 0, -1}, {1, 0, 0});
    const Vec3 palm = side == kLeft ? cross(thumb, along) : cross(along, thumb);
    Bone result = hand;
    result.rotation = pose.rotation * to * inverse(from);
    result.position = pose.grip - rotate(result.rotation, (along * kAlongPalm + palm * kOffPalm) * pose.size);
    result.scale = {pose.size, pose.size, pose.size};
    return result;
}

std::array<int, 7> all_of(const ArmBones& arm) {
    return {arm.clavicle, arm.upper, arm.fore, arm.upper_twists[0], arm.upper_twists[1], arm.fore_twists[0], arm.fore_twists[1]};
}

void pose_arm(std::span<Bone> bones, const ArmBones& bones_of, const Arm& arm, float size) {
    const auto put = [&](int bone, Vec3 position, Quat rotation) {
        bones[bone].position = position;
        bones[bone].rotation = rotation;
        bones[bone].scale = {size, size, size};
    };
    put(bones_of.upper, arm.shoulder, arm.upper);
    put(bones_of.fore, arm.elbow, arm.fore);
    for (const int bone : bones_of.upper_twists) put(bone, arm.shoulder, arm.upper);
    for (const int bone : bones_of.fore_twists) put(bone, arm.elbow, arm.twisted);
}

} // namespace

std::optional<Skeleton> find_skeleton(const std::vector<std::string>& names, const std::vector<int>& parents) {
    if (names.empty() || names.size() != parents.size()) return std::nullopt;
    const auto find = [&](const std::string& name) {
        const auto found = std::ranges::find(names, name);
        return found == names.end() ? -1 : static_cast<int>(found - names.begin());
    };
    const auto below = [&](int bone, int parent) {
        while (bone > parent) bone = parents[bone];
        return bone == parent;
    };
    Skeleton result;
    result.count = static_cast<int>(names.size());
    for (int i = 0; i < result.count; ++i) {
        if (parents[i] >= i) return std::nullopt;
    }
    std::vector<bool> finger(names.size());
    for (const int side : {kLeft, kRight}) {
        const std::string start = side == kLeft ? "Bip001-L-" : "Bip001-R-";
        HandBones& hand = result.hands[side];
        hand.hand = find(start + "Hand");
        if (hand.hand < 0) return std::nullopt;
        for (int f = 0; f < 5; ++f) {
            for (int joint = 0; joint < 3; ++joint) {
                const int bone = find(start + "Finger" + std::to_string(f) + (joint ? std::to_string(joint) : ""));
                if (bone < 0 || parents[bone] != (joint ? hand.fingers[f][joint - 1] : hand.hand)) return std::nullopt;
                hand.fingers[f][joint] = bone;
                finger[bone] = true;
            }
        }
    }
    std::array<ArmBones, 2> arms;
    bool whole = true;
    for (const int side : {kLeft, kRight}) {
        const std::string letter = side == kLeft ? "L" : "R", start = "Bip001-" + letter;
        arms[side] = {find(start + "-Clavicle"), find(start + "-UpperArm"), find(start + "-Forearm"),
                      {find(start + "UpArmTwist"), find("b_" + letter + "_UpArmTwist")}, {find(start + "-ForeTwist"), find("b_" + letter + "_ForeTwist")}};
        whole = whole && std::ranges::none_of(all_of(arms[side]), [](int bone) { return bone < 0; });
    }
    if (whole) result.arms = arms;
    const int left_arm = find("Bip001-L-Clavicle"), camera = find("Dummy_Camera");
    for (int i = 0; i < result.count; ++i) {
        const bool left = below(i, result.hands[kLeft].hand), right = below(i, result.hands[kRight].hand);
        if (i == result.hands[kLeft].hand || i == result.hands[kRight].hand || finger[i] || i == camera) continue;
        if (left || right) {
            result.carried.push_back(i);
            result.carried_by.push_back(left ? kLeft : kRight);
        } else {
            result.others.push_back(i);
            result.sides.push_back(left_arm >= 0 && below(i, left_arm) ? kLeft : kRight);
        }
    }
    return result;
}

Pose adjusted(Pose grip, const HandOffset& offset, int side) {
    const float mirror = side == kLeft ? -1.0f : 1.0f;
    const Quat turn = quat_from_rotator({offset.turn.pitch, offset.turn.yaw * mirror, offset.turn.roll * mirror});
    return {grip.position + rotate(grip.rotation, {offset.move.x, offset.move.y * mirror, offset.move.z}), grip.rotation * turn};
}

void pose_hands(std::span<Bone> bones, const Skeleton& skeleton, const std::array<std::optional<HandPose>, 2>& hands, const std::optional<Shoulders>& shoulders) {
    if (static_cast<int>(bones.size()) != skeleton.count) return;
    const bool with_arms = shoulders && skeleton.arms;
    std::array<std::array<Bone, 7>, 2> old_arms;
    std::array<Vec3, 2> old_wrists;
    std::array<std::optional<Arm>, 2> arms;
    for (const int side : {kLeft, kRight}) {
        if (!with_arms) break;
        std::ranges::transform(all_of((*skeleton.arms)[side]), old_arms[side].begin(), [&](int bone) { return bones[bone]; });
        old_wrists[side] = bones[skeleton.hands[side].hand].position;
    }
    std::array<Vec3, 2> wrists;
    for (const int side : {kLeft, kRight}) {
        const HandBones& hand = skeleton.hands[side];
        const Bone old = bones[hand.hand];
        if (!hands[side]) continue;
        const HandPose& pose = *hands[side];
        const Bone now = hand_at(pose, old, bones[hand.fingers[1][0]], bones[hand.fingers[2][0]], bones[hand.fingers[4][0]], side);
        wrists[side] = now.position;
        for (std::size_t i = 0; i < skeleton.carried.size(); ++i) {
            if (skeleton.carried_by[i] == side) bones[skeleton.carried[i]] = placed(relative(bones[skeleton.carried[i]], old), now, pose.size);
        }
        for (std::size_t f = 0; f < hand.fingers.size(); ++f) {
            Bone old_parent = old, parent = now;
            const float closed = pose.grasp.keep ? 0 : f == 1 ? pose.grasp.index : pose.grasp.others;
            for (std::size_t joint = 0; joint < 3; ++joint) {
                Bone& bone = bones[hand.fingers[f][joint]];
                Bone local = relative(bone, old_parent);
                old_parent = bone;
                // They bend around their own Z axis, the same way in both hands.
                const float half = closed * (f == 0 ? kThumb : kFinger)[joint] * kDegrees / 2;
                local.rotation = local.rotation * Quat{0, 0, -std::sin(half), std::cos(half)};
                bone = placed(local, parent, pose.size);
                parent = bone;
            }
        }
        bones[hand.hand] = now;
    }
    const auto fold = [&](int bone, Vec3 where) {
        bones[bone].position = where;
        bones[bone].scale = {};
    };
    if (with_arms) {
        std::array<Vec3, 2> ends;
        for (const int side : {kLeft, kRight}) {
            const auto& old = old_arms[side]; // the clavicle, the arm and the forearm come first
            ends[side] = old[1].position;
            if (!hands[side]) continue;
            const Bone& hand = bones[skeleton.hands[side].hand];
            arms[side] = solve_arm(shoulders->at[side], hand.position, hand.rotation, length(old[2].position - old[1].position) * shoulders->size,
                                   length(old_wrists[side] - old[2].position) * shoulders->size, shoulders->chest, side);
            ends[side] = arms[side]->shoulder;
        }
        // The skin of the shoulders goes on to the body, so the arms seem to come
        // from behind the player, also when a far hand takes the shoulder along.
        for (const int bone : skeleton.others) fold(bone, shoulders->body);
        for (const int side : {kLeft, kRight}) {
            const ArmBones& bones_of_arm = (*skeleton.arms)[side];
            if (arms[side]) pose_arm(bones, bones_of_arm, *arms[side], shoulders->size);
            else {
                const auto all = all_of(bones_of_arm);
                for (std::size_t i = 0; i < all.size(); ++i) bones[all[i]] = old_arms[side][i];
            }
            fold(bones_of_arm.clavicle, ends[side]);
        }
        return;
    }
    // A hand that is not there goes, with what is left of the body, into the other.
    if (!hands[kLeft]) wrists[kLeft] = wrists[kRight];
    if (!hands[kRight]) wrists[kRight] = wrists[kLeft];
    for (std::size_t i = 0; i < skeleton.others.size(); ++i) fold(skeleton.others[i], wrists[skeleton.sides[i]]);
    for (const int side : {kLeft, kRight}) {
        if (hands[side]) continue;
        fold(skeleton.hands[side].hand, wrists[side]);
        for (const auto& finger : skeleton.hands[side].fingers) {
            for (const int bone : finger) fold(bone, wrists[side]);
        }
        for (std::size_t i = 0; i < skeleton.carried.size(); ++i) {
            if (skeleton.carried_by[i] == side) fold(skeleton.carried[i], wrists[side]);
        }
    }
}

Grasp Fingers::update(bool trigger, bool grip, float seconds) {
    const float step = kFingerSpeed * seconds;
    const auto approach = [step](float& value, bool closed) { value = std::clamp(closed ? 1.0f : 0.0f, value - step, value + step); };
    approach(grasp_.index, trigger);
    approach(grasp_.others, grip);
    return grasp_;
}

} // namespace coc
