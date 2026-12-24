#include "hands.hpp"

#include "check.hpp"

#include <algorithm>

using namespace coc;

namespace {

bool near(Vec3 a, Vec3 b, float tolerance = 2e-2f) { return length(a - b) < tolerance; }

struct Mesh {
    std::vector<std::string> names;
    std::vector<int> parents;
    std::vector<Bone> bones;

    int add(const std::string& name, int parent, Vec3 position, Quat rotation = {}) {
        names.push_back(name);
        parents.push_back(parent);
        Bone bone;
        bone.position = position;
        bone.rotation = rotation;
        bones.push_back(bone);
        return static_cast<int>(names.size()) - 1;
    }
    int find(const std::string& name) const { return static_cast<int>(std::ranges::find(names, name) - names.begin()); }
    const Bone& at(const std::string& name) const { return bones[find(name)]; }
};

// Two flat hands, with the fingers ahead and the palms down.
Mesh mesh() {
    Mesh m;
    const int root = m.add("Root", -1, {});
    const int head = m.add("Bip001-Head", root, {0, 0, 160});
    m.add("Dummy_Camera", head, {10, 0, 165});
    for (const float side : {-1.0f, 1.0f}) {
        const std::string start = side < 0 ? "Bip001-L-" : "Bip001-R-";
        // The bones of the fingers have their X ahead and bend around -Z, to
        // the palm, that is below.
        const Quat finger{0.70710678f, 0, 0, 0.70710678f}; // Y is up and Z to the left
        const int arm = m.add(start + "Clavicle", root, {0, side * 10, 140});
        const int hand = m.add(start + "Hand", arm, {30, side * 20, 100}, finger);
        for (int f = 0; f < 5; ++f) {
            int parent = hand;
            for (int joint = 0; joint < 3; ++joint) {
                // The thumbs are on the inside.
                parent = m.add(start + "Finger" + std::to_string(f) + (joint ? std::to_string(joint) : ""), parent,
                               {(f ? 39.0f : 33.0f) + 3 * joint, side * (20 + 2.0f * (f - 2)), 100}, finger);
            }
        }
        m.add(side < 0 ? "b_Prop_L" : "b_Prop_R", hand, {35, side * 20, 97}, finger);
    }
    return m;
}

void finds_the_bones() {
    const Mesh m = mesh();
    const auto skeleton = find_skeleton(m.names, m.parents);
    CHECK(skeleton.has_value());
    if (!skeleton) return;
    CHECK(skeleton->hands[kLeft].hand == m.find("Bip001-L-Hand") && skeleton->hands[kRight].fingers[2][1] == m.find("Bip001-R-Finger21"));
    CHECK(skeleton->others.size() == 4 && skeleton->carried.size() == 2); // the camera is in neither
    CHECK(std::ranges::find(skeleton->others, m.find("Dummy_Camera")) == skeleton->others.end());

    Mesh other = m;
    other.names[other.find("Bip001-R-Finger31")] = "Tail";
    CHECK(!find_skeleton(other.names, other.parents));
    CHECK(!find_skeleton({}, {}));
}

void holds_the_controllers() {
    const Mesh m = mesh();
    const auto skeleton = *find_skeleton(m.names, m.parents);
    // The controllers level and ahead.
    for (const float size : {1.0f, 1.2f}) {
        Mesh posed = m;
        pose_hands(posed.bones, skeleton, {HandPose{{50, -30, 120}, {}, size}, HandPose{{50, 30, 120}, {}, size}});
        for (const float side : {-1.0f, 1.0f}) {
            const std::string start = side < 0 ? "Bip001-L-" : "Bip001-R-";
            const Vec3 wrist = posed.at(start + "Hand").position;
            // The fingers go down and the thumb is ahead, with the palm to the other hand.
            CHECK(near(wrist, {50, side * (30 + 3 * size), 120 + 7.5f * size}));
            CHECK(near(posed.at(start + "Finger2").position, wrist + Vec3{0, 0, -9 * size}));
            CHECK(near(posed.at(start + "Finger1").position - posed.at(start + "Finger4").position, Vec3{6 * size, 0, 0}));
            CHECK(near(posed.at(start + "Finger22").position, wrist + Vec3{0, 0, -15 * size}));
            CHECK(close_to(posed.at(start + "Finger22").scale.x, size));
            // What the body had is in the wrist, and cannot be seen.
            CHECK(near(posed.at(start + "Clavicle").position, wrist) && length(posed.at(start + "Clavicle").scale) == 0);
        }
        CHECK(length(posed.at("Bip001-Head").scale) == 0);
        CHECK(near(posed.at("Dummy_Camera").position, {10, 0, 165}) && posed.at("Dummy_Camera").scale.x == 1);
    }
}

void turns_with_the_controllers() {
    const Mesh m = mesh();
    const auto skeleton = *find_skeleton(m.names, m.parents);
    const Quat turn = quat_from_rotator({35, 100, -20});
    Mesh level = m, turned = m;
    pose_hands(level.bones, skeleton, {HandPose{}, HandPose{}});
    pose_hands(turned.bones, skeleton, {HandPose{{}, turn}, HandPose{{}, turn}});
    for (std::size_t i = 0; i < m.bones.size(); ++i) {
        if (m.names[i] != "Dummy_Camera") CHECK(near(turned.bones[i].position, rotate(turn, level.bones[i].position)));
    }
}

void closes_the_fingers() {
    const Mesh m = mesh();
    const auto skeleton = *find_skeleton(m.names, m.parents);
    Mesh open = m, closed = m, trigger = m, kept = m;
    pose_hands(open.bones, skeleton, {HandPose{}, HandPose{}});
    const HandPose fist{{}, {}, 1, {1, 1}}, pull{{}, {}, 1, {1, 0}}, held{{}, {}, 1, {1, 1, true}};
    pose_hands(closed.bones, skeleton, {fist, fist});
    pose_hands(trigger.bones, skeleton, {pull, pull});
    pose_hands(kept.bones, skeleton, {held, held});
    for (const float side : {-1.0f, 1.0f}) {
        const std::string start = side < 0 ? "Bip001-L-" : "Bip001-R-";
        const auto moved = [&](const Mesh& mesh, const char* finger) { return mesh.at(start + finger).position - open.at(start + finger).position; };
        // To the palm, which is to the inside, and up from where they were.
        CHECK(moved(closed, "Finger22").y * side < -2 && moved(closed, "Finger22").z > 1);
        CHECK(moved(closed, "Finger12").y * side < -2);
        CHECK(near(moved(trigger, "Finger22"), {}) && near(moved(trigger, "Finger12"), moved(closed, "Finger12")));
        CHECK(near(moved(kept, "Finger12"), {}) && near(moved(kept, "Finger22"), {}));
    }
    Fingers fingers;
    CHECK(close_to(fingers.update(true, false, 0.05f).index, 0.5f));
    CHECK(fingers.update(true, true, 1).index == 1 && fingers.update(false, true, 1).others == 1);
    CHECK(fingers.update(false, false, 1).others == 0);
}

void folds_a_missing_hand_into_the_other() {
    Mesh m = mesh();
    const auto skeleton = *find_skeleton(m.names, m.parents);
    pose_hands(m.bones, skeleton, {std::nullopt, HandPose{{50, 30, 120}}});
    const Vec3 wrist = m.at("Bip001-R-Hand").position;
    for (const char* bone : {"Bip001-L-Hand", "Bip001-L-Finger12", "b_Prop_L", "Bip001-L-Clavicle"}) CHECK(near(m.at(bone).position, wrist) && length(m.at(bone).scale) == 0);
    CHECK(m.at("Bip001-R-Hand").scale.x == 1);
}

void adjusts_both_hands_alike() {
    const HandOffset offset{{2, 3, 4}, {10, 20, 30}};
    const Pose right = adjusted({}, offset, kRight), left = adjusted({}, offset, kLeft);
    CHECK(near(right.position, {2, 3, 4}) && near(left.position, {2, -3, 4}));
    const Vec3 a = rotate(right.rotation, {1, 0, 0}), b = rotate(left.rotation, {1, 0, 0});
    CHECK(near(a, {b.x, -b.y, b.z}));
    const Vec3 c = rotate(right.rotation, {0, 0, 1}), d = rotate(left.rotation, {0, 0, 1});
    CHECK(near(c, {d.x, -d.y, d.z}));
}

} // namespace

int main() {
    finds_the_bones();
    holds_the_controllers();
    turns_with_the_controllers();
    closes_the_fingers();
    folds_a_missing_hand_into_the_other();
    adjusts_both_hands_alike();
    return test_result();
}
