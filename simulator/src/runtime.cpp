// An OpenXR runtime without a headset: what the app asks for comes from a
// script, and what the app sends is written to disk. See docs/headset-simulado.md.
#include "image.hpp"
#include "recorder.hpp"
#include "script.hpp"

#include <d3d11.h>
#include <dxgi1_2.h>
#include <windows.h>
#include <wrl/client.h>

#define XR_USE_GRAPHICS_API_D3D11
#define XR_USE_PLATFORM_WIN32
#include <openxr/openxr.h>
#include <openxr/openxr_loader_negotiation.h>
#include <openxr/openxr_platform.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

using Microsoft::WRL::ComPtr;

namespace coc::sim {
namespace {

constexpr const char* kExtensions[] = {
    XR_KHR_D3D11_ENABLE_EXTENSION_NAME,
    XR_KHR_COMPOSITION_LAYER_DEPTH_EXTENSION_NAME,
    XR_KHR_COMPOSITION_LAYER_CYLINDER_EXTENSION_NAME,
};
constexpr XrSystemId kSystem = 1;
constexpr std::uint32_t kMaxTextureSize = 16384;
constexpr std::uint32_t kMaxLayers = 16;
constexpr std::uint32_t kImagesPerSwapchain = 3;
constexpr float kEyeDistance = 0.063f;
// Tangents that a Quest 2 reported through Virtual Desktop, on 2026-12-23.
constexpr Fov kLeftFov{-1.1503683f, 1.0f, 1.1106125f, -1.1917536f};
constexpr const char* kTouchProfile = "/interaction_profiles/oculus/touch_controller";
constexpr const char* kHandPaths[] = {"/user/hand/left", "/user/hand/right"};

struct Component {
    std::string_view path;
    Control control;
    XrActionType type;
    bool left = true, right = true;
    int axis = 0;
};

constexpr Component kComponents[] = {
    {"/input/x/click", Control::lower_button, XR_ACTION_TYPE_BOOLEAN_INPUT, true, false},
    {"/input/y/click", Control::upper_button, XR_ACTION_TYPE_BOOLEAN_INPUT, true, false},
    {"/input/menu/click", Control::menu, XR_ACTION_TYPE_BOOLEAN_INPUT, true, false},
    {"/input/x/touch", Control::lower_touch, XR_ACTION_TYPE_BOOLEAN_INPUT, true, false},
    {"/input/y/touch", Control::upper_touch, XR_ACTION_TYPE_BOOLEAN_INPUT, true, false},
    {"/input/a/click", Control::lower_button, XR_ACTION_TYPE_BOOLEAN_INPUT, false, true},
    {"/input/b/click", Control::upper_button, XR_ACTION_TYPE_BOOLEAN_INPUT, false, true},
    {"/input/system/click", Control::menu, XR_ACTION_TYPE_BOOLEAN_INPUT, false, true},
    {"/input/a/touch", Control::lower_touch, XR_ACTION_TYPE_BOOLEAN_INPUT, false, true},
    {"/input/b/touch", Control::upper_touch, XR_ACTION_TYPE_BOOLEAN_INPUT, false, true},
    {"/input/trigger/value", Control::trigger, XR_ACTION_TYPE_FLOAT_INPUT},
    {"/input/trigger/touch", Control::trigger_touch, XR_ACTION_TYPE_BOOLEAN_INPUT},
    {"/input/squeeze/value", Control::grip, XR_ACTION_TYPE_FLOAT_INPUT},
    {"/input/thumbstick", Control::stick, XR_ACTION_TYPE_VECTOR2F_INPUT},
    {"/input/thumbstick/x", Control::stick, XR_ACTION_TYPE_FLOAT_INPUT, true, true, 0},
    {"/input/thumbstick/y", Control::stick, XR_ACTION_TYPE_FLOAT_INPUT, true, true, 1},
    {"/input/thumbstick/click", Control::stick_click, XR_ACTION_TYPE_BOOLEAN_INPUT},
    {"/input/thumbstick/touch", Control::stick_touch, XR_ACTION_TYPE_BOOLEAN_INPUT},
    {"/input/thumbrest/touch", Control::thumbrest_touch, XR_ACTION_TYPE_BOOLEAN_INPUT},
    {"/input/aim/pose", Control::position, XR_ACTION_TYPE_POSE_INPUT},
    {"/input/grip/pose", Control::position, XR_ACTION_TYPE_POSE_INPUT},
    {"/output/haptic", Control::count, XR_ACTION_TYPE_VIBRATION_OUTPUT},
};

struct Source {
    Hand hand{};
    const Component* component{};
    XrPath path{};
};

struct ActionState {
    XrVector2f value{};
    bool active{}, changed{};
    XrTime changed_at{};
};

struct Action {
    std::uint64_t set{};
    std::string name;
    XrActionType type{};
    std::vector<XrPath> hands; // empty when the app does not tell the hands apart
    std::vector<Source> sources;
    ActionState states[3]; // left, right, and both together
};

struct ActionSet {
    std::string name;
    bool attached{};
};

struct Space {
    std::optional<XrReferenceSpaceType> reference; // empty for a space that follows a hand
    std::uint64_t action{};
    XrPath hand{};
    Pose offset;
};

struct Swapchain {
    XrSwapchainCreateInfo info{};
    std::vector<ComPtr<ID3D11Texture2D>> images;
    std::deque<std::uint32_t> acquired; // oldest first
    bool waited{};                      // for the oldest
    std::uint32_t next{};
    std::optional<std::uint32_t> released; // the latest
};

struct Session {
    std::uint64_t handle{};
    ComPtr<ID3D11Device> device;
    XrSessionState state = XR_SESSION_STATE_IDLE;
    bool running{}, attached{}, profile_announced{};
    bool waited{}, begun{}; // xrWaitFrame without xrBeginFrame yet, and xrBeginFrame without xrEndFrame yet
    std::int64_t refresh{}, missed{};
    double wait_ms{};
    XrTime ended{};
};

struct Runtime {
    std::mutex mutex;
    std::condition_variable_any frame_begun;
    std::unique_ptr<Recorder> recorder;
    Script script;
    std::optional<XrTime> started; // when the time of the script began
    std::size_t next_capture{};
    bool script_finished{};
    std::optional<Pose> home; // where the head was when the app started
    int script_number{}; // how many scripts came before
    XrTime looked_for_next{};
    std::vector<std::thread> writers;

    std::uint64_t next_handle = 0x1000;
    std::uint64_t instance{};
    bool requirements_read{};
    std::vector<std::string> extensions;
    std::vector<std::string> paths; // the handle of a path is its position, from 1
    std::deque<XrEventDataBuffer> events;
    std::optional<Session> session;
    std::map<std::uint64_t, ActionSet> action_sets;
    std::map<std::uint64_t, Action> actions;
    std::map<std::uint64_t, Space> spaces;
    std::map<std::uint64_t, Swapchain> swapchains;

    std::vector<CallCount> counts;
    XrTime counts_written{};
};

// Never destroyed: when the process ends, Windows has already killed the
// threads that a destructor would wait for.
Runtime& g = *new Runtime;

// About the call in progress, for the log.
thread_local std::string t_detail;

XrResult fail(XrResult result, std::string reason) {
    t_detail = std::move(reason);
    return result;
}

template <typename Handle> std::uint64_t id(Handle handle) { return (std::uint64_t)handle; }
template <typename Handle> Handle handle(std::uint64_t value) { return (Handle)value; }

template <typename Map, typename Handle> auto* find(Map& map, Handle key) {
    const auto it = map.find(id(key));
    return it == map.end() ? nullptr : &it->second;
}

bool is_session(XrSession session) { return g.session && id(session) == g.session->handle; }

#define REQUIRE(condition, result, reason) \
    if (!(condition)) return fail(result, reason)
#define REQUIRE_INSTANCE(instance) REQUIRE(g.instance && id(instance) == g.instance, XR_ERROR_HANDLE_INVALID, "instance")
#define REQUIRE_SESSION(session) REQUIRE(is_session(session), XR_ERROR_HANDLE_INVALID, "session")

// ---------------------------------------------------------------- time

XrTime now() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

double script_time(XrTime time) { return !g.started || time < *g.started ? 0.0 : static_cast<double>(time - *g.started) / 1e9; }

void sleep_until(XrTime time) {
    // The normal timer can be late by a whole frame.
    static const HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    const XrTime left = time - now();
    if (left <= 0) return;
    LARGE_INTEGER due;
    due.QuadPart = -(left / 100);
    if (timer && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, INFINITE);
    else Sleep(static_cast<DWORD>(left / 1000000));
}

// ---------------------------------------------------------------- poses

XrPosef to_xr(const Pose& p) {
    return {{p.orientation.x, p.orientation.y, p.orientation.z, p.orientation.w}, {p.position.x, p.position.y, p.position.z}};
}

Pose from_xr(const XrPosef& p) {
    return {{p.orientation.x, p.orientation.y, p.orientation.z, p.orientation.w}, {p.position.x, p.position.y, p.position.z}};
}

bool is_valid(const XrPosef& p) {
    const auto& q = p.orientation;
    const float size = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    return std::fabs(size - 1.0f) < 0.02f && std::isfinite(p.position.x + p.position.y + p.position.z);
}

const char* path_text(XrPath path) { return path >= 1 && path <= g.paths.size() ? g.paths[path - 1].c_str() : nullptr; }

std::optional<Hand> hand_of(XrPath path) {
    const char* text = path_text(path);
    if (text && std::string_view(text) == kHandPaths[0]) return Hand::left;
    if (text && std::string_view(text) == kHandPaths[1]) return Hand::right;
    return std::nullopt;
}

const char* hand_name(Hand hand) { return hand == Hand::left ? "left" : "right"; }

// The hand a space follows, or nothing when it is not bound or is switched off.
std::optional<Hand> followed_hand(const Space& space, double time) {
    const Action* action = find(g.actions, space.action);
    const auto wanted = hand_of(space.hand);
    if (!action || !g.session || !g.session->attached) return std::nullopt;
    for (const Source& source : action->sources) {
        if (wanted && source.hand != *wanted) continue;
        if (g.script.value(source.hand, Control::active, time)[0] > 0) return source.hand;
    }
    return std::nullopt;
}

// Where a space is in the room, or nothing when it cannot be located.
std::optional<Pose> locate(const Space& space, XrTime time) {
    const double seconds = script_time(time);
    if (!space.reference) {
        const auto hand = followed_hand(space, seconds);
        if (!hand) return std::nullopt;
        return g.script.hand(*hand, seconds) * space.offset;
    }
    if (*space.reference == XR_REFERENCE_SPACE_TYPE_VIEW) return g.script.head(seconds) * space.offset;
    if (*space.reference == XR_REFERENCE_SPACE_TYPE_STAGE) return space.offset;
    // The local space starts at the head, looking ahead but level.
    Pose start = g.home.value_or(g.script.head(0));
    const Rotator facing = rotator_from_quat(rotation_to_unreal(start.orientation));
    start.orientation = rotation_to_openxr(quat_from_rotator({.yaw = facing.yaw}));
    return start * space.offset;
}

std::optional<Pose> locate(const Space& space, const Space& base, XrTime time) {
    const auto target = locate(space, time);
    const auto origin = locate(base, time);
    if (!target || !origin) return std::nullopt;
    return inverse(*origin) * *target;
}

Fov eye_fov(int eye) {
    return eye == 0 ? kLeftFov : Fov{-kLeftFov.right, -kLeftFov.left, kLeftFov.up, kLeftFov.down};
}

Pose eye_in_head(int eye) { return {{}, {(eye == 0 ? -0.5f : 0.5f) * kEyeDistance, 0, 0}}; }

// ---------------------------------------------------------------- session

template <typename Event> void push_event(const Event& event) {
    XrEventDataBuffer buffer{XR_TYPE_EVENT_DATA_BUFFER};
    static_assert(sizeof(event) <= sizeof(buffer));
    std::memcpy(&buffer, &event, sizeof(event));
    g.events.push_back(buffer);
}

void set_state(XrSessionState state) {
    static constexpr const char* names[] = {"UNKNOWN", "IDLE", "READY", "SYNCHRONIZED", "VISIBLE", "FOCUSED", "STOPPING", "LOSS_PENDING", "EXITING"};
    g.session->state = state;
    push_event(XrEventDataSessionStateChanged{XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED, nullptr, handle<XrSession>(g.session->handle), state, now()});
    g.recorder->log(std::string("session state ") + names[state]);
}

bool is_visible() { return g.session->state == XR_SESSION_STATE_VISIBLE || g.session->state == XR_SESSION_STATE_FOCUSED; }

void finish_writers() {
    // The writers log through the recorder only, so waiting here cannot deadlock.
    for (std::thread& writer : g.writers) writer.join();
    g.writers.clear();
}

void write_counts() {
    g.recorder->flush();
    g.recorder->calls(g.counts);
    g.counts_written = now();
}

void close_session() {
    if (!g.session) return;
    finish_writers();
    for (std::size_t i = g.next_capture; i < g.script.captures.size(); ++i) {
        g.recorder->log("capture " + g.script.captures[i].name + " not taken: the session ended first");
    }
    g.swapchains.clear();
    g.spaces.clear();
    for (auto& [key, set] : g.action_sets) set.attached = false;
    g.session.reset();
    write_counts();
}

// ---------------------------------------------------------------- start

std::wstring environment(const wchar_t* name) {
    std::wstring value(GetEnvironmentVariableW(name, nullptr, 0), L'\0');
    if (value.empty()) return value;
    value.resize(GetEnvironmentVariableW(name, value.data(), static_cast<DWORD>(value.size())));
    return value;
}

std::filesystem::path own_path() {
    HMODULE module{};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&own_path), &module);
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size())));
    return path;
}

