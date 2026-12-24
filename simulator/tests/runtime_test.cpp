// Uses the simulated headset as UEVR 1.05 does, without the game: the same
// extensions, bindings, swapchains and layers. Then reads what it left on disk.
// Usage: runtime_test <manifest> <output folder> [openxr_loader.dll]
// The Khronos loader ignores XR_RUNTIME_JSON in an elevated process, so by
// default this program does the loader's work itself.
#include "image.hpp"

#include "../../plugin/tests/check.hpp"

#include <d3d11.h>
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

#define XR_USE_GRAPHICS_API_D3D11
#define XR_USE_PLATFORM_WIN32
#include <openxr/openxr.h>
#include <openxr/openxr_loader_negotiation.h>
#include <openxr/openxr_platform.h>

#include <array>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

using Microsoft::WRL::ComPtr;
using namespace coc;
namespace fs = std::filesystem;

namespace {

// Left by an earlier run, and gone before this one makes its own.
constexpr const char* kReplaced[] = {"calls.csv", "ahead-left.png", "ahead-right.png", "turned-left.png", "turned-right.png"};
constexpr int kEyeWidth = 320, kEyeHeight = 240;
constexpr const char* kScript = R"(
size 320 240
rate 100
0          head pos 0 1.7 0
0.5..0.9   head rot 90 0 0
0.5..0.9   right pos 1.2 1.2 -0.35
0.3        left trigger 0.4
0.5        left trigger 0.8
0.5..0.9   right grip 1
0.4        left stick -0.5 1
0.4        right a 1
0.6        right a 0
0.4        left menu 1
1.0        left active 0
0.2        capture ahead
1.0        capture turned
)";

// What the script above leaves out, each pressed at its own time and kept so.
struct Press {
    const char* name;
    const char* control; // in the script
    const char* path;
    double time;
};
constexpr Press kPresses[] = {
    {"x", "left x", "/user/hand/left/input/x/click", 0.1},
    {"y", "left y", "/user/hand/left/input/y/click", 0.2},
    {"b", "right b", "/user/hand/right/input/b/click", 0.3},
    {"leftstickclick", "left stickclick", "/user/hand/left/input/thumbstick/click", 0.4},
    {"rightstickclick", "right stickclick", "/user/hand/right/input/thumbstick/click", 0.5},
    {"thumbrest", "left thumbrest", "/user/hand/left/input/thumbrest/touch", 0.6},
    {"system", "right system", "/user/hand/right/input/system/click", 0.7},
    {"righttrigger", "right trigger", "/user/hand/right/input/trigger/value", 0.8},
    {"leftgrip", "left grip", "/user/hand/left/input/squeeze/value", 0.9},
};

PFN_xrGetInstanceProcAddr g_get{};
HMODULE g_runtime{}; // null when the Khronos loader is in charge
XrInstance g_instance{};
XrSession g_session{};

template <typename Function> Function get(const char* name) {
    PFN_xrVoidFunction function{};
    g_get(g_instance, name, &function);
    return reinterpret_cast<Function>(function);
}
#define XR(name) get<PFN_xr##name>("xr" #name)

