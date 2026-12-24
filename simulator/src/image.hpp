// Builds what an eye sees from the layers of a frame, and saves it.
#pragma once

#include "script.hpp"

#include <cstdint>
#include <filesystem>
#include <vector>

namespace coc::sim {

struct Image {
    int width{}, height{};
    std::vector<std::uint32_t> pixels; // 0xAARRGGBB, encoded as sRGB
};

// Tangents of the angles, as seen from the eye: left and down are negative.
struct Fov {
    float left{}, right{}, up{}, down{};
};

struct EyeView {
    Pose pose;
    Fov fov;
    int width{}, height{};
};

struct Layer {
    enum class Shape { projection, quad, cylinder };

    Shape shape{};
    Image image;
    bool blended{};       // uses the alpha of the image, instead of covering everything
    bool premultiplied{}; // the colour already includes the alpha
    // The rest is not used by a projection, which fills the view.
    Pose pose;
    float width{}, height{};   // metres; for a cylinder, width is measured along the arc
    float radius{}, angle{};   // cylinder only. A radius of zero is infinitely far.
};

Pose operator*(const Pose& a, const Pose& b); // applies b first
Pose inverse(const Pose& pose);

// Layers go from back to front. Colours are blended as stored, not in linear
// light, so translucent parts are slightly darker than in a headset.
Image compose(const EyeView& view, const std::vector<Layer>& layers);

bool write_png(const std::filesystem::path& path, const Image& image);

} // namespace coc::sim
