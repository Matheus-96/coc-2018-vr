// Entry point: everything here talks to UEVR. Logic that can be tested without
// the game goes in the core library.
#include "config.hpp"

#include <uevr/Plugin.hpp>

#include <chrono>
#include <exception>
#include <optional>

namespace {

using Clock = std::chrono::steady_clock;

constexpr auto kConfigInterval = std::chrono::seconds(1);
constexpr auto kConfigName = L"coc2018vr.ini";

class CocPlugin : public uevr::Plugin {
public:
    void on_initialize() override {
        const auto& api = uevr::API::get();
        api->log_info("[coc2018vr] version %s loaded", COC2018VR_VERSION);
        guarded([&] {
            config_.emplace(api->get_persistent_dir(kConfigName));
            poll_config();
        });
    }

    void on_pre_engine_tick(uevr::API::UGameEngine*, float) override {
        if (Clock::now() < next_poll_) return;
        guarded([&] { poll_config(); });
    }

private:
    // An exception that reaches UEVR would close the game.
    template <typename Function> void guarded(Function function) {
        try {
            function();
        } catch (const std::exception& error) {
            uevr::API::get()->log_error("[coc2018vr] configuration disabled: %s", error.what());
            config_.reset();
        }
    }

    void poll_config() {
        next_poll_ = Clock::now() + kConfigInterval;
        if (!config_) return;
        const auto loaded = config_->poll();
        if (!loaded) return;

        settings_ = loaded->settings;
        const auto& api = uevr::API::get();
        for (const auto& warning : loaded->warnings) {
            api->log_warn("[coc2018vr] config: %s", warning.c_str());
        }
        api->log_info("[coc2018vr] config: main_hand=%s", settings_.main_hand == coc::Hand::left ? "left" : "right");
    }

    std::optional<coc::ConfigFile> config_;
    coc::Settings settings_;
    Clock::time_point next_poll_{};
};

CocPlugin g_plugin;

} // namespace
