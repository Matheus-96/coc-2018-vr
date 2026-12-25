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

// The same with whole arms, that hang and are a little bent.
Mesh mesh_with_arms() {
    Mesh m = mesh();
    Mesh result;
    result.add("Root", -1, {});
    result.add("Bip001-Head", 0, {0, 0, 160});
    result.add("Dummy_Camera", 1, {10, 0, 165});
    for (const float side : {-1.0f, 1.0f}) {
        const std::string letter = side < 0 ? "L" : "R", start = "Bip001-" + letter;
        const int clavicle = result.add(start + "-Clavicle", 0, {0, side * 3, 142});
        const int upper = result.add(start + "-UpperArm", clavicle, {0, side * 17, 140});
        const int fore = result.add(start + "-Forearm", upper, {0, side * 17, 114});
        for (const std::string& name : {start + "UpArmTwist", "b_" + letter + "_UpArmTwist"}) result.add(name, upper, {0, side * 17, 140});
        for (const std::string& name : {start + "-ForeTwist", "b_" + letter + "_ForeTwist"}) result.add(name, fore, {0, side * 17, 114});
        const int first = m.find(start + "-Hand"), hand = static_cast<int>(result.names.size());
        for (int i = first; i < first + 17; ++i) {
            Bone bone = m.bones[i];
            result.add(m.names[i], i == first ? fore : hand + m.parents[i] - first, bone.position + (Vec3{25, side * 17, 114} - m.bones[first].position), bone.rotation);
        }
    }
    return result;
}

void joins_the_hands_to_the_shoulders() {
    const Mesh m = mesh_with_arms();
    const auto skeleton = *find_skeleton(m.names, m.parents);
    CHECK(skeleton.arms.has_value());
    CHECK(!find_skeleton(mesh().names, mesh().parents)->arms);
    if (!skeleton.arms) return;
    const std::array<std::optional<HandPose>, 2> hands{HandPose{{30, -20, 125}, {}, 1.1f}, HandPose{{30, 20, 125}, {}, 1.1f}};
    for (const float size : {1.0f, 0.8f}) {
        const Shoulders shoulders{{Vec3{-5, -17, 140}, Vec3{-5, 17, 140}}, {}, {-30, 0, 140}, size};
        Mesh alone = m, posed = m;
        pose_hands(alone.bones, skeleton, hands);
        pose_hands(posed.bones, skeleton, hands, shoulders);
        for (const std::string letter : {"L", "R"}) {
            const std::string start = "Bip001-" + letter;
            const Bone &upper = posed.at(start + "-UpperArm"), &fore = posed.at(start + "-Forearm"), &hand = posed.at(start + "-Hand");
            // The hands are as they are without arms.
            for (const char* bone : {"-Hand", "-Finger12", "-Finger01"}) CHECK(near(posed.at(start + bone).position, alone.at(start + bone).position));
            CHECK(close_to(length(fore.position - upper.position), 26 * size, 2e-2f) && close_to(length(hand.position - fore.position), 25 * size, 2e-2f));
            CHECK(close_to(upper.scale.x, size) && close_to(fore.scale.x, size) && close_to(hand.scale.x, 1.1f));
            CHECK(near(posed.at("b_" + letter + "_ForeTwist").position, fore.position) && near(posed.at(start + "UpArmTwist").position, upper.position));
            CHECK(length(posed.at(start + "-Clavicle").scale) == 0 && near(posed.at(start + "-Clavicle").position, upper.position));
        }
        CHECK(length(posed.at("Bip001-Head").scale) == 0 && near(posed.at("Bip001-Head").position, shoulders.body));
        CHECK(near(posed.at("Dummy_Camera").position, {10, 0, 165}) && posed.at("Dummy_Camera").scale.x == 1);
    }
    // Turning the hands turns the cuffs, and leaves the elbows.
    const Quat turn = quat_from_rotator({0, 0, 60});
    Mesh rest = m, turned = m;
    pose_hands(rest.bones, skeleton, {HandPose{{30, -20, 125}}, HandPose{{30, 20, 125}}}, Shoulders{});
    pose_hands(turned.bones, skeleton, {HandPose{rest.at("Bip001-L-Hand").position, turn}, HandPose{rest.at("Bip001-R-Hand").position, turn}}, Shoulders{});
    for (const std::string letter : {"L", "R"}) {
        const std::string start = "Bip001-" + letter;
        const auto side = [&](const Mesh& mesh, const std::string& bone) { return rotate(inverse(mesh.at(start + "-Forearm").rotation) * mesh.at(bone).rotation, {0, 1, 0}); };
        CHECK(length(side(rest, start + "-ForeTwist") - side(turned, start + "-ForeTwist")) > 0.5f);
        CHECK(near(side(turned, start + "-ForeTwist"), side(turned, "b_" + letter + "_ForeTwist")));
        // The hinge stays across the arm.
        const Quat bend = inverse(turned.at(start + "-UpperArm").rotation) * turned.at(start + "-Forearm").rotation;
        CHECK(close_to(bend.x, 0) && close_to(bend.y, 0));
    }
}

void leaves_the_arm_of_a_missing_hand_to_the_game() {
    const Mesh m = mesh_with_arms();
    const auto skeleton = *find_skeleton(m.names, m.parents);
    Mesh posed = m;
    pose_hands(posed.bones, skeleton, {std::nullopt, HandPose{{30, 20, 125}}}, Shoulders{{Vec3{-5, -17, 140}, Vec3{-5, 17, 140}}, {}});
    for (const char* bone : {"Bip001-L-UpperArm", "Bip001-L-Forearm", "b_L_ForeTwist", "Bip001-L-Hand", "Bip001-L-Finger12", "b_Prop_L"}) CHECK(near(posed.at(bone).position, m.at(bone).position) && posed.at(bone).scale.x == 1);
    CHECK(!near(posed.at("Bip001-R-Hand").position, m.at("Bip001-R-Hand").position));
    CHECK(length(posed.at("Bip001-Head").scale) == 0);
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
    joins_the_hands_to_the_shoulders();
    leaves_the_arm_of_a_missing_hand_to_the_game();
    turns_with_the_controllers();
    closes_the_fingers();
    folds_a_missing_hand_into_the_other();
    adjusts_both_hands_alike();
    return test_result();
}