// The files start over once per script, even if the app creates a second instance.
void start_recorder() {
    if (g.recorder) return;
    // The loader unloads a runtime that refuses an instance. Loaded again, it
    // would replace the log that says why.
    HMODULE pinned{};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCWSTR>(&start_recorder), &pinned);
    const std::wstring chosen = environment(L"COC2018VR_SIM_OUT");
    g.recorder = std::make_unique<Recorder>(
        chosen.empty() ? own_path().parent_path().parent_path() / L"out" / L"headset" : std::filesystem::path(chosen));
}

// A mistake in the script stops everything: a test that runs with half of its
// steps looks like a failure of the mod.
bool load_script() {
    const std::filesystem::path path = environment(L"COC2018VR_SIM_SCRIPT");
    if (path.empty()) {
        g.recorder->log("no script: the headset and the controllers stay still");
        return true;
    }
    std::ifstream stream(path, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    if (!stream.is_open() || stream.bad()) {
        g.recorder->log("ERROR could not read the script " + path.filename().string());
        return false;
    }
    ParsedScript parsed = parse_script(text);
    // A picture of an earlier run would pass for one that this run never took.
    for (const Capture& capture : parsed.script.captures) {
        for (const char* ending : {"-left.png", "-right.png"}) {
            std::error_code ignored;
            std::filesystem::remove(g.recorder->directory() / (capture.name + ending), ignored);
        }
    }
    for (const std::string& error : parsed.errors) g.recorder->log("ERROR script " + path.filename().string() + ", " + error);
    if (!parsed.errors.empty()) return false;
    // What the app was told when it started cannot change under it.
    if (g.home && !parsed.script.has_size) {
        parsed.script.eye_width = g.script.eye_width;
        parsed.script.eye_height = g.script.eye_height;
    }
    if (g.home && !parsed.script.has_rate) parsed.script.refresh_rate = g.script.refresh_rate;
    g.script = std::move(parsed.script);
    if (!g.home) g.home = g.script.head(0);
    g.recorder->log("script " + path.filename().string());
    return true;
}

// ---------------------------------------------------------------- lists

template <typename Item, typename Fill>
XrResult enumerate(std::size_t size, std::uint32_t capacity, std::uint32_t* count, Item* items, Fill fill) {
    REQUIRE(count, XR_ERROR_VALIDATION_FAILURE, "count is null");
    *count = static_cast<std::uint32_t>(size);
    if (capacity == 0) return XR_SUCCESS;
    REQUIRE(items, XR_ERROR_VALIDATION_FAILURE, "list is null");
    REQUIRE(capacity >= size, XR_ERROR_SIZE_INSUFFICIENT, "list is too short");
    for (std::size_t i = 0; i < size; ++i) fill(items[i], i);
    return XR_SUCCESS;
}

XrResult copy_text(std::string_view text, std::uint32_t capacity, std::uint32_t* count, char* buffer) {
    return enumerate(text.size() + 1, capacity, count, buffer, [&](char& c, std::size_t i) { c = i < text.size() ? text[i] : '\0'; });
}

// ---------------------------------------------------------------- the API

namespace api {

XrResult EnumerateApiLayerProperties(std::uint32_t, std::uint32_t* count, XrApiLayerProperties*) {
    REQUIRE(count, XR_ERROR_VALIDATION_FAILURE, "count is null");
    *count = 0;
    return XR_SUCCESS;
}

XrResult EnumerateInstanceExtensionProperties(const char*, std::uint32_t capacity, std::uint32_t* count, XrExtensionProperties* list) {
    return enumerate(std::size(kExtensions), capacity, count, list, [](XrExtensionProperties& item, std::size_t i) {
        strcpy_s(item.extensionName, kExtensions[i]);
        item.extensionVersion = 1;
    });
}

XrResult CreateInstance(const XrInstanceCreateInfo* info, XrInstance* instance) {
    REQUIRE(info && instance, XR_ERROR_VALIDATION_FAILURE, "null argument");
    REQUIRE(!g.instance, XR_ERROR_LIMIT_REACHED, "there is already an instance");
    REQUIRE(XR_VERSION_MAJOR(info->applicationInfo.apiVersion) == 1, XR_ERROR_API_VERSION_UNSUPPORTED, "only OpenXR 1.x");
    std::string names;
    std::vector<std::string> extensions;
    for (std::uint32_t i = 0; i < info->enabledExtensionCount; ++i) {
        const std::string name = info->enabledExtensionNames[i];
        REQUIRE(std::ranges::find(kExtensions, name) != std::end(kExtensions), XR_ERROR_EXTENSION_NOT_PRESENT, name);
        extensions.push_back(name);
        names += " " + name;
    }
    REQUIRE(load_script(), XR_ERROR_RUNTIME_FAILURE, "the script is not valid");
    g.extensions = std::move(extensions);
    g.instance = g.next_handle++;
    g.requirements_read = false;
    g.paths.clear();
    *instance = handle<XrInstance>(g.instance);
    t_detail = std::string(info->applicationInfo.applicationName) + ", OpenXR " +
               std::to_string(XR_VERSION_MAJOR(info->applicationInfo.apiVersion)) + "." +
               std::to_string(XR_VERSION_MINOR(info->applicationInfo.apiVersion)) + ", extensions:" + names;
    return XR_SUCCESS;
}

XrResult DestroyInstance(XrInstance instance) {
    REQUIRE_INSTANCE(instance);
    close_session();
    g.actions.clear();
    g.action_sets.clear();
    g.events.clear();
    g.instance = 0;
    return XR_SUCCESS;
}

XrResult GetInstanceProperties(XrInstance instance, XrInstanceProperties* properties) {
    REQUIRE_INSTANCE(instance);
    REQUIRE(properties, XR_ERROR_VALIDATION_FAILURE, "null argument");
    properties->runtimeVersion = XR_MAKE_VERSION(0, 1, 0);
    strcpy_s(properties->runtimeName, "coc-2018-vr simulated headset");
    return XR_SUCCESS;
}

XrResult PollEvent(XrInstance instance, XrEventDataBuffer* event) {
    REQUIRE_INSTANCE(instance);
    REQUIRE(event, XR_ERROR_VALIDATION_FAILURE, "null argument");
    if (g.events.empty()) return XR_EVENT_UNAVAILABLE;
    *event = g.events.front();
    g.events.pop_front();
    return XR_SUCCESS;
}

XrResult ResultToString(XrInstance instance, XrResult value, char text[XR_MAX_RESULT_STRING_SIZE]) {
    REQUIRE_INSTANCE(instance);
    strcpy_s(text, XR_MAX_RESULT_STRING_SIZE, result_name(value).c_str());
    return XR_SUCCESS;
}

XrResult StructureTypeToString(XrInstance instance, XrStructureType value, char text[XR_MAX_STRUCTURE_NAME_SIZE]) {
    REQUIRE_INSTANCE(instance);
    std::string name = "XR_UNKNOWN_STRUCTURE_TYPE_" + std::to_string(value);
    if (value == XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED) name = "XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED";
    if (value == XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED) name = "XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED";
    strcpy_s(text, XR_MAX_STRUCTURE_NAME_SIZE, name.c_str());
    return XR_SUCCESS;
}

XrResult GetSystem(XrInstance instance, const XrSystemGetInfo* info, XrSystemId* system) {
    REQUIRE_INSTANCE(instance);
    REQUIRE(info && system, XR_ERROR_VALIDATION_FAILURE, "null argument");
    REQUIRE(info->formFactor == XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY, XR_ERROR_FORM_FACTOR_UNSUPPORTED, "only a headset");
    *system = kSystem;
    return XR_SUCCESS;
}

XrResult GetSystemProperties(XrInstance instance, XrSystemId system, XrSystemProperties* properties) {
    REQUIRE_INSTANCE(instance);
    REQUIRE(system == kSystem, XR_ERROR_SYSTEM_INVALID, "system");
    REQUIRE(properties, XR_ERROR_VALIDATION_FAILURE, "null argument");
    properties->systemId = kSystem;
    properties->vendorId = 0;
    strcpy_s(properties->systemName, "coc-2018-vr simulated headset");
    properties->graphicsProperties = {kMaxTextureSize, kMaxTextureSize, kMaxLayers};
    properties->trackingProperties = {XR_TRUE, XR_TRUE};
    return XR_SUCCESS;
}

XrResult check_view(XrInstance instance, XrSystemId system, XrViewConfigurationType type) {
    REQUIRE_INSTANCE(instance);
    REQUIRE(system == kSystem, XR_ERROR_SYSTEM_INVALID, "system");
    REQUIRE(type == XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, XR_ERROR_VIEW_CONFIGURATION_TYPE_UNSUPPORTED, "only stereo");
    return XR_SUCCESS;
}

XrResult EnumerateEnvironmentBlendModes(XrInstance instance, XrSystemId system, XrViewConfigurationType type, std::uint32_t capacity,
                                        std::uint32_t* count, XrEnvironmentBlendMode* modes) {
    if (const XrResult result = check_view(instance, system, type); XR_FAILED(result)) return result;
    return enumerate(1, capacity, count, modes, [](XrEnvironmentBlendMode& mode, std::size_t) { mode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE; });
}

XrResult EnumerateViewConfigurations(XrInstance instance, XrSystemId system, std::uint32_t capacity, std::uint32_t* count,
                                     XrViewConfigurationType* types) {
    REQUIRE_INSTANCE(instance);
    REQUIRE(system == kSystem, XR_ERROR_SYSTEM_INVALID, "system");
    return enumerate(1, capacity, count, types,
                     [](XrViewConfigurationType& type, std::size_t) { type = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO; });
}

XrResult GetViewConfigurationProperties(XrInstance instance, XrSystemId system, XrViewConfigurationType type,
                                        XrViewConfigurationProperties* properties) {
    if (const XrResult result = check_view(instance, system, type); XR_FAILED(result)) return result;
    REQUIRE(properties, XR_ERROR_VALIDATION_FAILURE, "null argument");
    properties->viewConfigurationType = type;
    properties->fovMutable = XR_TRUE;
    return XR_SUCCESS;
}

XrResult EnumerateViewConfigurationViews(XrInstance instance, XrSystemId system, XrViewConfigurationType type, std::uint32_t capacity,
                                         std::uint32_t* count, XrViewConfigurationView* views) {
    if (const XrResult result = check_view(instance, system, type); XR_FAILED(result)) return result;
    return enumerate(2, capacity, count, views, [](XrViewConfigurationView& view, std::size_t) {
        view.recommendedImageRectWidth = g.script.eye_width;
        view.recommendedImageRectHeight = g.script.eye_height;
        view.maxImageRectWidth = view.maxImageRectHeight = kMaxTextureSize;
        view.recommendedSwapchainSampleCount = view.maxSwapchainSampleCount = 1;
    });
}

XrResult GetD3D11GraphicsRequirementsKHR(XrInstance instance, XrSystemId system, XrGraphicsRequirementsD3D11KHR* requirements) {
    REQUIRE_INSTANCE(instance);
    REQUIRE(system == kSystem, XR_ERROR_SYSTEM_INVALID, "system");
    REQUIRE(requirements, XR_ERROR_VALIDATION_FAILURE, "null argument");
    ComPtr<IDXGIFactory1> factory;
    ComPtr<IDXGIAdapter1> adapter;
    DXGI_ADAPTER_DESC1 description{};
    REQUIRE(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))) && SUCCEEDED(factory->EnumAdapters1(0, &adapter)) &&
                SUCCEEDED(adapter->GetDesc1(&description)),
            XR_ERROR_RUNTIME_FAILURE, "no graphics adapter");
    requirements->adapterLuid = description.AdapterLuid;
    requirements->minFeatureLevel = D3D_FEATURE_LEVEL_11_0;
    g.requirements_read = true;
    return XR_SUCCESS;
}

