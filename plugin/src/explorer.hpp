// Lists classes, properties, functions and objects of the game in a file. A tool
// for whoever develops the mod: it does nothing unless the process has the
// variable COC2018VR_EXPLORE. See docs/mapa-do-jogo.md.
#pragma once

#include "math.hpp"
#include "requests.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace coc {

class Explorer {
public:
    // Null when the tool is off, which is the normal case.
    static std::unique_ptr<Explorer> from_environment();

    // Whether the simulated headset began another script since the last call, so
    // that there are other requests to read. Always false when the player plays.
    static bool has_new_requests();

    ~Explorer();
    Explorer(const Explorer&) = delete;
    Explorer& operator=(const Explorer&) = delete;

    // To be called on the game thread, which owns the objects.
    void tick();
    // Where the image of an eye was made from, after UEVR and the plugin.
    void see(int eye, Vec3 position, Rotator rotation);

private:
    Explorer(std::vector<Request> requests, std::FILE* out);
    double time() const;

    // Both return what went wrong, or an empty text. See docs/mapa-do-jogo.md.
    std::string go(const Request& request) const;
    std::string touch(const Request& request) const;

    struct Eye {
        Vec3 position;
        Rotator rotation;
    };

    std::map<int, Eye> eyes_; // by the number the engine gives to the view
    std::vector<Request> requests_;
    std::size_t next_ = 0;
    std::FILE* out_;
    std::chrono::steady_clock::time_point started_ = std::chrono::steady_clock::now();
};

} // namespace coc