std::string read_file(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

std::vector<std::string> read_lines(const fs::path& path) {
    std::istringstream stream(read_file(path));
    std::vector<std::string> lines;
    for (std::string line; std::getline(stream, line);) lines.push_back(line.substr(0, line.find('\r')));
    return lines;
}

std::vector<std::string> split(const std::string& line) {
    std::istringstream stream(line);
    std::vector<std::string> fields;
    for (std::string field; std::getline(stream, field, ',');) fields.push_back(field);
    return fields;
}

// What the system would use without XR_RUNTIME_JSON.
std::wstring system_runtime() {
    std::wstring all;
    for (const HKEY root : {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER}) {
        wchar_t value[1024]{};
        DWORD size = sizeof(value);
        RegGetValueW(root, L"SOFTWARE\\Khronos\\OpenXR\\1", L"ActiveRuntime", RRF_RT_REG_SZ, nullptr, value, &size);
        all.append(value).append(L"|");
    }
    return all;
}

// The part of the Khronos loader that matters here.
PFN_xrGetInstanceProcAddr load_runtime() {
    wchar_t manifest[MAX_PATH]{};
    if (GetEnvironmentVariableW(L"XR_RUNTIME_JSON", manifest, MAX_PATH) == 0) return nullptr;
    const std::string json = read_file(manifest);
    const auto key = json.find("\"library_path\"");
    const auto first = json.find('"', json.find(':', key)) + 1;
    std::string library = json.substr(first, json.find('"', first) - first);
    for (auto i = library.find("\\\\"); i != std::string::npos; i = library.find("\\\\", i + 1)) library.erase(i, 1);

    g_runtime = LoadLibraryW((fs::path(manifest).parent_path() / library).c_str());
    CHECK(g_runtime != nullptr);
    if (!g_runtime) return nullptr;
    const auto negotiate = reinterpret_cast<PFN_xrNegotiateLoaderRuntimeInterface>(GetProcAddress(g_runtime, "xrNegotiateLoaderRuntimeInterface"));
    CHECK(negotiate != nullptr);
    if (!negotiate) return nullptr;
    XrNegotiateLoaderInfo loader{XR_LOADER_INTERFACE_STRUCT_LOADER_INFO, XR_LOADER_INFO_STRUCT_VERSION, sizeof(XrNegotiateLoaderInfo),
                                 1, XR_CURRENT_LOADER_RUNTIME_VERSION, XR_MAKE_VERSION(1, 0, 0), XR_MAKE_VERSION(1, 0x3ff, 0xfff)};
    XrNegotiateRuntimeRequest runtime{XR_LOADER_INTERFACE_STRUCT_RUNTIME_REQUEST, XR_RUNTIME_INFO_STRUCT_VERSION, sizeof(XrNegotiateRuntimeRequest)};
    CHECK(negotiate(&loader, &runtime) == XR_SUCCESS);
    return runtime.getInstanceProcAddr;
}

void use_script(const fs::path& path, const std::string& text) {
    std::ofstream(path, std::ios::binary) << text;
    SetEnvironmentVariableW(L"COC2018VR_SIM_SCRIPT", path.c_str());
}

XrResult create_instance(std::vector<const char*> extensions) {
    XrInstanceCreateInfo info{XR_TYPE_INSTANCE_CREATE_INFO};
    strcpy_s(info.applicationInfo.applicationName, "runtime_test");
    info.applicationInfo.apiVersion = XR_MAKE_VERSION(1, 0, 0);
    info.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
    info.enabledExtensionNames = extensions.data();
    g_instance = XR_NULL_HANDLE;
    return XR(CreateInstance)(&info, &g_instance);
}

XrPath path(const std::string& text) {
    XrPath result{};
    CHECK(XR(StringToPath)(g_instance, text.c_str(), &result) == XR_SUCCESS);
    return result;
}

std::string text_of(XrPath value) {
    char text[XR_MAX_PATH_LENGTH]{};
    uint32_t size{};
    XR(PathToString)(g_instance, value, sizeof(text), &size, text);
    return text;
}

// ---------------------------------------------------------------- graphics

struct Chain {
    XrSwapchain handle{};
    std::vector<XrSwapchainImageD3D11KHR> images;
};

ComPtr<ID3D11Device> g_device;
ComPtr<ID3D11DeviceContext> g_context;

Chain create_chain(int width, int height, DXGI_FORMAT format, XrSwapchainUsageFlags usage, XrSwapchainCreateFlags flags = 0) {
    XrSwapchainCreateInfo info{XR_TYPE_SWAPCHAIN_CREATE_INFO};
    info.createFlags = flags;
    info.usageFlags = usage;
    info.format = format;
    info.width = width;
    info.height = height;
    info.sampleCount = info.faceCount = info.arraySize = info.mipCount = 1;
    Chain chain;
    CHECK(XR(CreateSwapchain)(g_session, &info, &chain.handle) == XR_SUCCESS);
    uint32_t count{};
    CHECK(XR(EnumerateSwapchainImages)(chain.handle, 0, &count, nullptr) == XR_SUCCESS);
    chain.images.resize(count, {XR_TYPE_SWAPCHAIN_IMAGE_D3D11_KHR});
    CHECK(XR(EnumerateSwapchainImages)(chain.handle, count, &count, reinterpret_cast<XrSwapchainImageBaseHeader*>(chain.images.data())) == XR_SUCCESS);
    CHECK(count == (flags & XR_SWAPCHAIN_CREATE_STATIC_IMAGE_BIT ? 1u : 3u));
    return chain;
}

// Copies the source into the next image, as UEVR does.
void submit(const Chain& chain, ID3D11Texture2D* source) {
    uint32_t index{};
    XrSwapchainImageWaitInfo wait{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};
    wait.timeout = XR_INFINITE_DURATION;
    CHECK(XR(AcquireSwapchainImage)(chain.handle, nullptr, &index) == XR_SUCCESS);
    CHECK(XR(WaitSwapchainImage)(chain.handle, &wait) == XR_SUCCESS);
    if (source) g_context->CopyResource(chain.images[index].texture, source);
    CHECK(XR(ReleaseSwapchainImage)(chain.handle, nullptr) == XR_SUCCESS);
}

// The left half in one colour and the right half in another, as 0xAARRGGBB.
ComPtr<ID3D11Texture2D> paint(int width, int height, std::uint32_t left, std::uint32_t right) {
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(width) * height);
    for (std::size_t i = 0; i < pixels.size(); ++i) pixels[i] = static_cast<int>(i % width) < width / 2 ? left : right;
    // UEVR copies from a typeless texture of the engine.
    const CD3D11_TEXTURE2D_DESC description(DXGI_FORMAT_B8G8R8A8_TYPELESS, width, height, 1, 1);
    const D3D11_SUBRESOURCE_DATA data{pixels.data(), static_cast<UINT>(width * 4), 0};
    ComPtr<ID3D11Texture2D> texture;
    CHECK(SUCCEEDED(g_device->CreateTexture2D(&description, &data, &texture)));
    return texture;
}

std::uint32_t pixel_of(const fs::path& path, float u, float v) {
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICBitmapSource> image;
    UINT width{}, height{};
    std::uint32_t pixel{};
    const bool read = SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) &&
                      SUCCEEDED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder)) &&
                      SUCCEEDED(decoder->GetFrame(0, &frame)) &&
                      SUCCEEDED(WICConvertBitmapSource(GUID_WICPixelFormat32bppBGRA, frame.Get(), &image)) &&
                      SUCCEEDED(image->GetSize(&width, &height));
    CHECK(read && width == kEyeWidth && height == kEyeHeight);
    if (!read) return 0;
    const WICRect rect{static_cast<INT>(u * width), static_cast<INT>(v * height), 1, 1};
    image->CopyPixels(&rect, 4, 4, reinterpret_cast<BYTE*>(&pixel));
    return pixel;
}