XrResult CreateSession(XrInstance instance, const XrSessionCreateInfo* info, XrSession* session) {
    REQUIRE_INSTANCE(instance);
    REQUIRE(info && session, XR_ERROR_VALIDATION_FAILURE, "null argument");
    REQUIRE(info->systemId == kSystem, XR_ERROR_SYSTEM_INVALID, "system");
    REQUIRE(!g.session, XR_ERROR_LIMIT_REACHED, "there is already a session");
    REQUIRE(g.requirements_read, XR_ERROR_GRAPHICS_REQUIREMENTS_CALL_MISSING, "xrGetD3D11GraphicsRequirementsKHR comes first");
    auto* next = static_cast<const XrBaseInStructure*>(info->next);
    while (next && next->type != XR_TYPE_GRAPHICS_BINDING_D3D11_KHR) next = next->next;
    REQUIRE(next, XR_ERROR_GRAPHICS_DEVICE_INVALID, "no D3D11 device");
    ID3D11Device* device = reinterpret_cast<const XrGraphicsBindingD3D11KHR*>(next)->device;
    REQUIRE(device && device->GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0, XR_ERROR_GRAPHICS_DEVICE_INVALID, "the D3D11 device is null or too old");

    g.session.emplace();
    g.session->handle = g.next_handle++;
    g.session->device = device;
    *session = handle<XrSession>(g.session->handle);
    set_state(XR_SESSION_STATE_IDLE);
    set_state(XR_SESSION_STATE_READY);
    return XR_SUCCESS;
}

XrResult DestroySession(XrSession session) {
    REQUIRE_SESSION(session);
    close_session();
    return XR_SUCCESS;
}

XrResult BeginSession(XrSession session, const XrSessionBeginInfo* info) {
    REQUIRE_SESSION(session);
    REQUIRE(info, XR_ERROR_VALIDATION_FAILURE, "null argument");
    REQUIRE(info->primaryViewConfigurationType == XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, XR_ERROR_VIEW_CONFIGURATION_TYPE_UNSUPPORTED, "only stereo");
    REQUIRE(!g.session->running, XR_ERROR_SESSION_RUNNING, "already running");
    REQUIRE(g.session->state == XR_SESSION_STATE_READY, XR_ERROR_SESSION_NOT_READY, "not ready");
    g.session->running = true;
    g.session->waited = g.session->begun = false;
    return XR_SUCCESS;
}

XrResult RequestExitSession(XrSession session) {
    REQUIRE_SESSION(session);
    REQUIRE(g.session->running, XR_ERROR_SESSION_NOT_RUNNING, "not running");
    if (g.session->state == XR_SESSION_STATE_FOCUSED) set_state(XR_SESSION_STATE_VISIBLE);
    if (g.session->state == XR_SESSION_STATE_VISIBLE) set_state(XR_SESSION_STATE_SYNCHRONIZED);
    set_state(XR_SESSION_STATE_STOPPING);
    return XR_SUCCESS;
}

XrResult EndSession(XrSession session) {
    REQUIRE_SESSION(session);
    REQUIRE(g.session->running, XR_ERROR_SESSION_NOT_RUNNING, "not running");
    REQUIRE(g.session->state == XR_SESSION_STATE_STOPPING, XR_ERROR_SESSION_NOT_STOPPING, "the runtime did not ask to stop");
    g.session->running = false;
    g.frame_begun.notify_all();
    set_state(XR_SESSION_STATE_IDLE);
    set_state(XR_SESSION_STATE_EXITING);
    return XR_SUCCESS;
}

// ---- spaces

constexpr XrReferenceSpaceType kReferenceSpaces[] = {XR_REFERENCE_SPACE_TYPE_VIEW, XR_REFERENCE_SPACE_TYPE_LOCAL, XR_REFERENCE_SPACE_TYPE_STAGE};

XrResult EnumerateReferenceSpaces(XrSession session, std::uint32_t capacity, std::uint32_t* count, XrReferenceSpaceType* types) {
    REQUIRE_SESSION(session);
    return enumerate(std::size(kReferenceSpaces), capacity, count, types,
                     [](XrReferenceSpaceType& type, std::size_t i) { type = kReferenceSpaces[i]; });
}

XrResult CreateReferenceSpace(XrSession session, const XrReferenceSpaceCreateInfo* info, XrSpace* space) {
    REQUIRE_SESSION(session);
    REQUIRE(info && space, XR_ERROR_VALIDATION_FAILURE, "null argument");
    REQUIRE(std::ranges::find(kReferenceSpaces, info->referenceSpaceType) != std::end(kReferenceSpaces),
            XR_ERROR_REFERENCE_SPACE_UNSUPPORTED, "type " + std::to_string(info->referenceSpaceType));
    REQUIRE(is_valid(info->poseInReferenceSpace), XR_ERROR_POSE_INVALID, "poseInReferenceSpace");
    const auto key = g.next_handle++;
    g.spaces[key] = {.reference = info->referenceSpaceType, .offset = from_xr(info->poseInReferenceSpace)};
    *space = handle<XrSpace>(key);
    t_detail = "type " + std::to_string(info->referenceSpaceType);
    return XR_SUCCESS;
}

XrResult GetReferenceSpaceBoundsRect(XrSession session, XrReferenceSpaceType, XrExtent2Df* bounds) {
    REQUIRE_SESSION(session);
    REQUIRE(bounds, XR_ERROR_VALIDATION_FAILURE, "null argument");
    *bounds = {};
    return XR_SPACE_BOUNDS_UNAVAILABLE;
}

XrResult CreateActionSpace(XrSession session, const XrActionSpaceCreateInfo* info, XrSpace* space) {
    REQUIRE_SESSION(session);
    REQUIRE(info && space, XR_ERROR_VALIDATION_FAILURE, "null argument");
    const Action* action = find(g.actions, info->action);
    REQUIRE(action, XR_ERROR_HANDLE_INVALID, "action");
    REQUIRE(action->type == XR_ACTION_TYPE_POSE_INPUT, XR_ERROR_ACTION_TYPE_MISMATCH, action->name);
    REQUIRE(info->subactionPath == XR_NULL_PATH || std::ranges::find(action->hands, info->subactionPath) != action->hands.end(),
            XR_ERROR_PATH_UNSUPPORTED, action->name + " was not created for this hand");
    REQUIRE(is_valid(info->poseInActionSpace), XR_ERROR_POSE_INVALID, "poseInActionSpace");
    const auto key = g.next_handle++;
    g.spaces[key] = {.action = id(info->action), .hand = info->subactionPath, .offset = from_xr(info->poseInActionSpace)};
    *space = handle<XrSpace>(key);
    t_detail = action->name;
    return XR_SUCCESS;
}

