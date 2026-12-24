#include "image.hpp"

#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

using Microsoft::WRL::ComPtr;

namespace coc::sim {
namespace {

using Color = std::array<float, 4>; // blue, green, red, alpha, from 0 to 255

struct Point {
    float u{}, v{}; // from 0 to 1, from the top left corner
};

Color texel(const Image& image, int x, int y) {
    x = std::clamp(x, 0, image.width - 1);
    y = std::clamp(y, 0, image.height - 1);
    const std::uint32_t pixel = image.pixels[static_cast<std::size_t>(y) * image.width + x];
    Color color;
    for (int i = 0; i < 4; ++i) color[i] = static_cast<float>(pixel >> (8 * i) & 0xff);
    return color;
}

// Bilinear, so that text in a panel stays readable.
Color sample(const Image& image, Point point) {
    const float x = point.u * image.width - 0.5f;
    const float y = point.v * image.height - 0.5f;
    const float left = std::floor(x), top = std::floor(y);
    const int column = static_cast<int>(left), row = static_cast<int>(top);
    const Color a = texel(image, column, row), b = texel(image, column + 1, row);
    const Color c = texel(image, column, row + 1), d = texel(image, column + 1, row + 1);
    Color result;
    for (int i = 0; i < 4; ++i) {
        const float upper = a[i] + (b[i] - a[i]) * (x - left);
        const float lower = c[i] + (d[i] - c[i]) * (x - left);
        result[i] = upper + (lower - upper) * (y - top);
    }
    return result;
}

// Where a ray, given in the space of the layer, meets the front of the panel.
std::optional<Point> hit(const Layer& layer, Vec3 origin, Vec3 direction) {
    float across{}, up{};
    if (layer.shape == Layer::Shape::quad) {
        if (origin.z <= 0 || direction.z >= 0) return std::nullopt;
        const Vec3 point = origin + direction * (-origin.z / direction.z);
        across = point.x;
        up = point.y;
    } else {
        // The panel is seen from inside the cylinder, around the vertical axis.
        const bool infinite = layer.radius == 0.0f;
        const float radius = infinite ? 1.0f : layer.radius;
        if (infinite) origin = {};
        const float a = direction.x * direction.x + direction.z * direction.z;
        const float b = origin.x * direction.x + origin.z * direction.z;
        const float c = origin.x * origin.x + origin.z * origin.z - radius * radius;
        const float root = b * b - a * c;
        if (a <= 0 || root < 0) return std::nullopt;
        const float distance = (std::sqrt(root) - b) / a;
        if (distance <= 0) return std::nullopt;
        const Vec3 point = origin + direction * distance;
        across = std::atan2(point.x, -point.z) * radius;
        up = point.y;
    }
    const Point point{across / layer.width + 0.5f, 0.5f - up / layer.height};
    if (point.u < 0 || point.u > 1 || point.v < 0 || point.v > 1) return std::nullopt;
    return point;
}

} // namespace

Pose operator*(const Pose& a, const Pose& b) {
    return {a.orientation * b.orientation, a.position + rotate(a.orientation, b.position)};
}

Pose inverse(const Pose& pose) {
    const Quat back = inverse(pose.orientation);
    return {back, rotate(back, pose.position) * -1.0f};
}

Image compose(const EyeView& view, const std::vector<Layer>& layers) {
    Image result{view.width, view.height, {}};
    result.pixels.assign(static_cast<std::size_t>(view.width) * view.height, 0xff000000);

    for (const Layer& layer : layers) {
        const Pose eye = inverse(layer.pose) * view.pose;
        for (int y = 0; y < view.height; ++y) {
            const float v = (y + 0.5f) / view.height;
            for (int x = 0; x < view.width; ++x) {
                const float u = (x + 0.5f) / view.width;
                std::optional<Point> point = Point{u, v};
                if (layer.shape != Layer::Shape::projection) {
                    const Vec3 ray{std::lerp(view.fov.left, view.fov.right, u), std::lerp(view.fov.up, view.fov.down, v), -1.0f};
                    point = hit(layer, eye.position, rotate(eye.orientation, ray));
                }
                if (!point) continue;

                const Color color = sample(layer.image, *point);
                const float alpha = layer.blended ? color[3] / 255.0f : 1.0f;
                const float strength = layer.blended && !layer.premultiplied ? alpha : 1.0f;
                std::uint32_t& pixel = result.pixels[static_cast<std::size_t>(y) * view.width + x];
                std::uint32_t blended = 0xff000000;
                for (int i = 0; i < 3; ++i) {
                    const float behind = static_cast<float>(pixel >> (8 * i) & 0xff);
                    const float value = std::clamp(color[i] * strength + behind * (1 - alpha), 0.0f, 255.0f);
                    blended |= static_cast<std::uint32_t>(value + 0.5f) << (8 * i);
                }
                pixel = blended;
            }
        }
    }
    return result;
}

bool write_png(const std::filesystem::path& path, const Image& image) {
    std::vector<BYTE> bytes;
    bytes.reserve(image.pixels.size() * 3);
    for (const std::uint32_t pixel : image.pixels) {
        for (int i = 0; i < 3; ++i) bytes.push_back(static_cast<BYTE>(pixel >> (8 * i)));
    }

    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool written = [&] {
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapEncoder> encoder;
        ComPtr<IWICBitmapFrameEncode> frame;
        WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
        const UINT stride = static_cast<UINT>(image.width) * 3;
        return SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) &&
               SUCCEEDED(factory->CreateStream(&stream)) &&
               SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
               SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
               SUCCEEDED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) &&
               SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) &&
               SUCCEEDED(frame->SetSize(image.width, image.height)) && SUCCEEDED(frame->SetPixelFormat(&format)) &&
               format == GUID_WICPixelFormat24bppBGR &&
               SUCCEEDED(frame->WritePixels(image.height, stride, static_cast<UINT>(bytes.size()), bytes.data())) &&
               SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
    }();
    if (SUCCEEDED(com)) CoUninitialize();
    return written;
}

} // namespace coc::sim
