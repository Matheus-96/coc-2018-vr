// The files the simulated headset leaves for whoever reads the test afterwards.
// The game is killed at the end of a test, so nothing waits for a clean exit.
#pragma once

#include <openxr/openxr.h>

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace coc::sim {

struct CallCount {
    const char* name{};
    std::uint64_t calls{}, errors{};
};

class Recorder {
public:
    // Starts new files, replacing those of an earlier run.
    explicit Recorder(std::filesystem::path directory);
    ~Recorder();

    const std::filesystem::path& directory() const { return directory_; }

    // headset.log. Safe to call from any thread.
    void log(std::string_view text);
    // Logs the first time an error happens, and then each time its count
    // reaches a power of ten.
    void error(const char* function, const std::string& result, const std::string& reason);

    struct Frame {
        double time{};        // of the script, in seconds
        double interval{};    // since the end of the previous frame, in ms
        double wait{};        // spent inside xrWaitFrame, in ms
        std::int64_t missed{}; // refreshes that passed without a new frame
        std::uint32_t layers{};
    };
    void frame(const Frame& frame);                                                           // frames.csv
    void haptic(double time, const char* hand, float amplitude, XrDuration duration, float frequency); // haptics.csv
    void calls(const std::vector<CallCount>& counts);                                         // calls.csv
    void flush();

private:
    std::FILE* open(const wchar_t* name) const;

    std::filesystem::path directory_;
    std::mutex mutex_;
    std::FILE *log_{}, *frames_{}, *haptics_{};
    std::uint64_t frame_count_{};
    std::map<std::string, std::uint64_t> errors_;
};

std::string result_name(XrResult result);

} // namespace coc::sim
