#include "image.hpp"

#include "../../plugin/tests/check.hpp"

using namespace coc;
using namespace coc::sim;

namespace {

constexpr std::uint32_t kBlack = 0xff000000, kRed = 0xffff0000, kGreen = 0xff00ff00, kBlue = 0xff0000ff;

Image filled(std::uint32_t color) { return {2, 2, std::vector<std::uint32_t>(4, color)}; }

// 90 degrees wide and high, so the edge of the view is as far aside as ahead.
EyeView view_from(Pose pose) { return {pose, {-1, 1, 1, -1}, 100, 100}; }

std::uint32_t at(const Image& image, int x, int y) { return image.pixels[y * image.width + x]; }

Layer quad(std::uint32_t color, Vec3 position, float width, float height) {
    Layer layer;
    layer.shape = Layer::Shape::quad;
    layer.image = filled(color);
    layer.pose.position = position;
    layer.width = width;
    layer.height = height;
    return layer;
}

Quat turned(float yaw) { return rotation_to_openxr(quat_from_rotator({.yaw = yaw})); }

void quads() {
    // 1 m wide and 0.5 m high, 1 m ahead and 0.5 m to the right.
    const auto layers = std::vector{quad(kBlue, {0.5f, 0, -1}, 1, 0.5f)};
    const Image image = compose(view_from({}), layers);
    CHECK(at(image, 48, 50) == kBlack && at(image, 52, 50) == kBlue && at(image, 98, 50) == kBlue);
    CHECK(at(image, 75, 36) == kBlack && at(image, 75, 39) == kBlue && at(image, 75, 60) == kBlue && at(image, 75, 63) == kBlack);

    CHECK(at(compose(view_from({turned(90), {}}), layers), 50, 50) == kBlack);
    // From behind, a panel cannot be seen.
    CHECK(at(compose(view_from({turned(180), {0.5f, 0, -2}}), layers), 50, 50) == kBlack);
}

void cylinders() {
    // Half a turn around the eye, 1 m away and 1 m high.
    Layer layer = quad(kGreen, {}, 3.14159f, 1);
    layer.shape = Layer::Shape::cylinder;
    layer.radius = 1;
    layer.angle = 3.14159f;
    for (const float radius : {1.0f, 0.0f}) {
        layer.radius = radius;
        const Image ahead = compose(view_from({}), {layer});
        CHECK(at(ahead, 50, 50) == kGreen && at(ahead, 1, 50) == kGreen && at(ahead, 50, 22) == kBlack && at(ahead, 50, 28) == kGreen);
        // At 45 degrees the wall is as far as ahead, so it looks lower in the picture.
        CHECK(at(ahead, 1, 18) == kGreen || at(ahead, 1, 28) == kGreen);
        CHECK(at(compose(view_from({turned(80), {}}), {layer}), 50, 50) == kGreen);
        CHECK(at(compose(view_from({turned(100), {}}), {layer}), 50, 50) == kBlack);
    }
}

void blending() {
    Layer background;
    background.shape = Layer::Shape::projection;
    background.image = filled(kRed);
    Layer panel = quad(0x800000ff, {0, 0, -1}, 1, 1);
    CHECK(at(compose(view_from({}), {background, panel}), 50, 50) == kBlue);
    panel.blended = true;
    CHECK(at(compose(view_from({}), {background, panel}), 50, 50) == 0xff7f0080);
    panel.premultiplied = true;
    CHECK(at(compose(view_from({}), {background, panel}), 50, 50) == 0xff7f00ff);
    CHECK(at(compose(view_from({}), {background, panel}), 5, 5) == kRed);
}

} // namespace

int main() {
    quads();
    cylinders();
    blending();
    return test_result();
}
