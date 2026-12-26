#include "aim.hpp"

#include <algorithm>
#include <cmath>

namespace coc {
namespace {

constexpr int kBeamWidth = 256, kBeamHeight = 8, kGlowSize = 32; // pixels
constexpr float kFarEnd = 0.35f; // of the opacity at the muzzle
// As much red as blue: signs.cpp may swap them.
constexpr float kRed = 0.4f, kGreen = 1.0f; // of light, not sRGB

std::uint32_t light(float alpha) {
    alpha = std::clamp(alpha, 0.0f, 1.0f);
    const auto part = [&](float amount) { return static_cast<std::uint32_t>(std::lround(255 * std::pow(amount * alpha, 1 / 2.2f))); };
    const std::uint32_t red = part(kRed);
    return static_cast<std::uint32_t>(std::lround(255 * alpha)) << 24 | red << 16 | part(kGreen) << 8 | red;
}

} // namespace

Aimed aimed_at(Vec3 muzzle, Vec3 ahead, const std::vector<Standing>& all, float wall, float units_per_meter) {
    const float radius = kBodyRadius * units_per_meter;
    Aimed result{std::nullopt, muzzle + ahead * wall};
    // The wall may be the body itself, that blocks the view at its skin.
    float closest = wall + radius;
    for (std::size_t i = 0; i < all.size(); ++i) {
        const Vec3 up = all[i].head - all[i].feet, from = muzzle - all[i].feet;
        const float tall = dot(up, up);
        const float lean = dot(ahead, up), across = tall - lean * lean;
        // Where on the body the line passes closest, and then where on the line.
        const float body = across > 1e-4f ? std::clamp((dot(from, up) - dot(from, ahead) * lean) / across, 0.0f, 1.0f) : 1.0f;
        const Vec3 there = all[i].feet + up * body;
        const float along = dot(there - muzzle, ahead);
        const float aside = length(muzzle + ahead * along - there);
        if (along <= 0 || aside > radius) continue;
        const float skin = std::max(0.0f, along - std::sqrt(radius * radius - aside * aside));
        if (skin >= closest) continue;
        closest = skin;
        result = {i, muzzle + ahead * skin};
    }
    return result;
}

Quat hand_for(Quat aim, Quat barrel_in_hand) {
    // The barrel is measured from this same hand, one image later: an error in the
    // length would grow with every image.
    const Quat hand = aim * inverse(barrel_in_hand);
    const float size = std::sqrt(hand.x * hand.x + hand.y * hand.y + hand.z * hand.z + hand.w * hand.w);
    return {hand.x / size, hand.y / size, hand.z / size, hand.w / size};
}

Strip strip_between(Vec3 from, Vec3 to, Vec3 eye) {
    const Vec3 middle = (from + to) * 0.5f, along = unit(to - from);
    const Vec3 to_eye = eye - middle;
    Vec3 front = unit(to_eye - along * dot(to_eye, along));
    if (length(front) < 0.5f) front = unit(cross(along, std::fabs(along.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}));
    return {{middle, quat_from_axes(along, cross(front, along))}, length(to - from)};
}

Picture draw_beam(float opacity) {
    Picture picture{kBeamWidth, kBeamHeight, std::vector<std::uint32_t>(static_cast<std::size_t>(kBeamWidth) * kBeamHeight)};
    for (int y = 0; y < kBeamHeight; ++y) {
        const float aside = std::fabs((static_cast<float>(y) + 0.5f) / kBeamHeight * 2 - 1);
        for (int x = 0; x < kBeamWidth; ++x) {
            const float far = static_cast<float>(x) / (kBeamWidth - 1);
            picture.pixels[static_cast<std::size_t>(y) * kBeamWidth + x] = light(opacity * (1 - aside * aside) * (1 + far * (kFarEnd - 1)));
        }
    }
    return picture;
}

Picture draw_glow(float opacity) {
    Picture picture{kGlowSize, kGlowSize, std::vector<std::uint32_t>(static_cast<std::size_t>(kGlowSize) * kGlowSize)};
    constexpr float middle = kGlowSize / 2.0f;
    for (int y = 0; y < kGlowSize; ++y) {
        for (int x = 0; x < kGlowSize; ++x) {
            const float away = std::hypot(static_cast<float>(x) + 0.5f - middle, static_cast<float>(y) + 0.5f - middle) / middle;
            picture.pixels[static_cast<std::size_t>(y) * kGlowSize + x] = light(opacity * std::max(0.0f, 1 - away * away));
        }
    }
    return picture;
}

} // namespace coc
