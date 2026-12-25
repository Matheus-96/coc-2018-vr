// The images of what the mod writes in the room.
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace coc {

inline constexpr int kWidestPicture = 1024, kTallestPicture = 512;

struct Picture {
    int width{}, height{};
    std::vector<std::uint32_t> pixels; // 0xAARRGGBB, sRGB, the colour already times the alpha
};

// White text, centred, over a dark translucent box. Empty for no text.
Picture draw_caption(std::wstring_view text, int font_pixels, int max_width);
// A white dot with a dark rim.
Picture draw_dot(int size);

} // namespace coc
