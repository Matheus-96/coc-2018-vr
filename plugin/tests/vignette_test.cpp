// The fade of the vignette, and its drawing on a software D3D11 device.
#include "vignette.hpp"

#include "check.hpp"

#include <windows.h>
#include <d3d11.h>
#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <vector>

using namespace coc;
using Microsoft::WRL::ComPtr;

namespace {

constexpr float kFrame = 1.0f / 72;
constexpr UINT kEye = 200; // pixels, wide and high

float fade_for(VignetteFade& fade, bool moving, float seconds) {
    float strength = 0;
    for (float time = 0; time < seconds; time += kFrame) strength = fade.update(moving, kFrame);
    return strength;
}

void fades() {
    VignetteFade fade;
    CHECK(fade_for(fade, false, 1) == 0);
    const float first = fade.update(true, kFrame);
    CHECK(first > 0 && first < 0.3f); // it does not blink
    CHECK(fade_for(fade, true, 0.5f) == 1);
    CHECK(fade_for(fade, false, 0.1f) == 1); // a gap between two movements
    CHECK(fade_for(fade, false, 1) == 0);

    // A step of the view lasts one frame, and is seen all the same.
    fade.update(true, kFrame);
    CHECK(fade_for(fade, false, 0.15f) > 0.9f);
    CHECK(fade_for(fade, false, 1) == 0);
}

void finds_the_edges_of_an_eye() {
    // As UEVR fills it: rows, with what is ahead in the third.
    const float left = -1.4f, right = 0.9f, top = 1.1f, bottom = -1.3f;
    const float projection[4][4]{{2 / (right - left), 0, 0, 0}, {0, 2 / (top - bottom), 0, 0}, {-(right + left) / (right - left), -(top + bottom) / (top - bottom), 0, 1}, {0, 0, 10, 0}};
    const auto edges = edges_of(projection);
    CHECK(edges.has_value());
    CHECK(edges && close_to(edges->left, left) && close_to(edges->right, right) && close_to(edges->top, top) && close_to(edges->bottom, bottom));
    const float empty[4][4]{}; // before the headset starts
    CHECK(!edges_of(empty));
}

struct Screen {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11Texture2D> texture;

    explicit Screen(DXGI_FORMAT format, UINT flags = 0) {
        CHECK(SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context)));
        const std::vector<std::uint32_t> white(kEye * 2 * kEye, 0xffffffff);
        const D3D11_SUBRESOURCE_DATA data{white.data(), kEye * 2 * 4, 0};
        const D3D11_TEXTURE2D_DESC desc{kEye * 2, kEye, 1, 1, format, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, 0};
        CHECK(SUCCEEDED(device->CreateTexture2D(&desc, &data, &texture)));
    }

    std::vector<std::uint32_t> read() const {
        D3D11_TEXTURE2D_DESC desc;
        texture->GetDesc(&desc);
        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = 0;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture2D> copy;
        CHECK(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &copy)));
        context->CopyResource(copy.Get(), texture.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        CHECK(SUCCEEDED(context->Map(copy.Get(), 0, D3D11_MAP_READ, 0, &mapped)));
        std::vector<std::uint32_t> pixels(kEye * 2 * kEye);
        for (UINT y = 0; y < kEye; ++y) std::copy_n(reinterpret_cast<const std::uint32_t*>(static_cast<const std::byte*>(mapped.pData) + y * mapped.RowPitch), kEye * 2, &pixels[y * kEye * 2]);
        context->Unmap(copy.Get(), 0);
        return pixels;
    }
};

int brightness(const std::vector<std::uint32_t>& pixels, UINT x, UINT y) { return pixels[y * kEye * 2 + x] & 0xff; }

// Each eye sees further to its own side, so straight ahead is not in its middle.
constexpr std::array<EyeEdges, 2> kEyes{EyeEdges{-1.5f, 0.5f, 1, -1}, EyeEdges{-0.5f, 1.5f, 1, -1}};
constexpr UINT kAheadLeft = 150, kAheadRight = kEye + 50;

