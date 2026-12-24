#include "caption.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>

namespace coc {
namespace {

constexpr std::uint32_t kBox = 160; // alpha of the dark behind the text
constexpr UINT kLayout = DT_CENTER | DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL;

// A bitmap that GDI writes to and that can be read, with the font selected.
class Canvas {
public:
    explicit Canvas(int font_pixels) : context_(CreateCompatibleDC(nullptr)) {
        font_ = CreateFontW(-font_pixels, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                            CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        old_font_ = SelectObject(context_, font_);
    }
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;
    ~Canvas() {
        if (bitmap_) SelectObject(context_, old_bitmap_), DeleteObject(bitmap_);
        SelectObject(context_, old_font_);
        DeleteObject(font_);
        DeleteDC(context_);
    }

    HDC context() const { return context_; }

    // Black, from the top row down.
    const std::uint32_t* open(int width, int height) {
        BITMAPINFO info{};
        info.bmiHeader = {sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
        void* bits{};
        bitmap_ = CreateDIBSection(context_, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (bitmap_) old_bitmap_ = SelectObject(context_, bitmap_);
        return static_cast<const std::uint32_t*>(bits);
    }

private:
    HDC context_;
    HFONT font_{};
    HBITMAP bitmap_{};
    HGDIOBJ old_font_{}, old_bitmap_{};
};

} // namespace

Picture draw_caption(std::wstring_view text, int font_pixels, int max_width) {
    if (text.empty() || font_pixels <= 0) return {};
    const int across = font_pixels / 2, down = font_pixels / 4; // of the box, around the text
    Canvas canvas(font_pixels);
    const int length = static_cast<int>(text.size());
    RECT needed{0, 0, std::min(max_width, kWidestPicture) - 2 * across, 0};
    DrawTextW(canvas.context(), text.data(), length, &needed, kLayout | DT_CALCRECT);
    const int width = std::min<int>(needed.right + 2 * across, std::min(max_width, kWidestPicture));
    const int height = std::min<int>(needed.bottom + 2 * down, kTallestPicture);
    const std::uint32_t* const drawn = canvas.open(width, height);
    if (!drawn) return {};
    SetBkMode(canvas.context(), TRANSPARENT);
    SetTextColor(canvas.context(), RGB(255, 255, 255));
    RECT inside{across, down, width - across, height - down};
    DrawTextW(canvas.context(), text.data(), length, &inside, kLayout);
    GdiFlush();

    Picture picture{width, height, std::vector<std::uint32_t>(static_cast<std::size_t>(width) * height)};
    for (std::size_t i = 0; i < picture.pixels.size(); ++i) {
        const std::uint32_t letter = drawn[i] >> 8 & 0xff; // how much of the pixel it covers
        const std::uint32_t alpha = letter + (kBox * (255 - letter) + 127) / 255;
        picture.pixels[i] = alpha << 24 | letter * 0x010101;
    }
    return picture;
}

Picture draw_dot(int size) {
    Picture picture{size, size, std::vector<std::uint32_t>(static_cast<std::size_t>(size) * size)};
    const float middle = static_cast<float>(size) / 2;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float away = std::hypot(static_cast<float>(x) + 0.5f - middle, static_cast<float>(y) + 0.5f - middle) / middle;
            picture.pixels[static_cast<std::size_t>(y) * size + x] = away < 0.6f ? 0xffffffff : away < 1 ? kBox << 24 : 0;
        }
    }
    return picture;
}

} // namespace coc
