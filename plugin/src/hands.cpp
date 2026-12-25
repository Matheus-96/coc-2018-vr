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

Vec3 unit(Vec3 v) {
    const float size = length(v);
    return size > 1e-4f ? v * (1 / size) : Vec3{};
}

// The rotation that has these as its X and Y axes.
Quat from_axes(Vec3 x, Vec3 y) {
    const Vec3 z = cross(x, y);
    const float trace = x.x + y.y + z.z;
    Quat q;
    if (trace > 0) {
        const float s = std::sqrt(trace + 1) * 2;
        q = {(y.z - z.y) / s, (z.x - x.z) / s, (x.y - y.x) / s, s / 4};
    } else if (x.x > y.y && x.x > z.z) {
        const float s = std::sqrt(1 + x.x - y.y - z.z) * 2;
        q = {s / 4, (y.x + x.y) / s, (z.x + x.z) / s, (y.z - z.y) / s};
    } else if (y.y > z.z) {
        const float s = std::sqrt(1 + y.y - x.x - z.z) * 2;
        q = {(y.x + x.y) / s, s / 4, (z.y + y.z) / s, (z.x - x.z) / s};
    } else {
        const float s = std::sqrt(1 + z.z - x.x - y.y) * 2;
        q = {(z.x + x.z) / s, (z.y + y.z) / s, s / 4, (x.y - y.x) / s};
    }
    return q;
}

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
    const Quat from = from_axes(along, thumb), to = from_axes({0, 0, -1}, {1, 0, 0});
    const Vec3 palm = side == kLeft ? cross(thumb, along) : cross(along, thumb);
    Bone result = hand;
    result.rotation = pose.rotation * to * inverse(from);
    result.position = pose.grip - rotate(result.rotation, (along * kAlongPalm + palm * kOffPalm) * pose.size);
    result.scale = {pose.size, pose.size, pose.size};
    return result;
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

void pose_hands(std::span<Bone> bones, const Skeleton& skeleton, const std::array<std::optional<HandPose>, 2>& hands) {
    if (static_cast<int>(bones.size()) != skeleton.count) return;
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
    // A hand that is not there goes, with what is left of the body, into the other.
    if (!hands[kLeft]) wrists[kLeft] = wrists[kRight];
    if (!hands[kRight]) wrists[kRight] = wrists[kLeft];
    const auto fold = [&](int bone, int side) {
        bones[bone].position = wrists[side];
        bones[bone].scale = {};
    };
    for (std::size_t i = 0; i < skeleton.others.size(); ++i) fold(skeleton.others[i], skeleton.sides[i]);
    for (const int side : {kLeft, kRight}) {
        if (hands[side]) continue;
        fold(skeleton.hands[side].hand, side);
        for (const auto& finger : skeleton.hands[side].fingers) {
            for (const int bone : finger) fold(bone, side);
        }
        for (std::size_t i = 0; i < skeleton.carried.size(); ++i) {
            if (skeleton.carried_by[i] == side) fold(skeleton.carried[i], side);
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