// ---------------------------------------------------------------- the parts of the test

void activation(const fs::path& directory) {
    uint32_t count{};
    CHECK(XR(EnumerateInstanceExtensionProperties)(nullptr, 0, &count, nullptr) == XR_SUCCESS);
    std::vector<XrExtensionProperties> list(count, {XR_TYPE_EXTENSION_PROPERTIES});
    CHECK(XR(EnumerateInstanceExtensionProperties)(nullptr, count, &count, list.data()) == XR_SUCCESS);
    for (const std::string wanted : {"XR_KHR_D3D11_enable", "XR_KHR_composition_layer_depth", "XR_KHR_composition_layer_cylinder"}) {
        CHECK(std::ranges::any_of(list, [&](const auto& item) { return wanted == item.extensionName; }));
    }

    use_script(directory / "bad.txt", "0 head pos 0 0 0\n1 left triger 1\n");
    CHECK(create_instance({"XR_KHR_D3D11_enable"}) == XR_ERROR_RUNTIME_FAILURE);
    // After a failure the Khronos loader unloads the runtime. The log must survive.
    if (g_runtime) {
        FreeLibrary(g_runtime);
        g_get = load_runtime();
        if (!g_get) return;
    }
    std::string script = kScript;
    for (const Press& press : kPresses) script += std::to_string(press.time) + " " + press.control + " 1\n";
    use_script(directory / "script.txt", script);
    CHECK(create_instance({"XR_KHR_vulkan_enable"}) == XR_ERROR_EXTENSION_NOT_PRESENT);
    CHECK(create_instance({"XR_KHR_D3D11_enable", "XR_KHR_composition_layer_depth", "XR_KHR_composition_layer_cylinder"}) == XR_SUCCESS);
    for (const char* name : kReplaced) CHECK(!fs::exists(directory / name));
}

void open_session() {
    XrSystemGetInfo system_info{XR_TYPE_SYSTEM_GET_INFO};
    system_info.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
    XrSystemId system{};
    CHECK(XR(GetSystem)(g_instance, &system_info, &system) == XR_SUCCESS);

    std::array<XrViewConfigurationView, 2> views{{{XR_TYPE_VIEW_CONFIGURATION_VIEW}, {XR_TYPE_VIEW_CONFIGURATION_VIEW}}};
    uint32_t count{};
    CHECK(XR(EnumerateViewConfigurationViews)(g_instance, system, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, 2, &count, views.data()) == XR_SUCCESS);
    CHECK(count == 2 && views[0].recommendedImageRectWidth == kEyeWidth && views[1].recommendedImageRectHeight == kEyeHeight);

    // Software rendering, so that the test does not depend on the graphics card
    // and also runs in the session of a Windows service.
    CHECK(SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
                                      &g_device, nullptr, &g_context)));
    XrGraphicsBindingD3D11KHR binding{XR_TYPE_GRAPHICS_BINDING_D3D11_KHR};
    binding.device = g_device.Get();
    XrSessionCreateInfo info{XR_TYPE_SESSION_CREATE_INFO};
    info.next = &binding;
    info.systemId = system;
    CHECK(XR(CreateSession)(g_instance, &info, &g_session) == XR_ERROR_GRAPHICS_REQUIREMENTS_CALL_MISSING);
    XrGraphicsRequirementsD3D11KHR requirements{XR_TYPE_GRAPHICS_REQUIREMENTS_D3D11_KHR};
    CHECK(XR(GetD3D11GraphicsRequirementsKHR)(g_instance, system, &requirements) == XR_SUCCESS);
    CHECK(XR(CreateSession)(g_instance, &info, &g_session) == XR_SUCCESS);
}

