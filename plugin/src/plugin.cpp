// Entry point: everything here talks to UEVR. Logic that can be tested without
// the game goes in the core library.
#include "config.hpp"
#include "engine_memory.hpp"
#include "explorer.hpp"

#include <uevr/Plugin.hpp>

#include <chrono>
#include <exception>
#include <memory>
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
            explorer_ = coc::Explorer::from_environment();
        });
    }

    void on_pre_engine_tick(uevr::API::UGameEngine* engine, float) override {
        fix_view_extensions(engine);
        if (explorer_) explorer_->tick();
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

    // Without this, the game closes with an error. See docs/saida-do-jogo.md.
    void fix_view_extensions(uevr::API::UGameEngine* engine) {
        const auto allocate = [](std::size_t size) -> void* {
            auto* const memory = uevr::API::FMalloc::get();
            return memory ? memory->malloc(static_cast<unsigned int>(size)) : nullptr;
        };
        const auto& api = uevr::API::get();
        switch (view_extensions_.update(engine, allocate)) {
        case coc::ViewExtensionsFix::Result::nothing: break;
        case coc::ViewExtensionsFix::Result::moved: api->log_info("[coc2018vr] exit fix: view extensions moved to memory of the game"); break;
        case coc::ViewExtensionsFix::Result::unexpected: api->log_warn("[coc2018vr] exit fix: off, the engine is not as expected"); break;
        case coc::ViewExtensionsFix::Result::no_memory: api->log_warn("[coc2018vr] exit fix: off, no memory from the game"); break;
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
    coc::ViewExtensionsFix view_extensions_;
    std::unique_ptr<coc::Explorer> explorer_; // null unless a developer asks for it
    Clock::time_point next_poll_{};
};

CocPlugin g_plugin;

} // namespace
