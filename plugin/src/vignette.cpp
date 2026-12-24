#include "vignette.hpp"

#include <d3d11_1.h>
#include <wrl/client.h>

#include <algorithm>

// Compiled from vignette.hlsl. They need the types of Windows.
#include "vignette_cover.h"
#include "vignette_darken.h"

namespace coc {
namespace {

using Microsoft::WRL::ComPtr;

constexpr float kAppears = 0.12f, kDisappears = 0.4f; // seconds
constexpr float kHold = 0.2f;
constexpr float kEdge = 15.0f; // degrees from clear to black
constexpr float kRadiansPerDegree = 0.0174532925f;

// As in vignette.hlsl.
struct Constants {
    float left, top, right, bottom;
    float clear, dark, strength, unused;
};

// The game may keep the format open, but a view needs one.
DXGI_FORMAT view_format(DXGI_FORMAT format) {
    switch (format) {
    case DXGI_FORMAT_B8G8R8A8_TYPELESS: return DXGI_FORMAT_B8G8R8A8_UNORM;
    case DXGI_FORMAT_R8G8B8A8_TYPELESS: return DXGI_FORMAT_R8G8B8A8_UNORM;
    case DXGI_FORMAT_R10G10B10A2_TYPELESS: return DXGI_FORMAT_R10G10B10A2_UNORM;
    case DXGI_FORMAT_R16G16B16A16_TYPELESS: return DXGI_FORMAT_R16G16B16A16_FLOAT;
    default: return format;
    }
}

} // namespace

float VignetteFade::update(bool moving, float seconds) {
    hold_ = moving ? kHold : hold_ - seconds;
    strength_ += hold_ > 0 ? seconds / kAppears : -seconds / kDisappears;
    return strength_ = std::clamp(strength_, 0.0f, 1.0f);
}

std::optional<EyeEdges> edges_of(const float (&projection)[4][4]) {
    const float x = projection[0][0], y = projection[1][1];
    if (x <= 0 || y <= 0) return std::nullopt;
    return EyeEdges{(-1 - projection[2][0]) / x, (1 - projection[2][0]) / x, (1 - projection[2][1]) / y, (-1 - projection[2][1]) / y};
}

struct VignettePainter::Resources {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext1> context;
    ComPtr<ID3DDeviceContextState> state; // everything below, bound
    ComPtr<ID3D11Buffer> constants;

    bool create(ID3D11Device* from) {
        device = from;
        ComPtr<ID3D11Device1> newer;
        ComPtr<ID3D11DeviceContext> immediate;
        from->GetImmediateContext(&immediate);
        if (FAILED(from->QueryInterface(IID_PPV_ARGS(&newer))) || FAILED(immediate.As(&context))) return false;

        const UINT flags = from->GetCreationFlags() & D3D11_CREATE_DEVICE_SINGLETHREADED ? D3D11_1_CREATE_DEVICE_CONTEXT_STATE_SINGLETHREADED : 0;
        const D3D_FEATURE_LEVEL level = from->GetFeatureLevel();
        const D3D11_BUFFER_DESC buffer{sizeof(Constants), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0};
        D3D11_BLEND_DESC blending{};
        blending.RenderTarget[0] = {TRUE, D3D11_BLEND_ZERO, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD, D3D11_BLEND_ZERO, D3D11_BLEND_ONE, D3D11_BLEND_OP_ADD,
                                    D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN | D3D11_COLOR_WRITE_ENABLE_BLUE};
        D3D11_RASTERIZER_DESC raster{};
        raster.FillMode = D3D11_FILL_SOLID;
        raster.CullMode = D3D11_CULL_NONE;
        const D3D11_DEPTH_STENCIL_DESC no_depth{};
        ComPtr<ID3D11VertexShader> cover;
        ComPtr<ID3D11PixelShader> darken;
        ComPtr<ID3D11BlendState> blend;
        ComPtr<ID3D11RasterizerState> rasterizer;
        ComPtr<ID3D11DepthStencilState> depth;
        if (FAILED(newer->CreateDeviceContextState(flags, &level, 1, D3D11_SDK_VERSION, __uuidof(ID3D11Device), nullptr, &state)) ||
            FAILED(from->CreateBuffer(&buffer, nullptr, &constants)) || FAILED(from->CreateBlendState(&blending, &blend)) ||
            FAILED(from->CreateRasterizerState(&raster, &rasterizer)) || FAILED(from->CreateDepthStencilState(&no_depth, &depth)) ||
            FAILED(from->CreateVertexShader(g_cover, sizeof(g_cover), nullptr, &cover)) || FAILED(from->CreatePixelShader(g_darken, sizeof(g_darken), nullptr, &darken))) {
            return false;
        }
        ComPtr<ID3DDeviceContextState> game;
        context->SwapDeviceContextState(state.Get(), &game);
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context->VSSetShader(cover.Get(), nullptr, 0);
        context->VSSetConstantBuffers(0, 1, constants.GetAddressOf());
        context->PSSetShader(darken.Get(), nullptr, 0);
        context->PSSetConstantBuffers(0, 1, constants.GetAddressOf());
        context->RSSetState(rasterizer.Get());
        context->OMSetBlendState(blend.Get(), nullptr, 0xffffffff);
        context->OMSetDepthStencilState(depth.Get(), 0);
        context->SwapDeviceContextState(game.Get(), nullptr);
        return true;
    }
};

VignettePainter::VignettePainter() = default;
VignettePainter::~VignettePainter() = default;

void VignettePainter::reset() { resources_.reset(); }

bool VignettePainter::draw(ID3D11Device* device, ID3D11Texture2D* texture, const std::array<EyeEdges, 2>& eyes, float strength, float clear_angle) {
    if (!device || !texture) return false;
    if (!resources_ || resources_->device.Get() != device) {
        resources_ = std::make_unique<Resources>();
        if (!resources_->create(device)) {
            reset();
            return false;
        }
    }
    D3D11_TEXTURE2D_DESC size;
    texture->GetDesc(&size);
    // Not kept: the game makes another texture when the resolution changes.
    const D3D11_RENDER_TARGET_VIEW_DESC desc{view_format(size.Format), D3D11_RTV_DIMENSION_TEXTURE2D, {}};
    ComPtr<ID3D11RenderTargetView> target;
    if (FAILED(device->CreateRenderTargetView(texture, &desc, &target))) return false;

    const auto& context = resources_->context;
    ComPtr<ID3DDeviceContextState> game;
    context->SwapDeviceContextState(resources_->state.Get(), &game);
    context->OMSetRenderTargets(1, target.GetAddressOf(), nullptr);
    const float width = static_cast<float>(size.Width) / 2, clear = clear_angle / 2 * kRadiansPerDegree;
    for (int eye = 0; eye < 2; ++eye) {
        const EyeEdges& edges = eyes[eye];
        const Constants values{edges.left, edges.top, edges.right, edges.bottom, clear, clear + kEdge * kRadiansPerDegree, strength, 0};
        context->UpdateSubresource(resources_->constants.Get(), 0, nullptr, &values, 0, 0);
        const D3D11_VIEWPORT viewport{width * static_cast<float>(eye), 0, width, static_cast<float>(size.Height), 0, 1};
        context->RSSetViewports(1, &viewport);
        context->Draw(3, 0);
    }
    context->OMSetRenderTargets(0, nullptr, nullptr);
    context->SwapDeviceContextState(game.Get(), nullptr);
    return true;
}

} // namespace coc