XrSpace reference_space(XrReferenceSpaceType type) {
    XrReferenceSpaceCreateInfo info{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
    info.referenceSpaceType = type;
    info.poseInReferenceSpace.orientation.w = 1;
    XrSpace space{};
    CHECK(XR(CreateReferenceSpace)(g_session, &info, &space) == XR_SUCCESS);
    return space;
}

struct Input {
    XrActionSet set{};
    std::array<XrPath, 2> hands{};
    std::map<std::string, XrAction> actions;
    std::array<XrSpace, 2> grips{};

    void create() {
        hands = {path("/user/hand/left"), path("/user/hand/right")};
        XrActionSetCreateInfo set_info{XR_TYPE_ACTION_SET_CREATE_INFO};
        strcpy_s(set_info.actionSetName, "defaultopenxr");
        strcpy_s(set_info.localizedActionSetName, "Default");
        CHECK(XR(CreateActionSet)(g_instance, &set_info, &set) == XR_SUCCESS);

        // As in UEVR: triggers are buttons bound to the parent path, and "*"
        // stands for each hand.
        const struct { const char* name; XrActionType type; const char* path; } wanted[] = {
            {"grippose", XR_ACTION_TYPE_POSE_INPUT, "/user/hand/*/input/grip/pose"},
            {"trigger", XR_ACTION_TYPE_BOOLEAN_INPUT, "/user/hand/*/input/trigger"},
            {"squeeze", XR_ACTION_TYPE_FLOAT_INPUT, "/user/hand/*/input/squeeze"},
            {"joystick", XR_ACTION_TYPE_VECTOR2F_INPUT, "/user/hand/*/input/thumbstick"},
            {"abuttonright", XR_ACTION_TYPE_BOOLEAN_INPUT, "/user/hand/right/input/a/click"},
            {"abuttontouchright", XR_ACTION_TYPE_BOOLEAN_INPUT, "/user/hand/right/input/a/touch"},
            {"systembutton", XR_ACTION_TYPE_BOOLEAN_INPUT, "/user/hand/left/input/menu/click"},
            {"haptic", XR_ACTION_TYPE_VIBRATION_OUTPUT, "/user/hand/*/output/haptic"},
        };
        std::vector<XrActionSuggestedBinding> bindings;
        const auto add = [&](const char* name, XrActionType type, const std::string& text) {
            XrActionCreateInfo info{XR_TYPE_ACTION_CREATE_INFO};
            strcpy_s(info.actionName, name);
            strcpy_s(info.localizedActionName, name);
            info.actionType = type;
            info.countSubactionPaths = 2;
            info.subactionPaths = hands.data();
            XrAction action{};
            CHECK(XR(CreateAction)(set, &info, &action) == XR_SUCCESS);
            actions[name] = action;
            const auto star = text.find('*');
            if (star == std::string::npos) bindings.push_back({action, path(text)});
            else for (const char* hand : {"left", "right"}) bindings.push_back({action, path(std::string(text).replace(star, 1, hand))});
        };
        for (const auto& item : wanted) add(item.name, item.type, item.path);
        for (const Press& press : kPresses) add(press.name, XR_ACTION_TYPE_BOOLEAN_INPUT, press.path);

        XrInteractionProfileSuggestedBinding suggested{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
        suggested.interactionProfile = path("/interaction_profiles/oculus/touch_controller");
        // UEVR tries every path on every controller and keeps those that work.
        bindings.push_back({actions["abuttonright"], path("/user/hand/right/input/x/click")});
        suggested.countSuggestedBindings = static_cast<uint32_t>(bindings.size());
        suggested.suggestedBindings = bindings.data();
        CHECK(XR(SuggestInteractionProfileBindings)(g_instance, &suggested) == XR_ERROR_PATH_UNSUPPORTED);
        --suggested.countSuggestedBindings;
        CHECK(XR(SuggestInteractionProfileBindings)(g_instance, &suggested) == XR_SUCCESS);

        for (int i = 0; i < 2; ++i) {
            XrActionSpaceCreateInfo space{XR_TYPE_ACTION_SPACE_CREATE_INFO};
            space.action = actions["grippose"];
            space.subactionPath = hands[i];
            space.poseInActionSpace.orientation.w = 1;
            CHECK(XR(CreateActionSpace)(g_session, &space, &grips[i]) == XR_SUCCESS);
        }
        XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
        attach.countActionSets = 1;
        attach.actionSets = &set;
        CHECK(XR(AttachSessionActionSets)(g_session, &attach) == XR_SUCCESS);
    }

    XrResult sync() const {
        const XrActiveActionSet active{set, XR_NULL_PATH};
        XrActionsSyncInfo info{XR_TYPE_ACTIONS_SYNC_INFO};
        info.countActiveActionSets = 1;
        info.activeActionSets = &active;
        return XR(SyncActions)(g_session, &info);
    }

    XrActionStateGetInfo query(const char* name, int hand) const {
        XrActionStateGetInfo info{XR_TYPE_ACTION_STATE_GET_INFO};
        info.action = actions.at(name);
        info.subactionPath = hands[hand];
        return info;
    }

    XrActionStateBoolean button(const char* name, int hand) const {
        const auto info = query(name, hand);
        XrActionStateBoolean state{XR_TYPE_ACTION_STATE_BOOLEAN};
        CHECK(XR(GetActionStateBoolean)(g_session, &info, &state) == XR_SUCCESS);
        return state;
    }

    void vibrate(int hand, float amplitude, XrDuration duration) const {
        XrHapticActionInfo info{XR_TYPE_HAPTIC_ACTION_INFO};
        info.action = actions.at("haptic");
        info.subactionPath = hands[hand];
        XrHapticVibration vibration{XR_TYPE_HAPTIC_VIBRATION};
        vibration.amplitude = amplitude;
        vibration.duration = duration;
        vibration.frequency = 160;
        CHECK(XR(ApplyHapticFeedback)(g_session, &info, reinterpret_cast<XrHapticBaseHeader*>(&vibration)) == XR_SUCCESS);
    }
};

struct Seen {
    int frames{}, a_presses{};
    double trigger_on{}, a_on{}, a_off{}, left_gone{}, a_touch{};
    std::array<double, std::size(kPresses)> presses{};
    bool grip_halfway{}, stick{}, menu{};
    XrSessionState state{};
    std::string profile;
};

// Follows the events like UEVR, for as long as the script lasts.
Seen run(const Input& input) {
    const XrSpace local = reference_space(XR_REFERENCE_SPACE_TYPE_LOCAL);
    const XrSpace stage = reference_space(XR_REFERENCE_SPACE_TYPE_STAGE);
    const XrSpace head = reference_space(XR_REFERENCE_SPACE_TYPE_VIEW);

    // One image for both eyes, side by side, like the Native Stereo of UEVR.
    constexpr XrSwapchainUsageFlags color = XR_SWAPCHAIN_USAGE_SAMPLED_BIT | XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;
    const Chain eyes = create_chain(kEyeWidth * 2, kEyeHeight, DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, color);
    const Chain dummy = create_chain(4, 4, DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, color, XR_SWAPCHAIN_CREATE_STATIC_IMAGE_BIT);
    const Chain panel = create_chain(64, 64, DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, color);
    const Chain depth = create_chain(kEyeWidth * 2, kEyeHeight, DXGI_FORMAT_D32_FLOAT_S8X24_UINT,
                                     XR_SWAPCHAIN_USAGE_SAMPLED_BIT | XR_SWAPCHAIN_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | XR_SWAPCHAIN_USAGE_MUTABLE_FORMAT_BIT);
    const auto eyes_picture = paint(kEyeWidth * 2, kEyeHeight, 0xffff0000, 0xff00ff00);
    const auto panel_picture = paint(64, 64, 0xff0000ff, 0xff0000ff);
    submit(dummy, nullptr);

    Seen seen;
    XrTime start{};
    bool running = false;
    const ULONGLONG give_up = GetTickCount64() + 20000;
    while (GetTickCount64() < give_up) {
        XrEventDataBuffer event{XR_TYPE_EVENT_DATA_BUFFER};
        while (XR(PollEvent)(g_instance, &event) == XR_SUCCESS) {
            if (event.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) {
                seen.state = reinterpret_cast<XrEventDataSessionStateChanged&>(event).state;
                if (seen.state == XR_SESSION_STATE_READY) {
                    XrSessionBeginInfo begin{XR_TYPE_SESSION_BEGIN_INFO};
                    begin.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                    CHECK(XR(BeginSession)(g_session, &begin) == XR_SUCCESS);
                    running = true;
                }
            }
            event = {XR_TYPE_EVENT_DATA_BUFFER};
        }
        if (!running) continue;

        XrFrameState frame{XR_TYPE_FRAME_STATE};
        CHECK(XR(WaitFrame)(g_session, nullptr, &frame) == XR_SUCCESS);
        if (seen.frames == 0) start = frame.predictedDisplayTime;
        const double time = static_cast<double>(frame.predictedDisplayTime - start) / 1e9;
        CHECK(XR(BeginFrame)(g_session, nullptr) == XR_SUCCESS);

        if (seen.state == XR_SESSION_STATE_FOCUSED) {
            CHECK(input.sync() == XR_SUCCESS);
            if (seen.trigger_on == 0 && input.button("trigger", 0).currentState) seen.trigger_on = time;
            const auto a = input.button("abuttonright", 1);
            CHECK(!input.button("abuttonright", 0).isActive);
            if (a.currentState && a.changedSinceLastSync) seen.a_on = time, ++seen.a_presses;
            if (!a.currentState && a.changedSinceLastSync) seen.a_off = time;
            if (seen.a_touch == 0 && input.button("abuttontouchright", 1).currentState) seen.a_touch = time;
            for (std::size_t i = 0; i < std::size(kPresses); ++i) {
                const int hand = std::string_view(kPresses[i].path).starts_with("/user/hand/left") ? 0 : 1;
                if (seen.presses[i] == 0 && input.button(kPresses[i].name, hand).currentState) seen.presses[i] = time;
            }
            seen.menu |= input.button("systembutton", 0).currentState == XR_TRUE;
            if (seen.left_gone == 0 && !input.button("trigger", 0).isActive) {
                seen.left_gone = time;
                input.vibrate(0, 0.25f, 50'000'000);
                input.vibrate(1, 1.0f, XR_MIN_HAPTIC_DURATION);
            }
            XrActionStateFloat grip{XR_TYPE_ACTION_STATE_FLOAT};
            const auto grip_query = input.query("squeeze", 1);
            CHECK(XR(GetActionStateFloat)(g_session, &grip_query, &grip) == XR_SUCCESS);
            seen.grip_halfway |= grip.currentState > 0.3f && grip.currentState < 0.7f;
            XrActionStateVector2f stick{XR_TYPE_ACTION_STATE_VECTOR2F};
            const auto stick_query = input.query("joystick", 0);
            CHECK(XR(GetActionStateVector2f)(g_session, &stick_query, &stick) == XR_SUCCESS);
            seen.stick |= stick.currentState.x == -0.5f && stick.currentState.y == 1.0f;
            XrInteractionProfileState profile{XR_TYPE_INTERACTION_PROFILE_STATE};
            CHECK(XR(GetCurrentInteractionProfile)(g_session, input.hands[0], &profile) == XR_SUCCESS);
            seen.profile = text_of(profile.interactionProfile);
        }

        XrViewLocateInfo locate{XR_TYPE_VIEW_LOCATE_INFO};
        locate.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
        locate.displayTime = frame.predictedDisplayTime;
        locate.space = local;
        XrViewState view_state{XR_TYPE_VIEW_STATE};
        std::array<XrView, 2> views{{{XR_TYPE_VIEW}, {XR_TYPE_VIEW}}};
        uint32_t count{};
        CHECK(XR(LocateViews)(g_session, &locate, &view_state, 2, &count, views.data()) == XR_SUCCESS);

        std::array<XrCompositionLayerDepthInfoKHR, 2> depths{};
        std::array<XrCompositionLayerProjectionView, 2> projections{}, dummies{};
        for (int eye = 0; eye < 2; ++eye) {
            depths[eye] = {XR_TYPE_COMPOSITION_LAYER_DEPTH_INFO_KHR};
            depths[eye].subImage = {depth.handle, {{eye * kEyeWidth, 0}, {kEyeWidth, kEyeHeight}}, 0};
            depths[eye].maxDepth = 1;
            projections[eye] = {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW, &depths[eye], views[eye].pose, views[eye].fov,
                                {eyes.handle, {{eye * kEyeWidth, 0}, {kEyeWidth, kEyeHeight}}, 0}};
            dummies[eye] = {XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW, nullptr, views[eye].pose, views[eye].fov, {dummy.handle, {{eye * 2, 0}, {2, 4}}, 0}};
        }
        const XrCompositionLayerProjection back{XR_TYPE_COMPOSITION_LAYER_PROJECTION, nullptr, 0, local, 2, dummies.data()};
        const XrCompositionLayerProjection world{XR_TYPE_COMPOSITION_LAYER_PROJECTION, nullptr, 0, local, 2, projections.data()};
        XrCompositionLayerQuad quad{XR_TYPE_COMPOSITION_LAYER_QUAD};
        quad.space = local;
        quad.subImage = {panel.handle, {{0, 0}, {64, 64}}, 0};
        quad.pose = {{0, 0, 0, 1}, {0, 0, -2}};
        quad.size = {1, 1};
        XrCompositionLayerCylinderKHR cylinder{XR_TYPE_COMPOSITION_LAYER_CYLINDER_KHR};
        cylinder.space = local;
        cylinder.subImage = quad.subImage;
        // Around the player, seen only after turning: a strip 60 degrees wide, on the right.
        cylinder.pose = {{0, -0.70710678f, 0, 0.70710678f}, {0, 0, 0}};
        cylinder.radius = 2;
        cylinder.centralAngle = 1.0472f;
        cylinder.aspectRatio = 4;
        const XrCompositionLayerBaseHeader* layers[] = {
            reinterpret_cast<const XrCompositionLayerBaseHeader*>(&back), reinterpret_cast<const XrCompositionLayerBaseHeader*>(&world),
            reinterpret_cast<const XrCompositionLayerBaseHeader*>(&quad), reinterpret_cast<const XrCompositionLayerBaseHeader*>(&cylinder)};
        XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO};
        end.displayTime = frame.predictedDisplayTime;
        end.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
        if (frame.shouldRender) {
            submit(eyes, eyes_picture.Get());
            submit(panel, panel_picture.Get());
            submit(depth, nullptr);
            end.layerCount = 4;
            end.layers = layers;
            if (seen.frames == 20) {
                // A frame that a headset would refuse is refused here too.
                projections[1].subImage.imageRect.offset.x += 1;
                CHECK(XR(EndFrame)(g_session, &end) == XR_ERROR_SWAPCHAIN_RECT_INVALID);
                projections[1].subImage.imageRect.offset.x -= 1;
            }
        }
        CHECK(XR(EndFrame)(g_session, &end) == XR_SUCCESS);
        ++seen.frames;
        if (time > 1.3) break;
    }
    CHECK(XR(EndFrame)(g_session, nullptr) == XR_ERROR_VALIDATION_FAILURE);
    CHECK(XR(BeginFrame)(g_session, nullptr) == XR_ERROR_CALL_ORDER_INVALID);

    // Poses can be asked for any moment, so these do not depend on the clock.
    const auto locate = [&](XrSpace space, XrSpace base, double time, XrSpaceVelocity* velocity = nullptr) {
        XrSpaceLocation location{XR_TYPE_SPACE_LOCATION, velocity};
        CHECK(XR(LocateSpace)(space, base, start + static_cast<XrTime>(time * 1e9), &location) == XR_SUCCESS);
        return location;
    };
    const auto is_near = [](XrVector3f a, Vec3 b, float tolerance) { return length(Vec3{a.x, a.y, a.z} - b) < tolerance; };
    CHECK(is_near(locate(head, stage, 0).pose.position, {0, 1.7f, 0}, 1e-3f));
    CHECK(is_near(locate(head, local, 0).pose.position, {}, 1e-3f));
    const auto turned = locate(head, local, 1.2).pose.orientation;
    CHECK(length(rotate({turned.x, turned.y, turned.z, turned.w}, {0, 0, -1}) - Vec3{1, 0, 0}) < 1e-3f);
    CHECK(is_near(locate(input.grips[1], stage, 0.1).pose.position, {0.2f, 1.2f, -0.35f}, 1e-3f));
    CHECK(is_near(locate(input.grips[1], stage, 1.2).pose.position, {1.2f, 1.2f, -0.35f}, 1e-3f));
    // One metre and a quarter turn, in 0.4 s.
    XrSpaceVelocity velocity{XR_TYPE_SPACE_VELOCITY};
    locate(input.grips[1], stage, 0.7, &velocity);
    CHECK(velocity.velocityFlags != 0 && is_near(velocity.linearVelocity, {2.5f, 0, 0}, 0.05f));
    locate(head, stage, 0.7, &velocity);
    CHECK(is_near(velocity.angularVelocity, {0, -3.927f, 0}, 0.05f));
    CHECK(locate(input.grips[0], stage, 0.1).locationFlags != 0);
    CHECK(locate(input.grips[0], stage, 1.2).locationFlags == 0);

    XrViewLocateInfo view_info{XR_TYPE_VIEW_LOCATE_INFO};
    view_info.viewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
    view_info.displayTime = start;
    view_info.space = head;
    XrViewState view_state{XR_TYPE_VIEW_STATE};
    std::array<XrView, 2> views{{{XR_TYPE_VIEW}, {XR_TYPE_VIEW}}};
    uint32_t count{};
    CHECK(XR(LocateViews)(g_session, &view_info, &view_state, 2, &count, views.data()) == XR_SUCCESS);
    CHECK(count == 2 && close_to(views[1].pose.position.x - views[0].pose.position.x, 0.063f));
    CHECK(views[0].fov.angleLeft < -views[0].fov.angleRight && close_to(views[1].fov.angleRight, -views[0].fov.angleLeft));
    return seen;
}

void check_input(const Seen& seen) {
    // The clock of the machine decides the exact frame, so the limits are wide.
    const auto around = [](double time, double expected) { return time > expected - 0.05 && time < expected + 0.15; };
    CHECK(seen.state == XR_SESSION_STATE_FOCUSED);
    CHECK(seen.profile == "/interaction_profiles/oculus/touch_controller");
    CHECK(around(seen.trigger_on, 0.5));
    CHECK(seen.a_presses == 1 && around(seen.a_on, 0.4) && around(seen.a_off, 0.6) && around(seen.a_touch, 0.4));
    CHECK(around(seen.left_gone, 1.0));
    CHECK(seen.grip_halfway && seen.stick && seen.menu);
    for (std::size_t i = 0; i < std::size(kPresses); ++i) {
        const bool on_time = around(seen.presses[i], kPresses[i].time);
        if (!on_time) std::printf("%s at %.3f s\n", kPresses[i].control, seen.presses[i]);
        CHECK(on_time);
    }
    std::printf("%d frames; trigger %.3f s, A %.3f to %.3f s, left hand gone %.3f s\n", seen.frames, seen.trigger_on, seen.a_on, seen.a_off, seen.left_gone);
}

void check_files(const fs::path& directory, const Seen& seen) {
    // Straight ahead is off the middle, because each eye sees further outwards.
    constexpr float left_u = 1.1503683f / 2.1503683f, right_u = 1.0f / 2.1503683f, v = 1.1106125f / 2.3023661f;
    CHECK(pixel_of(directory / "ahead-left.png", 0.05f, 0.05f) == 0xffff0000);
    CHECK(pixel_of(directory / "ahead-right.png", 0.05f, 0.05f) == 0xff00ff00);
    CHECK(pixel_of(directory / "ahead-left.png", left_u, v) == 0xff0000ff);
    CHECK(pixel_of(directory / "ahead-right.png", right_u, v) == 0xff0000ff);
    // After turning, the flat panel is gone and the low, wide one is ahead.
    CHECK(pixel_of(directory / "turned-left.png", left_u, v) == 0xff0000ff);
    CHECK(pixel_of(directory / "turned-left.png", left_u, v - 0.09f) == 0xffff0000);
    CHECK(pixel_of(directory / "ahead-left.png", left_u, v - 0.09f) == 0xff0000ff);

    const std::string log = read_file(directory / "headset.log");
    for (const char* expected : {"ERROR script bad.txt, line 2: unknown control", "xrCreateSession -> XR_SUCCESS", "session state FOCUSED",
                                 "ERROR xrEndFrame -> XR_ERROR_SWAPCHAIN_RECT_INVALID: layer 1, right eye", "xrCreateSwapchain -> XR_SUCCESS: 640x240 format 91",
                                 "layers: projection projection quad cylinder", "wrote ahead-left.png, 320x240", "script finished", "xrDestroySession -> XR_SUCCESS"}) {
        const bool found = log.find(expected) != std::string::npos;
        if (!found) std::printf("missing in the log: %s\n", expected);
        CHECK(found);
    }

    const auto calls = read_file(directory / "calls.csv");
    CHECK(calls.starts_with("function,calls,errors"));
    CHECK(calls.find("xrEndFrame," + std::to_string(seen.frames + 2) + ",2") != std::string::npos);

    const auto frames = read_lines(directory / "frames.csv");
    CHECK(static_cast<int>(frames.size()) == seen.frames + 1);
    CHECK(!frames.empty() && frames[0] == "frame,time_s,interval_ms,wait_ms,missed,layers");
    double total = 0, missed = 0;
    for (std::size_t i = 2; i < frames.size(); ++i) {
        const auto fields = split(frames[i]);
        CHECK(fields.size() == 6);
        if (fields.size() == 6) total += std::stod(fields[2]), missed += std::stod(fields[4]);
    }
    // 10 ms per refresh, whether or not the machine kept up with every one.
    const double refresh = total / (static_cast<double>(frames.size()) - 2 + missed);
    CHECK(refresh > 9.0 && refresh < 11.0);
    std::printf("%.2f ms per refresh, %.0f missed\n", refresh, missed);

    const auto haptics = read_lines(directory / "haptics.csv");
    CHECK(haptics.size() == 3 && haptics[0] == "time_s,hand,amplitude,duration_ms,frequency_hz");
    CHECK(haptics.size() == 3 && haptics[1].ends_with(",left,0.250,50.000000,160.0"));
    CHECK(haptics.size() == 3 && haptics[2].ends_with(",right,1.000,min,160.0"));
}

// A second script in the same session, as when the game is kept open.
void follow_next_script(const fs::path& directory) {
    const fs::path out = directory / "next", next = directory / "next.txt";
    fs::remove_all(out);
    std::ofstream(directory / "second.txt", std::ios::binary) << "0 head pos 0 1.2 0\n0 head rot 90 0 0\n0.3 right a 1\n";
    const auto number = reinterpret_cast<int (*)()>(GetProcAddress(GetModuleHandleW(L"coc2018vr_headset.dll"), "coc2018vr_script_number"));
    const auto time = reinterpret_cast<double (*)()>(GetProcAddress(GetModuleHandleW(L"coc2018vr_headset.dll"), "coc2018vr_script_time"));
    CHECK(number && time);
    if (!number || !time) return;
    const int before = number();
    const XrSpace local = reference_space(XR_REFERENCE_SPACE_TYPE_LOCAL), stage = reference_space(XR_REFERENCE_SPACE_TYPE_STAGE);
    const auto start_of_local = [&](XrTime at) {
        XrSpaceLocation location{XR_TYPE_SPACE_LOCATION};
        CHECK(XR(LocateSpace)(local, stage, at, &location) == XR_SUCCESS);
        return location.pose;
    };
    XrPosef first{}, last{};
    bool running = false, asked = false, finished = false;
    double restarted = -1;
    const ULONGLONG give_up = GetTickCount64() + 20000;
    while (!finished && GetTickCount64() < give_up) {
        XrEventDataBuffer event{XR_TYPE_EVENT_DATA_BUFFER};
        while (XR(PollEvent)(g_instance, &event) == XR_SUCCESS) {
            if (event.type == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED &&
                reinterpret_cast<XrEventDataSessionStateChanged&>(event).state == XR_SESSION_STATE_READY) {
                XrSessionBeginInfo begin{XR_TYPE_SESSION_BEGIN_INFO};
                begin.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                CHECK(XR(BeginSession)(g_session, &begin) == XR_SUCCESS);
                running = true;
            }
            event = {XR_TYPE_EVENT_DATA_BUFFER};
        }
        if (!running) continue;
        XrFrameState frame{XR_TYPE_FRAME_STATE};
        CHECK(XR(WaitFrame)(g_session, nullptr, &frame) == XR_SUCCESS);
        CHECK(XR(BeginFrame)(g_session, nullptr) == XR_SUCCESS);
        XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO};
        end.displayTime = frame.predictedDisplayTime;
        end.environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
        CHECK(XR(EndFrame)(g_session, &end) == XR_SUCCESS);
        last = start_of_local(frame.predictedDisplayTime);
        if (!asked) {
            first = last;
            std::ofstream(next, std::ios::binary) << (directory / "second.txt").string() << "\n" << out.string() << "\nrequests.txt\n";
            asked = true;
        }
        if (restarted < 0 && number() != before) restarted = time();
        finished = read_file(out / "headset.log").find("script finished") != std::string::npos;
    }
    CHECK(finished && number() == before + 1);
    CHECK(restarted >= 0 && restarted < 0.3);
    CHECK(!fs::exists(next));
    // The app keeps the origin it was given, wherever the new script puts the head.
    CHECK(close_to(first.position.y, last.position.y) && close_to(first.orientation.y, last.orientation.y));
    wchar_t requests[64]{};
    GetEnvironmentVariableW(L"COC2018VR_EXPLORE", requests, 64);
    CHECK(std::wstring(requests) == L"requests.txt");
    CHECK(read_file(out / "headset.log").find("script second.txt") != std::string::npos);
    CHECK(read_lines(out / "frames.csv").size() > 10);
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const fs::path directory = fs::absolute(argv[2]);
    fs::create_directories(directory);
    for (const char* name : kReplaced) std::ofstream(directory / name) << "stale";
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const std::wstring before = system_runtime();

    SetEnvironmentVariableW(L"XR_RUNTIME_JSON", fs::absolute(argv[1]).c_str());
    SetEnvironmentVariableW(L"COC2018VR_SIM_OUT", directory.c_str());
    SetEnvironmentVariableW(L"COC2018VR_SIM_NEXT", (directory / "next.txt").c_str());
    fs::remove(directory / "next.txt");
    if (argc > 3) {
        const HMODULE loader = LoadLibraryA(argv[3]);
        CHECK(loader != nullptr);
        g_get = loader ? reinterpret_cast<PFN_xrGetInstanceProcAddr>(GetProcAddress(loader, "xrGetInstanceProcAddr")) : nullptr;
    } else {
        g_get = load_runtime();
    }
    CHECK(g_get != nullptr);
    if (!g_get) return test_result();

    activation(directory);
    if (!g_instance) return test_result();
    open_session();
    if (!g_session) return test_result();
    Input input;
    input.create();
    const Seen seen = run(input);
    CHECK(XR(DestroySession)(g_session) == XR_SUCCESS);
    CHECK(XR(DestroyInstance)(g_instance) == XR_SUCCESS);

    check_input(seen);
    check_files(directory, seen);
    CHECK(create_instance({"XR_KHR_D3D11_enable", "XR_KHR_composition_layer_depth", "XR_KHR_composition_layer_cylinder"}) == XR_SUCCESS);
    open_session();
    if (g_session) follow_next_script(directory);
    CHECK(system_runtime() == before);
    if (g_failures > 0) std::printf("files in %s\n", argv[2]);
    return test_result();
}
