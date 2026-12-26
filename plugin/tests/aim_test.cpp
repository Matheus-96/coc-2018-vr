#include "aim.hpp"

#include "check.hpp"

using namespace coc;

namespace {

// Ahead of the muzzle, looking along +X.
Standing at(float ahead, float right) { return {{ahead, right, -140}, {ahead, right, 30}}; }
Aimed shot(const std::vector<Standing>& all, float wall = 2000, Vec3 ahead = {1, 0, 0}) { return aimed_at({}, ahead, all, wall, 100); }

void the_first_in_the_way() {
    CHECK(!shot({}).who && close_to(shot({}).at.x, 2000));
    CHECK(shot({at(600, 0)}).who == 0u && close_to(shot({at(600, 0)}).at.x, 580));
    CHECK(shot({at(600, 0), at(400, 5)}).who == 1u);
    CHECK(!shot({at(600, 25)}).who && shot({at(600, 19)}).who);
    CHECK(!shot({at(-600, 0)}).who);
    CHECK(!aimed_at({}, {1, 0, 0}, {at(600, 25)}, 2000, 100).who && aimed_at({}, {1, 0, 0}, {at(600, 25)}, 2000, 200).who);
}

void from_the_feet_to_the_head() {
    const auto up = [](float degrees) { return rotate(quat_from_rotator({degrees, 0, 0}), Vec3{1, 0, 0}); };
    const std::vector<Standing> one{at(600, 0)};
    CHECK(shot(one, 2000, up(-10)).who && shot(one, 2000, up(4)).who);
    CHECK(!shot(one, 2000, up(6)).who && !shot(one, 2000, up(-17)).who);
    // Lying down, along the shot.
    CHECK(shot({{{500, 0, 0}, {670, 0, 0}}}).who);
}

void a_wall_stops_it() {
    CHECK(!shot({at(600, 0)}, 400).who && close_to(shot({at(600, 0)}, 400).at.x, 400));
    CHECK(shot({at(600, 0)}, 590).who); // what was found is the body
}

void the_barrel_follows_the_controller() {
    const Quat hand = quat_from_rotator({20, 30, 40}), barrel = quat_from_rotator({-70, 35, 10}), aim = quat_from_rotator({5, 80, -15});
    const Quat now = hand_for(aim, inverse(hand) * barrel) * (inverse(hand) * barrel);
    CHECK(length(rotate(now, {1, 0, 0}) - rotate(aim, {1, 0, 0})) < 1e-3f);
    CHECK(length(rotate(now, {0, 0, 1}) - rotate(aim, {0, 0, 1})) < 1e-3f);
}

// What is measured in one image turns the hand in the next, thousands of times.
void the_hand_does_not_drift() {
    const Quat aim = quat_from_rotator({5, 80, -15});
    for (const float error : {0.999f, 1.001f}) {
        Quat barrel = quat_from_rotator({-70, 35, 10}), hand;
        barrel = {barrel.x * error, barrel.y * error, barrel.z * error, barrel.w * error};
        const Quat in_hand = barrel;
        for (int i = 0; i < 5000; ++i) {
            hand = hand_for(aim, barrel);
            barrel = inverse(hand) * (hand * in_hand);
        }
        CHECK(close_to(length(rotate(hand, {1, 0, 0})), 1));
        CHECK(length(rotate(hand * quat_from_rotator({-70, 35, 10}), {1, 0, 0}) - rotate(aim, {1, 0, 0})) < 1e-2f);
    }
}

void the_strip_goes_from_one_to_the_other() {
    const Vec3 from{0.2f, 1.3f, -0.4f}, to{1, 1, -5}, eye{0, 1.6f, 0};
    const Strip strip = strip_between(from, to, eye);
    CHECK(close_to(strip.length, length(to - from)));
    CHECK(length(strip.pose.position + rotate(strip.pose.rotation, {strip.length / 2, 0, 0}) - to) < 1e-3f);
    const Vec3 front = rotate(strip.pose.rotation, {0, 0, 1});
    CHECK(dot(front, eye - strip.pose.position) > 0 && std::fabs(dot(front, unit(cross(to - from, eye - from)))) < 1e-3f);
    // Seen from behind the barrel it is still a strip.
    const Strip straight = strip_between({0, 0, -1}, {0, 0, -2}, {0, 0, 0});
    CHECK(close_to(length(rotate(straight.pose.rotation, {1, 0, 0}) - Vec3{0, 0, -1}), 0));
}

void a_faint_green() {
    const Picture beam = draw_beam(0.2f), glow = draw_glow(0.2f);
    const auto alpha = [](std::uint32_t pixel) { return pixel >> 24; };
    const std::uint32_t near = beam.pixels[4 * 256], far = beam.pixels[4 * 256 + 255];
    CHECK(alpha(near) >= 48 && alpha(near) <= 51 && alpha(far) < alpha(near) / 2 && alpha(far) > 0);
    CHECK((near >> 8 & 0xff) > (near & 0xff) && (near & 0xff) == (near >> 16 & 0xff));
    CHECK(alpha(glow.pixels[0]) == 0 && alpha(glow.pixels[16 * 32 + 16]) >= 48);
}

} // namespace

int main() {
    the_first_in_the_way();
    from_the_feet_to_the_head();
    a_wall_stops_it();
    the_barrel_follows_the_controller();
    the_hand_does_not_drift();
    the_strip_goes_from_one_to_the_other();
    a_faint_green();
    return test_result();
}
