// Shows the hands of the character at the controllers, by changing the pose of
// its mesh after the animation and before it is drawn. See docs/maos.md.
#pragma once

#include "belongings.hpp"
#include "config.hpp"
#include "game_screen.hpp"
#include "hands.hpp"
#include "room.hpp"

#include <uevr/API.hpp>

#include <array>
#include <optional>
#include <vector>

namespace coc {

class PlayerHands {
public:
    // A hand in the world, where the last image had it.
    struct Place {
        Vec3 palm;
        Quat rotation; // of the controller, or what makes the weapon point as it does
        Vec3 from, ahead; // where it points
    };

    // Both on the game thread. The first once per frame, before the game.
    void tick(const Settings& settings, const GameScreen& screen, Show show, float seconds);
    // For each eye, with the camera that UEVR adds the head to.
    void draw(Vec3 camera, Rotator turn, const Tracking& room);

    // Empty while the hands are not in the game, or the controller is off.
    const std::optional<Place>& place(int side) const { return places_[side]; }
    // The body of the player under the head, also without arms. Empty with the hands.
    const std::optional<Torso>& torso() const { return torso_; }
    // The game has no pose for a hand that got something from the other one: it
    // closes with the grip.
    void set_borrowed(int side, bool borrowed) { borrowed_[side] = borrowed; }
    // The barrel of a weapon, as seen from the hand that has it: the hand turns so
    // that it points where the controller does. Empty for a hand without one.
    void point_with(int side, std::optional<Quat> barrel) { barrels_[side] = barrel; }
    using Object = uevr::API::UObject;
    // Says every frame which part of a weapon is the end of its barrel, or null.
    void follow(Object* barrel) {
        barrel_ = barrel;
        if (!barrel) muzzle_.reset();
    }
    // Where it was in the last image, as the places of the hands: what moves the
    // player between images is not to come between the two.
    const std::optional<Bone>& muzzle() const { return muzzle_; }

private:
    struct Array {
        void* data;
        int count, capacity;
    };
    // The game keeps two poses, and draws one of them.
    struct Pose {
        Bone* data = nullptr;
        std::vector<Bone> before, after; // us
    };
    struct Item {
        Object* component;
        Vec3 where; // as the game put it in the hand
    };

    bool find_bones(Object* leader);
    bool matches(Object* leader) const;
    std::array<Array, 2> poses(const Object* leader) const;
    void restore(Object* leader);
    void show_mesh(Object* mesh, bool visible);
    void read_items(Object* mesh);
    void move_items();

    Settings settings_;
    Object* mesh_ = nullptr; // of this frame, null when the hands are not to be drawn
    Object* leader_ = nullptr; // whose pose it has
    const void* known_leader_ = nullptr; // these three only to be compared
    const void* known_model_ = nullptr;
    const void* hidden_ = nullptr; // the mesh that we hid
    std::optional<Skeleton> skeleton_;
    int poses_at_ = 0; // from the start of the component
    std::array<uevr::API::FName, 2> hand_names_;
    std::array<Pose, 2> poses_;
    std::vector<Item> items_;
    std::array<bool, 2> holding_{}; // something of the game
    std::array<bool, 2> borrowed_{};
    std::array<std::optional<Quat>, 2> barrels_;
    Object* barrel_ = nullptr;
    std::optional<Bone> muzzle_;
    std::optional<Torso> torso_;
    Facing facing_;
    float seconds_ = 0; // since the last image
    std::array<Fingers, 2> fingers_;
    std::array<Grasp, 2> grasps_;
    std::array<std::optional<Place>, 2> places_;
};

} // namespace coc
