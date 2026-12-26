#include "signs.hpp"

#include <uevr/API.hpp>

#define XR_USE_GRAPHICS_API_D3D11
#define XR_NO_PROTOTYPES
#include <d3d11.h>
#include <psapi.h>
#include <unknwn.h>
#include <openxr/openxr.h>
#include <openxr/openxr_loader_negotiation.h>
#include <openxr/openxr_platform.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <mutex>

namespace coc {
namespace {

using Microsoft::WRL::ComPtr;
using uevr::API;

struct Functions {
    PFN_xrEnumerateSwapchainFormats formats{};
    PFN_xrCreateSwapchain create{};
    PFN_xrDestroySwapchain destroy{};
    PFN_xrEnumerateSwapchainImages images{};
    PFN_xrAcquireSwapchainImage acquire{};
    PFN_xrWaitSwapchainImage wait{};
    PFN_xrReleaseSwapchainImage release{};
};

struct Slot {
    XrSwapchain swapchain = XR_NULL_HANDLE;
    std::vector<XrSwapchainImageD3D11KHR> images;
    std::shared_ptr<const Picture> inside; // what the swapchain holds
};

struct State {
    std::mutex giving; // of the signs only: the game thread never waits for a frame to be sent
    std::vector<Sign> signs;
    std::mutex drawing; // of all the rest
    Functions xr;
    PFN_xrEndFrame end_frame{}; // the one of the runtime
    XrSession session = XR_NULL_HANDLE;
    std::array<Slot, kMostSigns> slots;
    std::atomic<bool> failed = false;
    bool seen = false, drawn = false; // each told once in the log
};

// Never destroyed: the hook may run while the game closes.
State& state() {
    static State* const instance = new State;
    return *instance;
}

void forget(State& s, bool destroy) {
    for (Slot& slot : s.slots) {
        if (destroy && slot.swapchain && s.xr.destroy) s.xr.destroy(slot.swapchain);
        slot = {};
    }
}

bool create(State& s, Slot& slot) {
    std::uint32_t count = 0;
    if (XR_FAILED(s.xr.formats(s.session, 0, &count, nullptr)) || count == 0) return false;
    std::vector<std::int64_t> formats(count);
    if (XR_FAILED(s.xr.formats(s.session, count, &count, formats.data()))) return false;
    // The pictures have as much red as blue, so either order of the channels is right.
    std::int64_t format = 0;
    for (const std::int64_t wanted : {DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB}) {
        if (!format && std::ranges::find(formats, wanted) != formats.end()) format = wanted;
    }
    if (!format) return false;
    XrSwapchainCreateInfo info{XR_TYPE_SWAPCHAIN_CREATE_INFO};
    info.usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_SAMPLED_BIT;
    info.format = format;
    info.sampleCount = info.faceCount = info.arraySize = info.mipCount = 1;
    info.width = kWidestPicture;
    info.height = kTallestPicture;
    if (XR_FAILED(s.xr.create(s.session, &info, &slot.swapchain))) return false;
    if (XR_FAILED(s.xr.images(slot.swapchain, 0, &count, nullptr)) || count == 0) return false;
    slot.images.assign(count, {XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR});
    return XR_SUCCEEDED(s.xr.images(slot.swapchain, count, &count, reinterpret_cast<XrSwapchainImageBaseHeader*>(slot.images.data())));
}

bool fill(State& s, Slot& slot, const std::shared_ptr<const Picture>& picture) {
    if (!slot.swapchain && !create(s, slot)) return false;
    if (slot.inside == picture) return true;
    std::uint32_t index = 0;
    const XrSwapchainImageAcquireInfo acquire{XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO};
    if (XR_FAILED(s.xr.acquire(slot.swapchain, &acquire, &index)) || index >= slot.images.size()) return false;
    XrSwapchainImageWaitInfo wait{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
    wait.timeout = XR_INFINITE_DURATION;
    const bool waited = XR_SUCCEEDED(s.xr.wait(slot.swapchain, &wait));
    if (waited) {
        ID3D11Texture2D* const texture = slot.images[index].texture;
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context;
        texture->GetDevice(&device);
        device->GetImmediateContext(&context);
        const D3D11_BOX box{0, 0, 0, static_cast<UINT>(picture->width), static_cast<UINT>(picture->height), 1};
        context->UpdateSubresource(texture, 0, &box, picture->pixels.data(), static_cast<UINT>(picture->width) * 4, 0);
    }
    const XrSwapchainImageReleaseInfo release{XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO};
    if (XR_FAILED(s.xr.release(slot.swapchain, &release)) || !waited) return false;
    slot.inside = picture;
    return true;
}

XrResult XRAPI_CALL end_frame(XrSession session, const XrFrameEndInfo* info) {
    State& s = state();
    const std::scoped_lock lock(s.drawing);
    std::vector<Sign> signs;
    {
        const std::scoped_lock given(s.giving);
        signs = s.signs;
    }
    const auto* const openxr = API::get()->param()->openxr;
    if (!s.seen) {
        s.seen = true;
        API::get()->log_info("[coc2018vr] signs: frames of session %p, that of UEVR is %p", session, openxr->get_xr_session());
    }
    if (!info || info->layerCount == 0 || signs.empty() || s.failed || session != reinterpret_cast<XrSession>(openxr->get_xr_session())) {
        return s.end_frame(session, info);
    }
    if (session != s.session) {
        forget(s, false); // they went away with their session
        s.session = session;
    }
    std::array<XrCompositionLayerQuad, kMostSigns> quads{};
    std::vector<const XrCompositionLayerBaseHeader*> layers(info->layers, info->layers + info->layerCount);
    for (std::size_t i = 0; i < std::min(signs.size(), kMostSigns); ++i) {
        const Sign& sign = signs[i];
        if (!sign.picture || sign.picture->width <= 0 || sign.width <= 0) continue;
        if (!fill(s, s.slots[i], sign.picture)) {
            s.failed = true;
            API::get()->log_warn("[coc2018vr] signs: off, a picture could not be given to OpenXR");
            return s.end_frame(session, info);
        }
        XrCompositionLayerQuad& quad = quads[i];
        quad = {XR_TYPE_COMPOSITION_LAYER_QUAD};
        quad.layerFlags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
        quad.space = reinterpret_cast<XrSpace>(openxr->get_stage_space());
        quad.eyeVisibility = XR_EYE_VISIBILITY_BOTH;
        quad.subImage = {s.slots[i].swapchain, {{0, 0}, {sign.picture->width, sign.picture->height}}, 0};
        const Quat& q = sign.pose.rotation;
        const Vec3& p = sign.pose.position;
        quad.pose = {{q.x, q.y, q.z, q.w}, {p.x, p.y, p.z}};
        quad.size = {sign.width, sign.height > 0 ? sign.height : sign.width * static_cast<float>(sign.picture->height) / static_cast<float>(sign.picture->width)};
        layers.push_back(reinterpret_cast<const XrCompositionLayerBaseHeader*>(&quad));
    }
    XrFrameEndInfo ours = *info;
    ours.layerCount = static_cast<std::uint32_t>(layers.size());
    ours.layers = layers.data();
    const XrResult result = s.end_frame(session, &ours);
    if (!s.drawn) {
        s.drawn = true;
        API::get()->log_info("[coc2018vr] signs: first one given to OpenXR, %d layers, result %d", static_cast<int>(ours.layerCount), static_cast<int>(result));
    }
    return result;
}

// UEVR carries its own loader inside, so the runtime is asked: its functions are
// the ones that loader ends up calling.
PFN_xrGetInstanceProcAddr runtime_of(XrInstance instance) {
    std::array<HMODULE, 1024> modules;
    DWORD size = 0;
    if (!K32EnumProcessModules(GetCurrentProcess(), modules.data(), sizeof(modules), &size)) return nullptr;
    for (std::size_t i = 0; i < std::min<std::size_t>(size / sizeof(HMODULE), modules.size()); ++i) {
        const auto negotiate = reinterpret_cast<PFN_xrNegotiateLoaderRuntimeInterface>(reinterpret_cast<void*>(GetProcAddress(modules[i], "xrNegotiateLoaderRuntimeInterface")));
        if (!negotiate) continue;
        XrNegotiateLoaderInfo loader{XR_LOADER_INTERFACE_STRUCT_LOADER_INFO, XR_LOADER_INFO_STRUCT_VERSION, sizeof(XrNegotiateLoaderInfo),
            1, XR_CURRENT_LOADER_RUNTIME_VERSION, XR_MAKE_VERSION(1, 0, 0), XR_MAKE_VERSION(1, 0x3ff, 0xfff)};
        XrNegotiateRuntimeRequest request{XR_LOADER_INTERFACE_STRUCT_RUNTIME_REQUEST, XR_RUNTIME_INFO_STRUCT_VERSION, sizeof(XrNegotiateRuntimeRequest)};
        PFN_xrVoidFunction end{};
        // Another runtime in the process does not know this instance.
        if (XR_SUCCEEDED(negotiate(&loader, &request)) && request.getInstanceProcAddr &&
            XR_SUCCEEDED(request.getInstanceProcAddr(instance, "xrEndFrame", &end)) && end) {
            return request.getInstanceProcAddr;
        }
    }
    return nullptr;
}

template <typename Function> bool find(PFN_xrGetInstanceProcAddr runtime, XrInstance instance, const char* name, Function& result) {
    PFN_xrVoidFunction found{};
    if (XR_FAILED(runtime(instance, name, &found))) return false;
    result = reinterpret_cast<Function>(found);
    return result != nullptr;
}

} // namespace

bool start_signs() {
    const auto& api = API::get();
    State& s = state();
    Functions& xr = s.xr;
    PFN_xrEndFrame target{};
    const XrInstance instance = api->param()->vr->is_openxr() && api->param()->openxr ? reinterpret_cast<XrInstance>(api->param()->openxr->get_xr_instance()) : XR_NULL_HANDLE;
    const auto runtime = instance ? runtime_of(instance) : nullptr;
    if (!runtime || !find(runtime, instance, "xrEndFrame", target) ||
        !find(runtime, instance, "xrEnumerateSwapchainFormats", xr.formats) || !find(runtime, instance, "xrCreateSwapchain", xr.create) ||
        !find(runtime, instance, "xrDestroySwapchain", xr.destroy) || !find(runtime, instance, "xrEnumerateSwapchainImages", xr.images) ||
        !find(runtime, instance, "xrAcquireSwapchainImage", xr.acquire) || !find(runtime, instance, "xrWaitSwapchainImage", xr.wait) ||
        !find(runtime, instance, "xrReleaseSwapchainImage", xr.release)) {
        api->log_warn("[coc2018vr] signs: off, there is no OpenXR to draw them with");
        return false;
    }
    const std::scoped_lock lock(s.drawing); // the hook waits for the original
    if (api->param()->functions->register_inline_hook(reinterpret_cast<void*>(target), reinterpret_cast<void*>(&end_frame), reinterpret_cast<void**>(&s.end_frame)) < 0 || !s.end_frame) {
        api->log_warn("[coc2018vr] signs: off, the end of the frame could not be hooked");
        return false;
    }
    api->log_info("[coc2018vr] signs: on");
    return true;
}

bool signs_work() { return !state().failed; }

void show_signs(std::vector<Sign> signs) {
    State& s = state();
    const std::scoped_lock lock(s.giving);
    s.signs = std::move(signs);
}

void reset_signs() {
    State& s = state();
    const std::scoped_lock lock(s.drawing, s.giving);
    forget(s, true);
    s.signs.clear();
    s.failed = false;
}

} // namespace coc
