#include "caption.hpp"
#include "overlay.hpp"
#include "panel.hpp"

#include "check.hpp"

#include <algorithm>
#include <string>

using namespace coc;

namespace {

constexpr float kRadians = 0.0174532925f;

Quat openxr(Rotator turn) { return rotation_to_openxr(quat_from_rotator(turn)); }

// The front of a quad is its +z.
bool faces(const Pose& quad, Vec3 eye) {
    const Vec3 to = eye - quad.position;
    return dot(rotate(quad.rotation, {0, 0, 1}), to * (1 / length(to))) > 0.999f;
}

float degrees_right(const Pose& quad, Vec3 head) {
    const Vec3 to = quad.position - head;
    return std::atan2(to.x, -to.z) / kRadians;
}

Pose settle(SubtitlePlace& place, Pose head, int frames) {
    Pose quad;
    for (int i = 0; i < frames; ++i) quad = place.update(head, 1.2f, 20, 30, 1.0f / 72);
    return quad;
}

void the_subtitle() {
    SubtitlePlace place;
    const Vec3 eyes{0.1f, 1.7f, 0.2f};
    Pose quad = place.update({eyes, {}}, 1.2f, 20, 30, 0.014f);
    CHECK(close_to(quad.position.x, eyes.x));
    CHECK(close_to(quad.position.y, eyes.y - 1.2f * std::sin(20 * kRadians)));
    CHECK(close_to(quad.position.z, eyes.z - 1.2f * std::cos(20 * kRadians)));
    CHECK(faces(quad, eyes));

    // Within 30 degrees the eyes move and the text does not.
    quad = settle(place, {eyes, openxr({10, 25, 0})}, 72);
    CHECK(close_to(degrees_right(quad, eyes), 0, 0.01f));

    // Further, it comes along little by little, and all the way.
    const Pose first = place.update({eyes, openxr({0, 60, 0})}, 1.2f, 20, 30, 1.0f / 72);
    CHECK(degrees_right(first, eyes) > 0 && degrees_right(first, eyes) < 5);
    quad = settle(place, {eyes, openxr({0, 60, 0})}, 300);
    CHECK(close_to(degrees_right(quad, eyes), 60, 1.01f));
    CHECK(faces(quad, eyes));
    CHECK(close_to(quad.position.y, eyes.y - 1.2f * std::sin(20 * kRadians)));

    // Steps in the room take it along too.
    const Vec3 moved = eyes + Vec3{1, 0, -0.5f};
    quad = settle(place, {moved, openxr({0, 60, 0})}, 400);
    CHECK(close_to(length(quad.position - moved), 1.2f, 0.02f));

    // Forgotten, it comes back ahead of the head.
    place.reset();
    quad = place.update({eyes, openxr({0, -90, 0})}, 1.2f, 20, 30, 0.014f);
    CHECK(close_to(degrees_right(quad, eyes), -90, 0.01f));
}

// What is at a point of the room of UEVR is there in the world.
void a_point_of_the_world() {
    const Tracking tracking{{0.3f, 1.6f, -0.2f}, openxr({0, 35, 0}), 100};
    const CameraPose camera{{1200, -340, 90}, quat_from_rotator({12, -70, 3})};
    const Vec3 world{1400, -500, 40};
    const Vec3 stage = stage_from_world(camera, world, tracking);
    const Pose there = room_from_headset({stage, {}}, tracking);
    CHECK(length(camera.position + rotate(camera.rotation, there.position) - world) < 0.05f);

    const Pose sign{stage, facing(stage, {0, 1.7f, 0})};
    CHECK(faces(sign, {0, 1.7f, 0}));
    CHECK(close_to(rotate(sign.rotation, {1, 0, 0}).y, 0)); // upright
}

void kept_close() {
    const Tracking panel{{0, 1.6f, 0}, {}, 100};
    const Pose near{{0.2f, 1.2f, 0.1f}, {}};
    CHECK(length(kept_near(near, panel, 0.5f, 0.1f).origin - panel.origin) == 0);
    const Pose far{{2, 1.2f, -1}, openxr({0, 20, 0})};
    Tracking moved = panel;
    for (int i = 0; i < 500; ++i) moved = kept_near(far, moved, 0.5f, 1.0f / 72);
    Vec3 left = recentred(far, moved).origin - moved.origin;
    CHECK(left.x * left.x + left.z * left.z < 0.51f * 0.51f);
    CHECK(moved.origin.y == panel.origin.y);
}

std::uint32_t alpha(std::uint32_t pixel) { return pixel >> 24; }

void the_caption() {
    CHECK(draw_caption(L"", 48, 1024).width == 0);

    const Picture plain = draw_caption(L"Nao", 48, 1024), accented = draw_caption(L"Não", 48, 1024);
    CHECK(plain.width > 0 && plain.height >= 48 && plain.pixels.size() == static_cast<std::size_t>(plain.width) * plain.height);
    CHECK(accented.pixels != plain.pixels);

    // Dark and translucent around white letters, with the colour already multiplied.
    const std::uint32_t corner = plain.pixels.front();
    CHECK(alpha(corner) > 100 && alpha(corner) < 220 && (corner & 0xffffff) == 0);
    CHECK(std::ranges::count(plain.pixels, 0xffffffffu) > 20);
    CHECK(std::ranges::all_of(plain.pixels, [](std::uint32_t p) { return (p & 0xff) <= alpha(p) && (p >> 16 & 0xff) <= alpha(p); }));

    const Picture long_one = draw_caption(L"Edward Pierce: Entendido. Vou dar uma olhada pelas docas antes que escureça de vez.", 48, 640);
    CHECK(long_one.width <= 640 && long_one.height > plain.height + 40);
    // Never larger than the image that receives it.
    std::wstring endless;
    for (int i = 0; i < 300; ++i) endless += L"palavra ";
    CHECK(draw_caption(endless, 48, 1024).height <= kTallestPicture);

    const Picture dot = draw_dot(32);
    CHECK(dot.width == 32 && dot.height == 32);
    CHECK(alpha(dot.pixels.front()) == 0 && dot.pixels[16 * 32 + 16] == 0xffffffffu);
}

} // namespace

int main() {
    the_subtitle();
    a_point_of_the_world();
    kept_close();
    the_caption();
    return test_result();
}
