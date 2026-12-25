#include "recorder.hpp"

#include <windows.h>

#include <share.h>

namespace coc::sim {

Recorder::Recorder(std::filesystem::path directory) : directory_(std::move(directory)) {
    std::error_code ignored;
    std::filesystem::create_directories(directory_, ignored);
    std::filesystem::remove(directory_ / L"calls.csv", ignored);
    log_ = open(L"headset.log");
    frames_ = open(L"frames.csv");
    haptics_ = open(L"haptics.csv");
    if (frames_) std::fputs("frame,time_s,interval_ms,wait_ms,missed,layers\n", frames_);
    if (haptics_) std::fputs("time_s,hand,amplitude,duration_ms,frequency_hz\n", haptics_);
    flush();
}

Recorder::~Recorder() {
    for (std::FILE* const file : {log_, frames_, haptics_}) {
        if (file) std::fclose(file);
    }
}

// Others may read the file while the game runs.
std::FILE* Recorder::open(const wchar_t* name) const {
    return _wfsopen((directory_ / name).c_str(), L"w", _SH_DENYWR);
}

void Recorder::log(std::string_view text) {
    std::lock_guard lock(mutex_);
    if (!log_) return;
    SYSTEMTIME now;
    GetLocalTime(&now);
    std::fprintf(log_, "%02d:%02d:%02d.%03d %.*s\n", now.wHour, now.wMinute, now.wSecond, now.wMilliseconds,
                 static_cast<int>(text.size()), text.data());
    std::fflush(log_);
}

void Recorder::error(const char* function, const std::string& result, const std::string& reason) {
    const std::string text = std::string("ERROR ") + function + " -> " + result + (reason.empty() ? "" : ": " + reason);
    std::uint64_t count{};
    {
        std::lock_guard lock(mutex_);
        count = ++errors_[text];
    }
    std::uint64_t power = 1;
    while (power < count) power *= 10;
    if (power == count) log(count == 1 ? text : text + " (" + std::to_string(count) + " times)");
}

void Recorder::frame(const Frame& frame) {
    std::lock_guard lock(mutex_);
    ++frame_count_;
    if (!frames_) return;
    std::fprintf(frames_, "%llu,%.4f,%.3f,%.3f,%lld,%u\n", static_cast<unsigned long long>(frame_count_), frame.time,
                 frame.interval, frame.wait, static_cast<long long>(frame.missed), frame.layers);
}

void Recorder::haptic(double time, const char* hand, float amplitude, XrDuration duration, float frequency) {
    std::lock_guard lock(mutex_);
    if (!haptics_) return;
    // The shortest pulse the headset can make has no length of its own.
    const std::string length = duration == XR_MIN_HAPTIC_DURATION ? "min" : std::to_string(static_cast<double>(duration) / 1e6);
    std::fprintf(haptics_, "%.4f,%s,%.3f,%s,%.1f\n", time, hand, amplitude, length.c_str(), frequency);
    std::fflush(haptics_);
}

void Recorder::calls(const std::vector<CallCount>& counts) {
    // Replaced in one step, so that a game killed here does not leave half a file.
    const auto path = directory_ / L"calls.csv", draft = directory_ / L"calls.tmp";
    if (std::FILE* file = open(L"calls.tmp")) {
        std::fputs("function,calls,errors\n", file);
        for (const CallCount& count : counts) {
            if (count.calls == 0) continue;
            std::fprintf(file, "%s,%llu,%llu\n", count.name, static_cast<unsigned long long>(count.calls),
                         static_cast<unsigned long long>(count.errors));
        }
        std::fclose(file);
        MoveFileExW(draft.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
    }
}

void Recorder::flush() {
    std::lock_guard lock(mutex_);
    if (frames_) std::fflush(frames_);
    if (haptics_) std::fflush(haptics_);
}

std::string result_name(XrResult result) {
#define NAME(value) \
    case value: return #value;
    switch (result) {
        NAME(XR_SUCCESS) NAME(XR_TIMEOUT_EXPIRED) NAME(XR_SESSION_LOSS_PENDING) NAME(XR_EVENT_UNAVAILABLE)
        NAME(XR_SPACE_BOUNDS_UNAVAILABLE) NAME(XR_SESSION_NOT_FOCUSED) NAME(XR_FRAME_DISCARDED)
        NAME(XR_ERROR_VALIDATION_FAILURE) NAME(XR_ERROR_RUNTIME_FAILURE) NAME(XR_ERROR_OUT_OF_MEMORY)
        NAME(XR_ERROR_API_VERSION_UNSUPPORTED) NAME(XR_ERROR_INITIALIZATION_FAILED) NAME(XR_ERROR_FUNCTION_UNSUPPORTED)
        NAME(XR_ERROR_FEATURE_UNSUPPORTED) NAME(XR_ERROR_EXTENSION_NOT_PRESENT) NAME(XR_ERROR_LIMIT_REACHED)
        NAME(XR_ERROR_SIZE_INSUFFICIENT) NAME(XR_ERROR_HANDLE_INVALID) NAME(XR_ERROR_INSTANCE_LOST)
        NAME(XR_ERROR_SESSION_RUNNING) NAME(XR_ERROR_SESSION_NOT_RUNNING) NAME(XR_ERROR_SESSION_LOST)
        NAME(XR_ERROR_SYSTEM_INVALID) NAME(XR_ERROR_PATH_INVALID) NAME(XR_ERROR_PATH_COUNT_EXCEEDED)
        NAME(XR_ERROR_PATH_FORMAT_INVALID) NAME(XR_ERROR_PATH_UNSUPPORTED) NAME(XR_ERROR_LAYER_INVALID)
        NAME(XR_ERROR_LAYER_LIMIT_EXCEEDED) NAME(XR_ERROR_SWAPCHAIN_RECT_INVALID)
        NAME(XR_ERROR_SWAPCHAIN_FORMAT_UNSUPPORTED) NAME(XR_ERROR_ACTION_TYPE_MISMATCH) NAME(XR_ERROR_SESSION_NOT_READY)
        NAME(XR_ERROR_SESSION_NOT_STOPPING) NAME(XR_ERROR_TIME_INVALID) NAME(XR_ERROR_REFERENCE_SPACE_UNSUPPORTED)
        NAME(XR_ERROR_FORM_FACTOR_UNSUPPORTED) NAME(XR_ERROR_CALL_ORDER_INVALID) NAME(XR_ERROR_GRAPHICS_DEVICE_INVALID)
        NAME(XR_ERROR_POSE_INVALID) NAME(XR_ERROR_INDEX_OUT_OF_RANGE) NAME(XR_ERROR_VIEW_CONFIGURATION_TYPE_UNSUPPORTED)
        NAME(XR_ERROR_ENVIRONMENT_BLEND_MODE_UNSUPPORTED) NAME(XR_ERROR_ACTIONSET_NOT_ATTACHED)
        NAME(XR_ERROR_ACTIONSETS_ALREADY_ATTACHED) NAME(XR_ERROR_GRAPHICS_REQUIREMENTS_CALL_MISSING)
    default: return (result > 0 ? "XR_UNKNOWN_SUCCESS_" : "XR_UNKNOWN_FAILURE_") + std::to_string(result);
    }
#undef NAME
}

} // namespace coc::sim