void draws_around_what_is_ahead(DXGI_FORMAT format, UINT flags) {
    const Screen screen(format, flags);
    VignettePainter painter;
    CHECK(painter.draw(screen.device.Get(), screen.texture.Get(), kEyes, 1, 60));
    const auto pixels = screen.read();
    for (const UINT ahead : {kAheadLeft, kAheadRight}) {
        CHECK(brightness(pixels, ahead, 100) == 255);
        // 25 degrees up is clear, and 45 is not.
        CHECK(brightness(pixels, ahead, 100 - 46) == 255);
        CHECK(brightness(pixels, ahead, 1) < 128);
    }
    CHECK(brightness(pixels, 2, 100) == 0); // 55 degrees aside
    CHECK(brightness(pixels, 2 * kEye - 3, 100) == 0);
    // Both eyes see the same edge in the same direction.
    for (UINT x = kAheadLeft - 45; x < kAheadLeft + 45; ++x) CHECK(std::abs(brightness(pixels, x, 40) - brightness(pixels, x - kAheadLeft + kAheadRight, 40)) <= 1);
    CHECK((pixels[2] >> 24) == 0xff); // the other programs may use the alpha
}

void half_strength_and_none() {
    const Screen screen(DXGI_FORMAT_B8G8R8A8_UNORM);
    VignettePainter painter;
    CHECK(painter.draw(screen.device.Get(), screen.texture.Get(), kEyes, 0.5f, 60));
    CHECK(std::abs(brightness(screen.read(), 2, 100) - 128) <= 1);
}

// The game does not know that something else was drawn.
void leaves_the_state_of_the_game() {
    const Screen screen(DXGI_FORMAT_B8G8R8A8_UNORM);
    const D3D11_VIEWPORT before{1, 2, 3, 4, 0, 1};
    screen.context->RSSetViewports(1, &before);
    screen.context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    ComPtr<ID3D11RenderTargetView> target, now;
    CHECK(SUCCEEDED(screen.device->CreateRenderTargetView(screen.texture.Get(), nullptr, &target)));
    screen.context->OMSetRenderTargets(1, target.GetAddressOf(), nullptr);

    VignettePainter painter;
    for (int i = 0; i < 2; ++i) CHECK(painter.draw(screen.device.Get(), screen.texture.Get(), kEyes, 1, 60));

    UINT count = 1;
    D3D11_VIEWPORT after{};
    screen.context->RSGetViewports(&count, &after);
    D3D11_PRIMITIVE_TOPOLOGY topology;
    screen.context->IAGetPrimitiveTopology(&topology);
    screen.context->OMGetRenderTargets(1, &now, nullptr);
    ComPtr<ID3D11VertexShader> shader;
    screen.context->VSGetShader(&shader, nullptr, nullptr);
    CHECK(count == 1 && after == before && topology == D3D11_PRIMITIVE_TOPOLOGY_LINELIST && now == target && !shader);
}

void another_device_and_a_bad_texture() {
    VignettePainter painter;
    CHECK(!painter.draw(nullptr, nullptr, kEyes, 1, 60));
    for (int i = 0; i < 2; ++i) {
        const Screen screen(DXGI_FORMAT_B8G8R8A8_UNORM);
        CHECK(painter.draw(screen.device.Get(), screen.texture.Get(), kEyes, 1, 60));
        CHECK(brightness(screen.read(), 2, 100) == 0);
    }
    const Screen screen(DXGI_FORMAT_B8G8R8A8_UNORM);
    const D3D11_TEXTURE2D_DESC desc{8, 8, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, 0};
    ComPtr<ID3D11Texture2D> texture;
    CHECK(SUCCEEDED(screen.device->CreateTexture2D(&desc, nullptr, &texture)));
    CHECK(!painter.draw(screen.device.Get(), texture.Get(), kEyes, 1, 60));
}

} // namespace

int main() {
    fades();
    finds_the_edges_of_an_eye();
    draws_around_what_is_ahead(DXGI_FORMAT_B8G8R8A8_UNORM, 0);
    draws_around_what_is_ahead(DXGI_FORMAT_B8G8R8A8_TYPELESS, D3D11_CREATE_DEVICE_SINGLETHREADED);
    draws_around_what_is_ahead(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, 0);
    half_strength_and_none();
    leaves_the_state_of_the_game();
    another_device_and_a_bad_texture();
    return test_result();
}