XrResult LocateSpace(XrSpace space, XrSpace base, XrTime time, XrSpaceLocation* location) {
    const Space* target = find(g.spaces, space);
    const Space* origin = find(g.spaces, base);
    REQUIRE(target && origin, XR_ERROR_HANDLE_INVALID, "space");
    REQUIRE(location, XR_ERROR_VALIDATION_FAILURE, "null argument");
    REQUIRE(time > 0, XR_ERROR_TIME_INVALID, "time is not positive");
    const auto pose = locate(*target, *origin, time);
    location->locationFlags = pose ? XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT |
                                         XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT | XR_SPACE_LOCATION_POSITION_TRACKED_BIT
                                   : 0;
    location->pose = to_xr(pose.value_or(Pose{}));

    auto* next = static_cast<XrBaseOutStructure*>(location->next);
    while (next && next->type != XR_TYPE_SPACE_VELOCITY) next = next->next;
    if (auto* velocity = reinterpret_cast<XrSpaceVelocity*>(next)) {
        constexpr XrDuration step = 5'000'000;
        const auto before = locate(*target, *origin, time - step), after = locate(*target, *origin, time + step);
        velocity->velocityFlags = 0;
        velocity->linearVelocity = velocity->angularVelocity = {};
        if (before && after) {
            const float per_second = 1e9f / (2.0f * step);
            const Vec3 linear = (after->position - before->position) * per_second;
            Quat turn = after->orientation * inverse(before->orientation);
            if (turn.w < 0) turn = {-turn.x, -turn.y, -turn.z, -turn.w};
            const Vec3 axis{turn.x, turn.y, turn.z};
            const float size = length(axis);
            const Vec3 angular = size > 0 ? axis * (2.0f * std::atan2(size, turn.w) / size * per_second) : Vec3{};
            velocity->linearVelocity = {linear.x, linear.y, linear.z};
            velocity->angularVelocity = {angular.x, angular.y, angular.z};
            velocity->velocityFlags = XR_SPACE_VELOCITY_LINEAR_VALID_BIT | XR_SPACE_VELOCITY_ANGULAR_VALID_BIT;
        }
    }
    return XR_SUCCESS;
}

XrResult DestroySpace(XrSpace space) {
    REQUIRE(g.spaces.erase(id(space)) == 1, XR_ERROR_HANDLE_INVALID, "space");
    return XR_SUCCESS;
}

XrResult LocateViews(XrSession session, const XrViewLocateInfo* info, XrViewState* state, std::uint32_t capacity, std::uint32_t* count, XrView* views) {
    REQUIRE_SESSION(session);
    REQUIRE(info && state, XR_ERROR_VALIDATION_FAILURE, "null argument");
    REQUIRE(info->viewConfigurationType == XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, XR_ERROR_VIEW_CONFIGURATION_TYPE_UNSUPPORTED, "only stereo");
    REQUIRE(info->displayTime > 0, XR_ERROR_TIME_INVALID, "time is not positive");
    const Space* base = find(g.spaces, info->space);
    REQUIRE(base, XR_ERROR_HANDLE_INVALID, "space");
    const auto origin = locate(*base, info->displayTime);
    state->viewStateFlags = origin ? XR_VIEW_STATE_ORIENTATION_VALID_BIT | XR_VIEW_STATE_POSITION_VALID_BIT |
                                         XR_VIEW_STATE_ORIENTATION_TRACKED_BIT | XR_VIEW_STATE_POSITION_TRACKED_BIT
                                   : 0;
    const Pose head = origin ? inverse(*origin) * g.script.head(script_time(info->displayTime)) : Pose{};
    return enumerate(2, capacity, count, views, [&](XrView& view, std::size_t i) {
        const int eye = static_cast<int>(i);
        const Fov fov = eye_fov(eye);
        view.pose = to_xr(head * eye_in_head(eye));
        view.fov = {std::atan(fov.left), std::atan(fov.right), std::atan(fov.up), std::atan(fov.down)};
    });
}

// ---- images

struct Format {
    DXGI_FORMAT format, typeless;
    bool depth;
};

constexpr Format kFormats[] = {
    {DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, DXGI_FORMAT_R8G8B8A8_TYPELESS, false},
    {DXGI_FORMAT_B8G8R8A8_UNORM_SRGB, DXGI_FORMAT_B8G8R8A8_TYPELESS, false},
    {DXGI_FORMAT_D32_FLOAT, DXGI_FORMAT_R32_TYPELESS, true},
    {DXGI_FORMAT_D32_FLOAT_S8X24_UINT, DXGI_FORMAT_R32G8X24_TYPELESS, true},
    {DXGI_FORMAT_D24_UNORM_S8_UINT, DXGI_FORMAT_R24G8_TYPELESS, true},
};

XrResult EnumerateSwapchainFormats(XrSession session, std::uint32_t capacity, std::uint32_t* count, std::int64_t* formats) {
    REQUIRE_SESSION(session);
    return enumerate(std::size(kFormats), capacity, count, formats, [](std::int64_t& format, std::size_t i) { format = kFormats[i].format; });
}

XrResult CreateSwapchain(XrSession session, const XrSwapchainCreateInfo* info, XrSwapchain* swapchain) {
    REQUIRE_SESSION(session);
    REQUIRE(info && swapchain, XR_ERROR_VALIDATION_FAILURE, "null argument");
    t_detail = std::to_string(info->width) + "x" + std::to_string(info->height) + " format " + std::to_string(info->format);
    const auto format = std::ranges::find(kFormats, info->format, [](const Format& f) { return static_cast<std::int64_t>(f.format); });
    REQUIRE(format != std::end(kFormats), XR_ERROR_SWAPCHAIN_FORMAT_UNSUPPORTED, t_detail);
    REQUIRE(info->width >= 1 && info->height >= 1 && info->width <= kMaxTextureSize && info->height <= kMaxTextureSize && info->arraySize >= 1,
            XR_ERROR_VALIDATION_FAILURE, "size " + t_detail);
    REQUIRE(info->sampleCount == 1 && info->faceCount == 1, XR_ERROR_FEATURE_UNSUPPORTED, "only one sample and one face");

    const bool mutable_format = info->usageFlags & (XR_SWAPCHAIN_USAGE_MUTABLE_FORMAT_BIT | XR_SWAPCHAIN_USAGE_UNORDERED_ACCESS_BIT);
    D3D11_TEXTURE2D_DESC description{};
    description.Width = info->width;
    description.Height = info->height;
    description.MipLevels = info->mipCount;
    description.ArraySize = info->arraySize;
    // D3D11 does not let a depth format be read by a shader unless it is typeless.
    description.Format = format->depth || mutable_format ? format->typeless : format->format;
    description.SampleDesc.Count = 1;
    description.Usage = D3D11_USAGE_DEFAULT;
    if (info->usageFlags & XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT) description.BindFlags |= D3D11_BIND_RENDER_TARGET;
    if (info->usageFlags & XR_SWAPCHAIN_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) description.BindFlags |= D3D11_BIND_DEPTH_STENCIL;
    if (info->usageFlags & XR_SWAPCHAIN_USAGE_SAMPLED_BIT) description.BindFlags |= D3D11_BIND_SHADER_RESOURCE;
    if (info->usageFlags & XR_SWAPCHAIN_USAGE_UNORDERED_ACCESS_BIT) description.BindFlags |= D3D11_BIND_UNORDERED_ACCESS;

    Swapchain created;
    created.info = *info;
    created.info.next = nullptr;
    created.images.resize(info->createFlags & XR_SWAPCHAIN_CREATE_STATIC_IMAGE_BIT ? 1 : kImagesPerSwapchain);
    for (auto& image : created.images) {
        REQUIRE(SUCCEEDED(g.session->device->CreateTexture2D(&description, nullptr, &image)), XR_ERROR_RUNTIME_FAILURE, "could not create " + t_detail);
    }
    const auto key = g.next_handle++;
    g.swapchains[key] = std::move(created);
    *swapchain = handle<XrSwapchain>(key);
    return XR_SUCCESS;
}

XrResult DestroySwapchain(XrSwapchain swapchain) {
    REQUIRE(g.swapchains.erase(id(swapchain)) == 1, XR_ERROR_HANDLE_INVALID, "swapchain");
    return XR_SUCCESS;
}

XrResult EnumerateSwapchainImages(XrSwapchain swapchain, std::uint32_t capacity, std::uint32_t* count, XrSwapchainImageBaseHeader* images) {
    const Swapchain* found = find(g.swapchains, swapchain);
    REQUIRE(found, XR_ERROR_HANDLE_INVALID, "swapchain");
    return enumerate(found->images.size(), capacity, count, reinterpret_cast<XrSwapchainImageD3D11KHR*>(images),
                     [&](XrSwapchainImageD3D11KHR& image, std::size_t i) { image.texture = found->images[i].Get(); });
}

XrResult AcquireSwapchainImage(XrSwapchain swapchain, const XrSwapchainImageAcquireInfo*, std::uint32_t* index) {
    Swapchain* found = find(g.swapchains, swapchain);
    REQUIRE(found, XR_ERROR_HANDLE_INVALID, "swapchain");
    REQUIRE(index, XR_ERROR_VALIDATION_FAILURE, "null argument");
    const bool fixed = found->info.createFlags & XR_SWAPCHAIN_CREATE_STATIC_IMAGE_BIT;
    REQUIRE(!fixed || (found->acquired.empty() && !found->released), XR_ERROR_CALL_ORDER_INVALID, "a static image can be acquired only once");
    REQUIRE(found->acquired.size() < found->images.size(), XR_ERROR_CALL_ORDER_INVALID, "every image is already acquired");
    *index = found->next;
    found->acquired.push_back(found->next);
    found->next = (found->next + 1) % static_cast<std::uint32_t>(found->images.size());
    return XR_SUCCESS;
}

XrResult WaitSwapchainImage(XrSwapchain swapchain, const XrSwapchainImageWaitInfo* info) {
    Swapchain* found = find(g.swapchains, swapchain);
    REQUIRE(found, XR_ERROR_HANDLE_INVALID, "swapchain");
    REQUIRE(info, XR_ERROR_VALIDATION_FAILURE, "null argument");
    REQUIRE(!found->acquired.empty() && !found->waited, XR_ERROR_CALL_ORDER_INVALID, "no acquired image to wait for");
    found->waited = true;
    return XR_SUCCESS;
}

XrResult ReleaseSwapchainImage(XrSwapchain swapchain, const XrSwapchainImageReleaseInfo*) {
    Swapchain* found = find(g.swapchains, swapchain);
    REQUIRE(found, XR_ERROR_HANDLE_INVALID, "swapchain");
    REQUIRE(found->waited, XR_ERROR_CALL_ORDER_INVALID, "release without waiting for the image");
    found->released = found->acquired.front();
    found->acquired.pop_front();
    found->waited = false;
    return XR_SUCCESS;
}

