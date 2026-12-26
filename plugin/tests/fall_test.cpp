#include "fall.hpp"

#include "check.hpp"

using namespace coc;

namespace {

constexpr float kFrame = 1 / 72.0f;

// A floor at this height, and a wall at this X, for a ball.
Cast room(float floor, float wall = 1e6f) {
    return [=](Vec3 from, Vec3 to, float radius) -> std::optional<Hit> {
        std::optional<Hit> hit;
        float first = 1;
        const auto test = [&](float start, float end, float limit, Vec3 normal) {
            if (end >= limit) return;
            const float part = start <= limit ? 0 : (start - limit) / (start - end);
            if (part <= first) first = part, hit = Hit{from + (to - from) * part, normal};
        };
        test(from.z, to.z, floor + radius, {0, 0, 1});
        test(-from.x, -to.x, -wall + radius, {-1, 0, 0});
        return hit;
    };
}

int frames_until_rest(Fall& fall, const Cast& cast) {
    int frames = 0;
    while (!fall.rests() && frames < 2000) fall.step(kFrame, 100, cast), ++frames;
    return frames;
}

void falls_and_rests_on_a_side() {
    Fall fall;
    const Solid solid{{0, 0, -15}, 5, {0, 1, 0}};
    const Cast cast = room(0);
    fall.start({{0, 0, 120}, {}}, {}, solid, {0, 0, 130}, cast);
    CHECK(close_to(fall.centre().z, 105) && close_to(fall.pose().position.z, 120));
    fall.step(kFrame, 100, cast);
    CHECK(fall.centre().z < 105 && !fall.rests());
    const float seconds = static_cast<float>(frames_until_rest(fall, cast)) * kFrame;
    CHECK(seconds > 0.4f && seconds < 3); // one metre takes 0.45 s, and then it bounces
    CHECK(fall.rests() && close_to(fall.centre().z, 5, 0.3f));
    CHECK(std::fabs(rotate(fall.pose().rotation, {0, 1, 0}).z) > 0.99f);
    const Vec3 there = fall.centre();
    fall.step(kFrame, 100, cast);
    CHECK(length(fall.centre() - there) == 0);
}

void hits_the_walls() {
    Fall fall;
    const Cast cast = room(0, 50);
    fall.start({{0, 0, 100}, {}}, {400, 0, 0}, {}, {0, 0, 130}, cast);
    float furthest = 0;
    for (int i = 0; i < 600 && !fall.rests(); ++i) {
        fall.step(kFrame, 100, cast);
        furthest = std::fmax(furthest, fall.centre().x);
    }
    CHECK(fall.rests() && furthest > 45 && furthest <= 47 && fall.centre().x < 47);
}

void a_hand_inside_a_wall_does_not_lose_it() {
    Fall fall;
    fall.start({{80, 0, 100}, {}}, {300, 0, 0}, {}, {0, 0, 100}, room(0, 50));
    CHECK(fall.centre().x < 50);
}

void a_slow_frame_does_not_throw_it() {
    Fall fall;
    fall.start({{0, 0, 100}, {}}, {}, {}, {0, 0, 100}, room(0));
    fall.step(10, 100, room(-1e6f));
    CHECK(fall.centre().z > 90);
}

} // namespace

int main() {
    falls_and_rests_on_a_side();
    hits_the_walls();
    a_hand_inside_a_wall_does_not_lose_it();
    a_slow_frame_does_not_throw_it();
    return test_result();
}