// ---- frames

XrResult WaitFrame(XrSession session, const XrFrameWaitInfo*, XrFrameState* state) {
    REQUIRE_SESSION(session);
    REQUIRE(state, XR_ERROR_VALIDATION_FAILURE, "null argument");
    REQUIRE(g.session->running, XR_ERROR_SESSION_NOT_RUNNING, "not running");
    // The call before this one must have begun its frame. A real runtime would
    // wait for ever.
    const bool in_order = g.frame_begun.wait_for(g.mutex, std::chrono::seconds(1),
                                                 [&] { return !is_session(session) || !g.session->running || !g.session->waited; });
    REQUIRE_SESSION(session);
    REQUIRE(g.session->running, XR_ERROR_SESSION_NOT_RUNNING, "not running");
    REQUIRE(in_order, XR_ERROR_CALL_ORDER_INVALID, "the previous xrWaitFrame had no xrBeginFrame");

    const XrTime called = now();
    if (!g.started) g.started = called;
    if (called - g.counts_written > 1'000'000'000) write_counts();

    const auto period = static_cast<XrDuration>(1e9 / g.script.refresh_rate);
    const std::int64_t refresh = std::max(g.session->refresh + 1, called / period + 1);
    g.session->missed = g.session->refresh == 0 ? 0 : refresh - g.session->refresh - 1;
    g.session->refresh = refresh;
    g.session->waited = true;
    const bool visible = is_visible();

    g.mutex.unlock();
    sleep_until(refresh * period);
    g.mutex.lock();
    REQUIRE_SESSION(session);

    g.session->wait_ms = static_cast<double>(now() - called) / 1e6;
    state->predictedDisplayTime = (refresh + 1) * period;
    state->predictedDisplayPeriod = period;
    state->shouldRender = visible;
    return XR_SUCCESS;
}

XrResult BeginFrame(XrSession session, const XrFrameBeginInfo*) {
    REQUIRE_SESSION(session);
    REQUIRE(g.session->running, XR_ERROR_SESSION_NOT_RUNNING, "not running");
    REQUIRE(g.session->waited, XR_ERROR_CALL_ORDER_INVALID, "no xrWaitFrame before it");
    g.session->waited = false;
    g.frame_begun.notify_all();
    if (g.session->begun) return XR_FRAME_DISCARDED;
    g.session->begun = true;
    return XR_SUCCESS;
}

XrResult check_image(const XrSwapchainSubImage& image, const std::string& where) {
    const Swapchain* swapchain = find(g.swapchains, image.swapchain);
    REQUIRE(swapchain, XR_ERROR_HANDLE_INVALID, where + ": swapchain");
    REQUIRE(swapchain->released, XR_ERROR_LAYER_INVALID, where + ": the swapchain has no released image");
    REQUIRE(image.imageArrayIndex < swapchain->info.arraySize, XR_ERROR_VALIDATION_FAILURE, where + ": array index");
    const auto& [offset, extent] = image.imageRect;
    REQUIRE(offset.x >= 0 && offset.y >= 0 && extent.width > 0 && extent.height > 0 &&
                static_cast<std::int64_t>(offset.x) + extent.width <= swapchain->info.width &&
                static_cast<std::int64_t>(offset.y) + extent.height <= swapchain->info.height,
            XR_ERROR_SWAPCHAIN_RECT_INVALID,
            where + ": " + std::to_string(extent.width) + "x" + std::to_string(extent.height) + " at " + std::to_string(offset.x) + "," +
                std::to_string(offset.y) + " does not fit in " + std::to_string(swapchain->info.width) + "x" + std::to_string(swapchain->info.height));
    return XR_SUCCESS;
}

XrResult check_layer(const XrCompositionLayerBaseHeader* layer, const std::string& where) {
    REQUIRE(layer, XR_ERROR_LAYER_INVALID, where + ": null");
    REQUIRE(find(g.spaces, layer->space), XR_ERROR_HANDLE_INVALID, where + ": space");
    if (layer->type == XR_TYPE_COMPOSITION_LAYER_PROJECTION) {
        const auto& projection = *reinterpret_cast<const XrCompositionLayerProjection*>(layer);
        REQUIRE(projection.viewCount == 2 && projection.views, XR_ERROR_VALIDATION_FAILURE, where + ": needs two views");
        for (int eye = 0; eye < 2; ++eye) {
            const XrCompositionLayerProjectionView& view = projection.views[eye];
            const std::string name = where + (eye == 0 ? ", left eye" : ", right eye");
            REQUIRE(is_valid(view.pose), XR_ERROR_POSE_INVALID, name);
            if (const XrResult result = check_image(view.subImage, name); XR_FAILED(result)) return result;
            for (auto* next = static_cast<const XrBaseInStructure*>(view.next); next; next = next->next) {
                if (next->type != XR_TYPE_COMPOSITION_LAYER_DEPTH_INFO_KHR) continue;
                const auto& depth = *reinterpret_cast<const XrCompositionLayerDepthInfoKHR*>(next);
                if (const XrResult result = check_image(depth.subImage, name + ", depth"); XR_FAILED(result)) return result;
            }
        }
        return XR_SUCCESS;
    }
    if (layer->type == XR_TYPE_COMPOSITION_LAYER_QUAD) {
        const auto& quad = *reinterpret_cast<const XrCompositionLayerQuad*>(layer);
        REQUIRE(is_valid(quad.pose), XR_ERROR_POSE_INVALID, where);
        REQUIRE(quad.size.width > 0 && quad.size.height > 0, XR_ERROR_VALIDATION_FAILURE, where + ": size");
        return check_image(quad.subImage, where);
    }
    const bool cylinders = std::ranges::find(g.extensions, XR_KHR_COMPOSITION_LAYER_CYLINDER_EXTENSION_NAME) != g.extensions.end();
    if (layer->type == XR_TYPE_COMPOSITION_LAYER_CYLINDER_KHR && cylinders) {
        const auto& cylinder = *reinterpret_cast<const XrCompositionLayerCylinderKHR*>(layer);
        REQUIRE(is_valid(cylinder.pose), XR_ERROR_POSE_INVALID, where);
        REQUIRE(cylinder.radius >= 0 && cylinder.centralAngle > 0 && cylinder.aspectRatio > 0, XR_ERROR_VALIDATION_FAILURE, where + ": size");
        return check_image(cylinder.subImage, where);
    }
    return fail(XR_ERROR_LAYER_INVALID, where + ": type " + std::to_string(layer->type));
}

// Copies the part of the swapchain that a layer shows.
std::optional<Image> read_image(const XrSwapchainSubImage& part) {
    const Swapchain& swapchain = *find(g.swapchains, part.swapchain);
    const auto& [offset, extent] = part.imageRect;
    ID3D11Texture2D* source = swapchain.images[*swapchain.released].Get();
    D3D11_TEXTURE2D_DESC description;
    source->GetDesc(&description);
    const UINT mips = description.MipLevels;
    description.Width = extent.width;
    description.Height = extent.height;
    description.MipLevels = description.ArraySize = 1;
    description.Usage = D3D11_USAGE_STAGING;
    description.BindFlags = description.MiscFlags = 0;
    description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

    ComPtr<ID3D11Texture2D> copy;
    ComPtr<ID3D11DeviceContext> context;
    D3D11_MAPPED_SUBRESOURCE mapped;
    g.session->device->GetImmediateContext(&context);
    if (FAILED(g.session->device->CreateTexture2D(&description, nullptr, &copy))) return std::nullopt;
    const D3D11_BOX box{static_cast<UINT>(offset.x), static_cast<UINT>(offset.y), 0,
                        static_cast<UINT>(offset.x + extent.width), static_cast<UINT>(offset.y + extent.height), 1};
    context->CopySubresourceRegion(copy.Get(), 0, 0, 0, 0, source, D3D11CalcSubresource(0, part.imageArrayIndex, mips), &box);
    if (FAILED(context->Map(copy.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return std::nullopt;

    Image image{extent.width, extent.height, {}};
    image.pixels.resize(static_cast<std::size_t>(extent.width) * extent.height);
    const bool red_first = swapchain.info.format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    for (int y = 0; y < extent.height; ++y) {
        std::uint32_t* row = image.pixels.data() + static_cast<std::size_t>(y) * extent.width;
        std::memcpy(row, static_cast<const char*>(mapped.pData) + static_cast<std::size_t>(y) * mapped.RowPitch, extent.width * sizeof(*row));
        for (int x = 0; red_first && x < extent.width; ++x) {
            row[x] = (row[x] & 0xff00ff00) | (row[x] & 0xff) << 16 | (row[x] >> 16 & 0xff);
        }
    }
    context->Unmap(copy.Get(), 0);
    return image;
}

// The view and the layers of one eye, or nothing if an image could not be read.
std::optional<std::pair<EyeView, std::vector<Layer>>> read_eye(const XrFrameEndInfo& info, int eye) {
    // Without a projection there is only what the eye would see of the panels.
    EyeView view{g.script.head(script_time(info.displayTime)) * eye_in_head(eye), eye_fov(eye), g.script.eye_width, g.script.eye_height};
    std::vector<Layer> layers;
    int largest = 0;
    for (std::uint32_t i = 0; i < info.layerCount; ++i) {
        const XrCompositionLayerBaseHeader& header = *info.layers[i];
        const Pose space = locate(*find(g.spaces, header.space), info.displayTime).value_or(Pose{});
        Layer layer;
        layer.blended = header.layerFlags & XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
        layer.premultiplied = !(header.layerFlags & XR_COMPOSITION_LAYER_UNPREMULTIPLIED_ALPHA_BIT);
        const XrSwapchainSubImage* part{};
        XrEyeVisibility visibility = XR_EYE_VISIBILITY_BOTH;
        if (header.type == XR_TYPE_COMPOSITION_LAYER_PROJECTION) {
            const auto& seen = reinterpret_cast<const XrCompositionLayerProjection&>(header).views[eye];
            part = &seen.subImage;
            layer.shape = Layer::Shape::projection;
            // The capture is what the game drew, from where the game drew it.
            // UEVR can add a tiny projection behind the real one.
            if (const auto& extent = part->imageRect.extent; extent.width * extent.height > largest) {
                largest = extent.width * extent.height;
                view = {space * from_xr(seen.pose),
                        {std::tan(seen.fov.angleLeft), std::tan(seen.fov.angleRight), std::tan(seen.fov.angleUp), std::tan(seen.fov.angleDown)},
                        extent.width, extent.height};
            }
        } else if (header.type == XR_TYPE_COMPOSITION_LAYER_QUAD) {
            const auto& quad = reinterpret_cast<const XrCompositionLayerQuad&>(header);
            part = &quad.subImage;
            visibility = quad.eyeVisibility;
            layer.shape = Layer::Shape::quad;
            layer.pose = space * from_xr(quad.pose);
            layer.width = quad.size.width;
            layer.height = quad.size.height;
        } else {
            const auto& cylinder = reinterpret_cast<const XrCompositionLayerCylinderKHR&>(header);
            part = &cylinder.subImage;
            visibility = cylinder.eyeVisibility;
            layer.shape = Layer::Shape::cylinder;
            layer.pose = space * from_xr(cylinder.pose);
            layer.radius = std::isinf(cylinder.radius) ? 0.0f : cylinder.radius;
            layer.angle = cylinder.centralAngle;
            layer.width = cylinder.centralAngle * (layer.radius == 0 ? 1.0f : layer.radius);
            layer.height = layer.width / cylinder.aspectRatio;
        }
        if (visibility == (eye == 0 ? XR_EYE_VISIBILITY_RIGHT : XR_EYE_VISIBILITY_LEFT)) continue;
        auto image = read_image(*part);
        if (!image) return std::nullopt;
        layer.image = std::move(*image);
        layers.push_back(std::move(layer));
    }
    return std::pair{view, std::move(layers)};
}

void take_capture(const XrFrameEndInfo& info, const Capture& capture) {
    std::string types;
    for (std::uint32_t i = 0; i < info.layerCount; ++i) {
        const XrStructureType type = info.layers[i]->type;
        types += type == XR_TYPE_COMPOSITION_LAYER_PROJECTION ? " projection" : type == XR_TYPE_COMPOSITION_LAYER_QUAD ? " quad" : " cylinder";
    }
    char time[32];
    std::snprintf(time, sizeof(time), "%.3f", script_time(now()));
    g.recorder->log("capture " + capture.name + " at " + time + " s, layers:" + types);
    for (int eye = 0; eye < 2; ++eye) {
        auto seen = read_eye(info, eye);
        const std::string name = capture.name + (eye == 0 ? "-left.png" : "-right.png");
        if (!seen) {
            g.recorder->log("ERROR capture " + name + ": could not read the image");
            continue;
        }
        for (const Layer& layer : seen->second) {
            if (eye != 0 || layer.shape == Layer::Shape::projection) continue;
            char where[200];
            std::snprintf(where, sizeof(where), "%s at %.3f %.3f %.3f, turned %.3f %.3f %.3f %.3f, %.3f by %.3f m, radius %.3f", layer.shape == Layer::Shape::quad ? "quad" : "cylinder",
                          layer.pose.position.x, layer.pose.position.y, layer.pose.position.z, layer.pose.orientation.x, layer.pose.orientation.y, layer.pose.orientation.z, layer.pose.orientation.w,
                          layer.width, layer.height, layer.radius);
            g.recorder->log(where);
        }
        // Building and compressing the picture takes longer than a frame.
        g.writers.emplace_back([recorder = g.recorder.get(), name, seen = std::move(*seen)] {
            const Image image = compose(seen.first, seen.second);
            const bool written = write_png(recorder->directory() / name, image);
            recorder->log((written ? "wrote " : "ERROR could not write ") + name + ", " + std::to_string(image.width) + "x" + std::to_string(image.height));
        });
    }
}

// A finished script can be followed by another, without closing the app. The file
// has the script, the folder for its files and, or an empty line, the requests
// of the exploration tool of the plugin. See runner/src/session.hpp.
void look_for_next_script() {
    constexpr XrTime kInterval = 250'000'000;
    if (now() - g.looked_for_next < kInterval) return;
    g.looked_for_next = now();
    static const std::filesystem::path path = environment(L"COC2018VR_SIM_NEXT");
    std::error_code error;
    if (path.empty() || !std::filesystem::exists(path, error)) return;
    std::string lines[3];
    {
        std::ifstream stream(path, std::ios::binary);
        for (std::string& line : lines) std::getline(stream, line);
    }
    if (!std::filesystem::remove(path, error)) return; // again later, or it would start twice
    const auto wide = [](const std::string& line) { return std::filesystem::path(std::u8string(line.begin(), line.end())).wstring(); };
    SetEnvironmentVariableW(L"COC2018VR_SIM_SCRIPT", wide(lines[0]).c_str());
    SetEnvironmentVariableW(L"COC2018VR_SIM_OUT", wide(lines[1]).c_str());
    // The plugin reads them again when the number changes.
    SetEnvironmentVariableW(L"COC2018VR_EXPLORE", lines[2].empty() ? nullptr : wide(lines[2]).c_str());
    SetEnvironmentVariableW(L"COC2018VR_EXPLORE_OUT", wide(lines[1]).c_str());

    write_counts();
    for (CallCount& count : g.counts) count.calls = count.errors = 0;
    g.recorder.reset();
    start_recorder();
    if (!load_script()) return;
    g.next_capture = 0;
    g.script_finished = false;
    g.started = now();
    ++g.script_number;
}

XrResult EndFrame(XrSession session, const XrFrameEndInfo* info) {
    REQUIRE_SESSION(session);
    REQUIRE(info, XR_ERROR_VALIDATION_FAILURE, "null argument");
    REQUIRE(g.session->running, XR_ERROR_SESSION_NOT_RUNNING, "not running");
    REQUIRE(g.session->begun, XR_ERROR_CALL_ORDER_INVALID, "no xrBeginFrame before it");
    REQUIRE(info->displayTime > 0, XR_ERROR_TIME_INVALID, "time is not positive");
    REQUIRE(info->environmentBlendMode == XR_ENVIRONMENT_BLEND_MODE_OPAQUE, XR_ERROR_ENVIRONMENT_BLEND_MODE_UNSUPPORTED, "only opaque");
    REQUIRE(info->layerCount <= kMaxLayers, XR_ERROR_LAYER_LIMIT_EXCEEDED, std::to_string(info->layerCount) + " layers");
    REQUIRE(info->layerCount == 0 || info->layers, XR_ERROR_VALIDATION_FAILURE, "layers is null");
    for (std::uint32_t i = 0; i < info->layerCount; ++i) {
        if (const XrResult result = check_layer(info->layers[i], "layer " + std::to_string(i)); XR_FAILED(result)) return result;
    }

    g.session->begun = false;
    const XrTime ended = now();
    const double time = script_time(ended);
    const double interval = g.session->ended == 0 ? 0.0 : static_cast<double>(ended - g.session->ended) / 1e6;
    g.session->ended = ended;
    g.recorder->frame({time, interval, g.session->wait_ms, g.session->missed, info->layerCount});

    // A capture waits for a frame that shows something.
    const auto& captures = g.script.captures;
    while (info->layerCount > 0 && g.next_capture < captures.size() && captures[g.next_capture].time <= time) {
        take_capture(*info, captures[g.next_capture++]);
    }
    // Whoever started the game waits for this line to close it, so the pictures
    // have to be on the disk by then.
    if (!g.script_finished && g.next_capture == captures.size() && time >= g.script.end) {
        g.script_finished = true;
        finish_writers();
        write_counts();
        g.recorder->log("script finished");
    } else if (g.script_finished) {
        look_for_next_script();
    }

    if (g.session->state == XR_SESSION_STATE_READY) {
        set_state(XR_SESSION_STATE_SYNCHRONIZED);
        set_state(XR_SESSION_STATE_VISIBLE);
        set_state(XR_SESSION_STATE_FOCUSED);
    }
    return XR_SUCCESS;
}

// ---- input

XrResult StringToPath(XrInstance instance, const char* text, XrPath* path) {
    REQUIRE_INSTANCE(instance);
    REQUIRE(text && path, XR_ERROR_VALIDATION_FAILURE, "null argument");
    REQUIRE(text[0] == '/' && text[1] != '\0' && std::strlen(text) < XR_MAX_PATH_LENGTH, XR_ERROR_PATH_FORMAT_INVALID, text);
    const auto found = std::ranges::find(g.paths, text);
    *path = static_cast<XrPath>(found - g.paths.begin()) + 1;
    if (found == g.paths.end()) g.paths.emplace_back(text);
    return XR_SUCCESS;
}

XrResult PathToString(XrInstance instance, XrPath path, std::uint32_t capacity, std::uint32_t* count, char* buffer) {
    REQUIRE_INSTANCE(instance);
    const char* text = path_text(path);
    REQUIRE(text, XR_ERROR_PATH_INVALID, "path");
    return copy_text(text, capacity, count, buffer);
}

XrResult CreateActionSet(XrInstance instance, const XrActionSetCreateInfo* info, XrActionSet* set) {
    REQUIRE_INSTANCE(instance);
    REQUIRE(info && set, XR_ERROR_VALIDATION_FAILURE, "null argument");
    const auto key = g.next_handle++;
    g.action_sets[key] = {info->actionSetName};
    *set = handle<XrActionSet>(key);
    t_detail = info->actionSetName;
    return XR_SUCCESS;
}

XrResult DestroyActionSet(XrActionSet set) {
    REQUIRE(g.action_sets.erase(id(set)) == 1, XR_ERROR_HANDLE_INVALID, "action set");
    std::erase_if(g.actions, [&](const auto& item) { return item.second.set == id(set); });
    return XR_SUCCESS;
}

XrResult CreateAction(XrActionSet set, const XrActionCreateInfo* info, XrAction* action) {
    const ActionSet* owner = find(g.action_sets, set);
    REQUIRE(owner, XR_ERROR_HANDLE_INVALID, "action set");
    REQUIRE(info && action, XR_ERROR_VALIDATION_FAILURE, "null argument");
    REQUIRE(!owner->attached, XR_ERROR_ACTIONSETS_ALREADY_ATTACHED, info->actionName);
    Action created{.set = id(set), .name = info->actionName, .type = info->actionType};
    for (std::uint32_t i = 0; i < info->countSubactionPaths; ++i) {
        REQUIRE(hand_of(info->subactionPaths[i]), XR_ERROR_PATH_UNSUPPORTED, created.name + ": only the hands");
        created.hands.push_back(info->subactionPaths[i]);
    }
    const auto key = g.next_handle++;
    t_detail = created.name;
    g.actions[key] = std::move(created);
    *action = handle<XrAction>(key);
    return XR_SUCCESS;
}

XrResult DestroyAction(XrAction action) {
    REQUIRE(g.actions.erase(id(action)) == 1, XR_ERROR_HANDLE_INVALID, "action");
    return XR_SUCCESS;
}

// The part of a Touch that a path means for this type of action. A path may
// stop at the parent, as in /input/trigger, and the type chooses the rest.
std::optional<Source> resolve(XrPath path, XrActionType type) {
    const char* text = path_text(path);
    if (!text) return std::nullopt;
    for (const Hand hand : {Hand::left, Hand::right}) {
        const std::string_view prefix = kHandPaths[hand == Hand::left ? 0 : 1];
        std::string_view rest = text;
        if (!rest.starts_with(prefix)) continue;
        rest.remove_prefix(prefix.size());
        std::vector<std::string_view> endings{""};
        if (type == XR_ACTION_TYPE_BOOLEAN_INPUT) endings = {"/click", "/value", ""};
        if (type == XR_ACTION_TYPE_FLOAT_INPUT) endings = {"/value", "/click", ""};
        if (type == XR_ACTION_TYPE_POSE_INPUT) endings = {"/pose", ""};
        for (const std::string_view ending : endings) {
            const std::string full = std::string(rest).append(ending);
            for (const Component& component : kComponents) {
                if (component.path != full || !(hand == Hand::left ? component.left : component.right)) continue;
                const auto is_scalar = [](XrActionType t) { return t == XR_ACTION_TYPE_BOOLEAN_INPUT || t == XR_ACTION_TYPE_FLOAT_INPUT; };
                if (component.type == type || (is_scalar(component.type) && is_scalar(type))) return Source{hand, &component, path};
            }
        }
    }
    return std::nullopt;
}

XrResult SuggestInteractionProfileBindings(XrInstance instance, const XrInteractionProfileSuggestedBinding* info) {
    REQUIRE_INSTANCE(instance);
    REQUIRE(info && info->suggestedBindings && info->countSuggestedBindings > 0, XR_ERROR_VALIDATION_FAILURE, "no bindings");
    const char* profile = path_text(info->interactionProfile);
    REQUIRE(profile, XR_ERROR_PATH_INVALID, "interaction profile");
    REQUIRE(!g.session || !g.session->attached, XR_ERROR_ACTIONSETS_ALREADY_ATTACHED, "suggested too late");
    REQUIRE(std::string_view(profile).starts_with("/interaction_profiles/"), XR_ERROR_PATH_UNSUPPORTED, profile);
    // The other controllers are never connected here, so nothing depends on them.
    if (std::string_view(profile) != kTouchProfile) return XR_SUCCESS;

    std::map<std::uint64_t, std::vector<Source>> sources;
    for (std::uint32_t i = 0; i < info->countSuggestedBindings; ++i) {
        const XrActionSuggestedBinding& binding = info->suggestedBindings[i];
        const Action* action = find(g.actions, binding.action);
        REQUIRE(action, XR_ERROR_HANDLE_INVALID, "action");
        const auto source = resolve(binding.binding, action->type);
        const char* text = path_text(binding.binding);
        REQUIRE(source, XR_ERROR_PATH_UNSUPPORTED, action->name + ": " + (text ? text : "invalid path"));
        sources[id(binding.action)].push_back(*source);
    }
    for (auto& [key, action] : g.actions) action.sources = sources[key];
    return XR_SUCCESS;
}

XrResult AttachSessionActionSets(XrSession session, const XrSessionActionSetsAttachInfo* info) {
    REQUIRE_SESSION(session);
    REQUIRE(info && info->countActionSets > 0 && info->actionSets, XR_ERROR_VALIDATION_FAILURE, "no action sets");
    REQUIRE(!g.session->attached, XR_ERROR_ACTIONSETS_ALREADY_ATTACHED, "already attached");
    for (std::uint32_t i = 0; i < info->countActionSets; ++i) {
        REQUIRE(find(g.action_sets, info->actionSets[i]), XR_ERROR_HANDLE_INVALID, "action set");
    }
    for (std::uint32_t i = 0; i < info->countActionSets; ++i) find(g.action_sets, info->actionSets[i])->attached = true;
    g.session->attached = true;
    return XR_SUCCESS;
}

bool has_touch_bindings() {
    return std::ranges::any_of(g.actions, [](const auto& item) { return !item.second.sources.empty(); });
}

XrResult GetCurrentInteractionProfile(XrSession session, XrPath hand, XrInteractionProfileState* state) {
    REQUIRE_SESSION(session);
    REQUIRE(state, XR_ERROR_VALIDATION_FAILURE, "null argument");
    REQUIRE(hand_of(hand), XR_ERROR_PATH_UNSUPPORTED, "only the hands");
    REQUIRE(g.session->attached, XR_ERROR_ACTIONSET_NOT_ATTACHED, "no action set attached");
    state->interactionProfile = XR_NULL_PATH;
    if (!g.session->profile_announced) return XR_SUCCESS;
    return StringToPath(handle<XrInstance>(g.instance), kTouchProfile, &state->interactionProfile);
}

XrVector2f read_source(const Source& source, double time) {
    const auto pressed = [&](Control control) { return g.script.value(source.hand, control, time); };
    Value value = source.component->control == Control::count ? Value{} : pressed(source.component->control);
    // A finger that presses also touches.
    const auto touches = [&](bool pressing) { value[0] = std::max(value[0], pressing ? 1.0f : 0.0f); };
    switch (source.component->control) {
    case Control::trigger_touch: touches(pressed(Control::trigger)[0] > 0); break;
    case Control::lower_touch: touches(pressed(Control::lower_button)[0] > 0); break;
    case Control::upper_touch: touches(pressed(Control::upper_button)[0] > 0); break;
    case Control::stick_touch: {
        const Value stick = pressed(Control::stick);
        touches(pressed(Control::stick_click)[0] > 0 || stick[0] != 0 || stick[1] != 0);
        break;
    }
    default: break;
    }
    if (source.component->type == XR_ACTION_TYPE_VECTOR2F_INPUT) return {value[0], value[1]};
    return {value[source.component->axis], 0};
}

void update_action(Action& action, double time) {
    const bool focused = g.session->state == XR_SESSION_STATE_FOCUSED;
    ActionState fresh[3];
    for (const Source& source : action.sources) {
        if (!focused || g.script.value(source.hand, Control::active, time)[0] == 0) continue;
        XrVector2f value = read_source(source, time);
        if (action.type == XR_ACTION_TYPE_BOOLEAN_INPUT) value.x = value.x >= 0.5f ? 1.0f : 0.0f;
        for (const int slot : {source.hand == Hand::left ? 0 : 1, 2}) {
            fresh[slot].active = true;
            // With more than one source, the strongest wins.
            if (std::hypot(value.x, value.y) > std::hypot(fresh[slot].value.x, fresh[slot].value.y)) fresh[slot].value = value;
        }
    }
    for (int slot = 0; slot < 3; ++slot) {
        ActionState& state = action.states[slot];
        const bool same = state.value.x == fresh[slot].value.x && state.value.y == fresh[slot].value.y;
        fresh[slot].changed = state.active && fresh[slot].active && !same;
        fresh[slot].changed_at = fresh[slot].changed ? now() : state.changed_at;
        state = fresh[slot];
    }
}

XrResult SyncActions(XrSession session, const XrActionsSyncInfo* info) {
    REQUIRE_SESSION(session);
    REQUIRE(info, XR_ERROR_VALIDATION_FAILURE, "null argument");
    for (std::uint32_t i = 0; i < info->countActiveActionSets; ++i) {
        const ActionSet* set = find(g.action_sets, info->activeActionSets[i].actionSet);
        REQUIRE(set, XR_ERROR_HANDLE_INVALID, "action set");
        REQUIRE(set->attached, XR_ERROR_ACTIONSET_NOT_ATTACHED, set->name);
    }
    const double time = script_time(now());
    for (auto& [key, action] : g.actions) {
        const bool listed = std::any_of(info->activeActionSets, info->activeActionSets + info->countActiveActionSets,
                                        [&](const XrActiveActionSet& active) { return id(active.actionSet) == action.set; });
        if (listed) update_action(action, time);
        else for (ActionState& state : action.states) state = {.changed_at = state.changed_at};
    }
    if (g.session->state != XR_SESSION_STATE_FOCUSED) return XR_SESSION_NOT_FOCUSED;
    if (!g.session->profile_announced && has_touch_bindings()) {
        g.session->profile_announced = true;
        push_event(XrEventDataInteractionProfileChanged{XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED, nullptr, session});
    }
    return XR_SUCCESS;
}

// The state that a query means, after the checks every query shares.
XrResult read_state(XrSession session, const XrActionStateGetInfo* info, XrActionType type, const void* output, ActionState& state) {
    REQUIRE_SESSION(session);
    REQUIRE(info && output, XR_ERROR_VALIDATION_FAILURE, "null argument");
    const Action* action = find(g.actions, info->action);
    REQUIRE(action, XR_ERROR_HANDLE_INVALID, "action");
    REQUIRE(find(g.action_sets, action->set)->attached, XR_ERROR_ACTIONSET_NOT_ATTACHED, action->name);
    REQUIRE(action->type == type, XR_ERROR_ACTION_TYPE_MISMATCH, action->name);
    REQUIRE(info->subactionPath == XR_NULL_PATH || std::ranges::find(action->hands, info->subactionPath) != action->hands.end(),
            XR_ERROR_PATH_UNSUPPORTED, action->name + " was not created for this hand");
    const auto hand = hand_of(info->subactionPath);
    state = action->states[!hand ? 2 : *hand == Hand::left ? 0 : 1];
    return XR_SUCCESS;
}

template <typename Output, typename Current>
XrResult get_state(XrSession session, const XrActionStateGetInfo* info, XrActionType type, Output* output, Current current) {
    ActionState state;
    if (const XrResult result = read_state(session, info, type, output, state); XR_FAILED(result)) return result;
    output->currentState = current(state);
    output->changedSinceLastSync = state.changed;
    output->lastChangeTime = state.changed_at;
    output->isActive = state.active;
    return XR_SUCCESS;
}

XrResult GetActionStateBoolean(XrSession session, const XrActionStateGetInfo* info, XrActionStateBoolean* output) {
    return get_state(session, info, XR_ACTION_TYPE_BOOLEAN_INPUT, output, [](const ActionState& s) { return XrBool32{s.value.x != 0}; });
}

XrResult GetActionStateFloat(XrSession session, const XrActionStateGetInfo* info, XrActionStateFloat* output) {
    return get_state(session, info, XR_ACTION_TYPE_FLOAT_INPUT, output, [](const ActionState& s) { return s.value.x; });
}

XrResult GetActionStateVector2f(XrSession session, const XrActionStateGetInfo* info, XrActionStateVector2f* output) {
    return get_state(session, info, XR_ACTION_TYPE_VECTOR2F_INPUT, output, [](const ActionState& s) { return s.value; });
}

XrResult GetActionStatePose(XrSession session, const XrActionStateGetInfo* info, XrActionStatePose* output) {
    ActionState state;
    if (const XrResult result = read_state(session, info, XR_ACTION_TYPE_POSE_INPUT, output, state); XR_FAILED(result)) return result;
    output->isActive = state.active;
    return XR_SUCCESS;
}

XrResult EnumerateBoundSourcesForAction(XrSession session, const XrBoundSourcesForActionEnumerateInfo* info, std::uint32_t capacity,
                                        std::uint32_t* count, XrPath* paths) {
    REQUIRE_SESSION(session);
    REQUIRE(info, XR_ERROR_VALIDATION_FAILURE, "null argument");
    const Action* action = find(g.actions, info->action);
    REQUIRE(action, XR_ERROR_HANDLE_INVALID, "action");
    return enumerate(action->sources.size(), capacity, count, paths, [&](XrPath& path, std::size_t i) { path = action->sources[i].path; });
}

XrResult GetInputSourceLocalizedName(XrSession session, const XrInputSourceLocalizedNameGetInfo* info, std::uint32_t capacity,
                                     std::uint32_t* count, char* buffer) {
    REQUIRE_SESSION(session);
    REQUIRE(info, XR_ERROR_VALIDATION_FAILURE, "null argument");
    const char* text = path_text(info->sourcePath);
    REQUIRE(text, XR_ERROR_PATH_INVALID, "path");
    return copy_text(text, capacity, count, buffer);
}

XrResult vibrate(XrSession session, const XrHapticActionInfo* info, float amplitude, XrDuration duration, float frequency) {
    REQUIRE_SESSION(session);
    REQUIRE(info, XR_ERROR_VALIDATION_FAILURE, "null argument");
    const Action* action = find(g.actions, info->action);
    REQUIRE(action, XR_ERROR_HANDLE_INVALID, "action");
    REQUIRE(find(g.action_sets, action->set)->attached, XR_ERROR_ACTIONSET_NOT_ATTACHED, action->name);
    REQUIRE(action->type == XR_ACTION_TYPE_VIBRATION_OUTPUT, XR_ERROR_ACTION_TYPE_MISMATCH, action->name);
    REQUIRE(info->subactionPath == XR_NULL_PATH || std::ranges::find(action->hands, info->subactionPath) != action->hands.end(),
            XR_ERROR_PATH_UNSUPPORTED, action->name + " was not created for this hand");
    if (g.session->state != XR_SESSION_STATE_FOCUSED) return XR_SESSION_NOT_FOCUSED;
    const auto wanted = hand_of(info->subactionPath);
    for (const Source& source : action->sources) {
        if (wanted && source.hand != *wanted) continue;
        g.recorder->haptic(script_time(now()), hand_name(source.hand), amplitude, duration, frequency);
    }
    return XR_SUCCESS;
}

XrResult ApplyHapticFeedback(XrSession session, const XrHapticActionInfo* info, const XrHapticBaseHeader* haptic) {
    REQUIRE(haptic && haptic->type == XR_TYPE_HAPTIC_VIBRATION, XR_ERROR_VALIDATION_FAILURE, "not a vibration");
    const auto& vibration = *reinterpret_cast<const XrHapticVibration*>(haptic);
    REQUIRE(vibration.amplitude >= 0 && vibration.amplitude <= 1, XR_ERROR_VALIDATION_FAILURE, "amplitude " + std::to_string(vibration.amplitude));
    REQUIRE(vibration.duration > 0 || vibration.duration == XR_MIN_HAPTIC_DURATION, XR_ERROR_VALIDATION_FAILURE, "duration " + std::to_string(vibration.duration));
    return vibrate(session, info, vibration.amplitude, vibration.duration, vibration.frequency);
}

// Recorded as a vibration without strength.
XrResult StopHapticFeedback(XrSession session, const XrHapticActionInfo* info) { return vibrate(session, info, 0, 0, 0); }

XrResult GetInstanceProcAddr(XrInstance instance, const char* name, PFN_xrVoidFunction* function);

} // namespace api

// ---------------------------------------------------------------- every call goes through here

// The second list happens many times per frame or per action, and only the
// first success of each goes to the log.
#define RARE_FUNCTIONS(X)                                                                                                       \
    X(EnumerateApiLayerProperties) X(EnumerateInstanceExtensionProperties) X(CreateInstance) X(DestroyInstance)                 \
    X(GetInstanceProperties) X(GetSystem) X(GetSystemProperties) X(EnumerateEnvironmentBlendModes) X(CreateSession)             \
    X(DestroySession) X(EnumerateReferenceSpaces) X(CreateReferenceSpace) X(GetReferenceSpaceBoundsRect) X(CreateActionSpace)   \
    X(DestroySpace) X(EnumerateViewConfigurations) X(GetViewConfigurationProperties) X(EnumerateViewConfigurationViews)         \
    X(EnumerateSwapchainFormats) X(CreateSwapchain) X(DestroySwapchain) X(EnumerateSwapchainImages) X(BeginSession)             \
    X(EndSession) X(RequestExitSession) X(CreateActionSet) X(DestroyActionSet) X(CreateAction) X(DestroyAction)                 \
    X(AttachSessionActionSets) X(GetD3D11GraphicsRequirementsKHR)
#define FREQUENT_FUNCTIONS(X)                                                                                                   \
    X(GetInstanceProcAddr) X(PollEvent) X(ResultToString) X(StructureTypeToString) X(LocateSpace) X(LocateViews)                \
    X(AcquireSwapchainImage) X(WaitSwapchainImage) X(ReleaseSwapchainImage) X(WaitFrame) X(BeginFrame) X(EndFrame)              \
    X(StringToPath) X(PathToString) X(SuggestInteractionProfileBindings) X(GetCurrentInteractionProfile) X(SyncActions)         \
    X(GetActionStateBoolean) X(GetActionStateFloat) X(GetActionStateVector2f) X(GetActionStatePose)                             \
    X(EnumerateBoundSourcesForAction) X(GetInputSourceLocalizedName) X(ApplyHapticFeedback) X(StopHapticFeedback)

enum Index : std::size_t {
#define X(name) k##name,
    RARE_FUNCTIONS(X) kRareCount, kLastRare = kRareCount - 1,
    FREQUENT_FUNCTIONS(X) kFunctionCount,
#undef X
};

constexpr const char* kNames[] = {
#define X(name) "xr" #name,
    RARE_FUNCTIONS(X) FREQUENT_FUNCTIONS(X)
#undef X
};

void report(std::size_t index, XrResult result) {
    CallCount& count = g.counts[index];
    ++count.calls;
    if (XR_FAILED(result)) {
        ++count.errors;
        // The loader asks for hundreds of functions of extensions it knows.
        if (result == XR_ERROR_FUNCTION_UNSUPPORTED) return;
        g.recorder->error(count.name, result_name(result), t_detail);
    } else if (index < kRareCount || count.calls == 1) {
        g.recorder->log(std::string(count.name) + " -> " + result_name(result) + (t_detail.empty() ? "" : ": " + t_detail));
    }
}

template <std::size_t index, auto function> struct Entry;
template <std::size_t index, typename... Args, XrResult (*function)(Args...)> struct Entry<index, function> {
    static XrResult XRAPI_CALL call(Args... args) noexcept {
        std::lock_guard lock(g.mutex);
        XrResult result;
        try {
            start_recorder();
            if (g.counts.empty()) {
                for (const char* name : kNames) g.counts.push_back({name});
            }
            t_detail.clear();
            result = function(args...);
            report(index, result);
        } catch (const std::exception&) {
            result = XR_ERROR_RUNTIME_FAILURE;
        }
        return result;
    }
};

XrResult api::GetInstanceProcAddr(XrInstance instance, const char* name, PFN_xrVoidFunction* function) {
    REQUIRE(name && function, XR_ERROR_VALIDATION_FAILURE, "null argument");
    *function = nullptr;
    const std::string_view wanted = name;
    const bool global = wanted == "xrEnumerateInstanceExtensionProperties" || wanted == "xrEnumerateApiLayerProperties" ||
                        wanted == "xrCreateInstance" || wanted == "xrGetInstanceProcAddr";
    REQUIRE(global || (g.instance && id(instance) == g.instance), XR_ERROR_HANDLE_INVALID, std::string("instance, for ") + name);
#define X(entry)                                                                             \
    if (wanted == "xr" #entry) {                                                             \
        const PFN_xr##entry checked = &Entry<k##entry, &api::entry>::call;                   \
        *function = reinterpret_cast<PFN_xrVoidFunction>(checked);                           \
    }
    RARE_FUNCTIONS(X)
    FREQUENT_FUNCTIONS(X)
#undef X
    const bool d3d11 = std::ranges::find(g.extensions, XR_KHR_D3D11_ENABLE_EXTENSION_NAME) != g.extensions.end();
    if (wanted == "xrGetD3D11GraphicsRequirementsKHR" && !d3d11) *function = nullptr;
    return *function ? XR_SUCCESS : fail(XR_ERROR_FUNCTION_UNSUPPORTED, name);
}

} // namespace
} // namespace coc::sim

// For the exploration tool of the plugin, which follows the time of the script.
extern "C" __declspec(dllexport) double coc2018vr_script_time() {
    std::lock_guard lock(coc::sim::g.mutex);
    return coc::sim::script_time(coc::sim::now());
}

// From the head, in OpenXR's axes and metres. Zero is the left hand.
extern "C" __declspec(dllexport) void coc2018vr_move_hand(int hand, const float* position, const float* rotation) {
    using namespace coc::sim;
    std::lock_guard lock(g.mutex);
    const double time = script_time(now());
    const Pose place{{rotation[0], rotation[1], rotation[2], rotation[3]}, {position[0], position[1], position[2]}};
    g.script.move_hand(hand == 0 ? coc::Hand::left : coc::Hand::right, g.script.head(time) * place, time);
}

// Changes when another script begins.
extern "C" __declspec(dllexport) int coc2018vr_script_number() {
    std::lock_guard lock(coc::sim::g.mutex);
    return coc::sim::g.script_number;
}

extern "C" __declspec(dllexport) XrResult XRAPI_CALL xrNegotiateLoaderRuntimeInterface(const XrNegotiateLoaderInfo* loader,
                                                                                       XrNegotiateRuntimeRequest* request) {
    using namespace coc::sim;
    if (!loader || !request || loader->structType != XR_LOADER_INTERFACE_STRUCT_LOADER_INFO ||
        request->structType != XR_LOADER_INTERFACE_STRUCT_RUNTIME_REQUEST ||
        loader->minInterfaceVersion > XR_CURRENT_LOADER_RUNTIME_VERSION || loader->maxInterfaceVersion < XR_CURRENT_LOADER_RUNTIME_VERSION) {
        return XR_ERROR_INITIALIZATION_FAILED;
    }
    request->runtimeInterfaceVersion = XR_CURRENT_LOADER_RUNTIME_VERSION;
    request->runtimeApiVersion = XR_CURRENT_API_VERSION;
    request->getInstanceProcAddr = &Entry<kGetInstanceProcAddr, &api::GetInstanceProcAddr>::call;
    return XR_SUCCESS;
}
