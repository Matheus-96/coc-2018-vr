// Entry point: everything here talks to UEVR. Logic that can be tested without
// the game goes in the core library.
#include "carrying.hpp"
#include "config.hpp"
#include "controls.hpp"
#include "effects.hpp"
#include "engine_memory.hpp"
#include "explorer.hpp"
#include "game_screen.hpp"
#include "inspecting.hpp"
#include "panel.hpp"
#include "player.hpp"
#include "overlay.hpp"
#include "player_hands.hpp"
#include "room.hpp"
#include "shooting.hpp"
#include "signs.hpp"
#include "using.hpp"
#include "vignette.hpp"
#include "writing.hpp"

#include <uevr/Plugin.hpp>

#include <array>
#include <atomic>
#include <chrono>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

constexpr auto kConfigInterval = std::chrono::seconds(1);
constexpr float kNothingClear = -60; // the angle of a vignette that covers all the view

// What the mod writes, by the angle that a line takes at the eyes.
constexpr int kFont = 48, kDot = 32; // pixels
constexpr float kLine = 1.6f * 0.0174532925f; // radians, of a line of the subtitle
constexpr float kPromptLine = 0.9f; // of that one
constexpr float kDotAngle = 0.7f * 0.0174532925f;
constexpr float kBeamWidth = 0.004f; // metres
constexpr float kGlowAngle = 0.35f * 0.0174532925f;
constexpr float kForgotten = 1; // seconds without a subtitle, after which the next opens ahead

class CocPlugin : public uevr::Plugin {
public:
    void on_initialize() override {
        const auto& api = uevr::API::get();
        api->log_info("[coc2018vr] version %s loaded", COC2018VR_VERSION);
        guarded([&] {
            config_.emplace(api->get_persistent_dir(coc::kSettingsFile));
            poll_config();
            next_poll_ = {}; // the rest of it, in the first tick
            read_requests();
        });
    }

    void on_pre_engine_tick(uevr::API::UGameEngine* engine, float delta) override {
        fix_view_extensions(engine);
        if (coc::Explorer::has_new_requests()) guarded([&] { read_requests(); });
        if (explorer_) explorer_->tick();
        effects_.tick(settings_);
        screen_.tick(delta);
        const auto shown = screen_.stable();
        const auto show = shown ? coc::show_of(*shown, settings_.dialogue_3d, settings_.scene_3d) : coc::Show::world;
        player_.tick(settings_, screen_, show, delta);
        hands_.tick(settings_, screen_, show, delta);
        carrying_.tick(settings_, screen_, hands_, {using_.at_thing(coc::kLeft), using_.at_thing(coc::kRight)}, delta);
        shooting_.tick(settings_, hands_, carrying_, delta);
        using_.tick(settings_, screen_, hands_, carrying_);
        inspecting_.tick(settings_, screen_, room_);
        const bool flat = show == coc::Show::flat;
        if (flat != flat_) {
            flat_ = flat;
            uevr::API::get()->log_info("[coc2018vr] panel: the whole image %s", flat ? "on" : "off");
            show_flat();
        }
        const bool panel = shown && coc::opens_panel(*shown);
        // In the world, the rest of the interface is on the same panel, which
        // comes along for as long as the player plays.
        const bool hud = shown == coc::Screen::game && settings_.hud_follow > 0;
        if (!panel && !hud) room_.close_panel();
        else if (!room_.panel_open() || player_.was_recentred() || (panel && !was_panel_)) room_.open_panel();
        else room_.follow_panel(panel ? settings_.panel_follow : settings_.hud_follow, delta, hud);
        was_panel_ = panel;
        write(shown, show, delta);
        // Nothing is drawn over a flat image, which is in the same place.
        const float darkness = shown == coc::Screen::video ? 1 : settings_.panel_background / 100;
        const float background = darkness_.update(show == coc::Show::panel, darkness, delta);
        background_ = flat ? 0 : background;
        vignette_ = flat ? 0 : player_.vignette();
        controls_.tick(settings_, shown, room_);
        vignette_angle_ = settings_.vignette_angle;
        if (Clock::now() < next_poll_) return;
        guarded([&] { poll_config(); });
        shape_panel();
    }

    void on_post_engine_tick(uevr::API::UGameEngine*, float) override { using_.after_tick(); }

    // On the render thread, with the image of the game done and still not sent.
    void on_pre_slate_draw_window(UEVR_FSlateRHIRendererHandle, UEVR_FViewportInfoHandle) override {
        const float strength = vignette_;
        if (strength > 0 && !vignette_failed_) draw_vignette(strength, vignette_angle_);
        const float background = background_;
        if (background > 0 && !vignette_failed_) draw_vignette(background, kNothingClear);
    }

    void on_device_reset() override {
        painter_.reset();
        vignette_failed_ = false;
        coc::reset_signs();
    }

    void on_xinput_get_state(uint32_t* result, uint32_t index, XINPUT_STATE* state) override {
        if (!result || !state) return;
        player_.read_gamepad(*result, index, *state);
        using_.read_gamepad(*result, index, *state);
        shooting_.read_gamepad(*result, index, *state);
        controls_.read_gamepad(*result, index, *state);
        player_.see_buttons(*result, index, *state);
    }

    void on_pre_calculate_stereo_view_offset(UEVR_StereoRenderingDeviceHandle, int, float units_per_meter, UEVR_Vector3f* position, UEVR_Rotatorf* rotation, bool is_double) override {
        if (is_double || !position || !rotation) return; // not Unreal 4
        effects_.soften_sanity(settings_);
        coc::Vec3 place{position->x, position->y, position->z};
        coc::Rotator turn{rotation->pitch, rotation->yaw, rotation->roll};
        player_.move_camera(place, turn, units_per_meter);
        const float scale = player_.units_per_meter(units_per_meter);
        hands_.draw(place, turn, room_.tracking(scale));
        if (!flat_) room_.move_camera(place, turn, scale);
        camera_ = {place, coc::quat_from_rotator(turn)};
        tracking_ = room_.current(scale);
        *position = {place.x, place.y, place.z};
        *rotation = {turn.pitch, turn.yaw, turn.roll};
    }

    void on_post_calculate_stereo_view_offset(UEVR_StereoRenderingDeviceHandle, int eye, float, UEVR_Vector3f* position, UEVR_Rotatorf* rotation, bool is_double) override {
        if (!explorer_ || is_double || !position || !rotation) return;
        explorer_->see(eye, {position->x, position->y, position->z}, {rotation->pitch, rotation->yaw, rotation->roll});
    }

private:
    // Null when nobody asks for anything, which is the normal case.
    void read_requests() {
        explorer_.reset(); // closes its file
        explorer_ = coc::Explorer::from_environment();
        if (explorer_) controls_.log_input();
    }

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

    // The subtitle and the prompts, in the room.
    void write(std::optional<coc::Screen> shown, coc::Show show, float delta) {
        if (!shown) return coc::show_signs({}); // nothing of the game is there to read or hide
        if (!draws_ && !signs_tried_) {
            signs_tried_ = true; // once: UEVR has its runtime by the first screen
            draws_ = coc::start_signs();
        }
        const bool spoken = *shown != coc::Screen::menu && *shown != coc::Screen::inventory && *shown != coc::Screen::document && *shown != coc::Screen::loading;
        const bool draws = draws_ && coc::signs_work();
        const auto writing = writing_.read(settings_, draws, shown == coc::Screen::game && show == coc::Show::world);
        if (!draws) return;

        std::vector<coc::Sign> signs;
        const coc::Pose head = coc::headset();
        const float size = settings_.subtitle_size / 100;
        silent_ += delta;
        if (spoken && !writing.subtitle.empty()) {
            if (silent_ > kForgotten) subtitle_place_.reset();
            silent_ = 0;
            const float metres = settings_.subtitle_distance * kLine * size / kFont; // per pixel
            const auto picture = draw(subtitle_, writing.subtitle);
            const auto pose = subtitle_place_.update(head, settings_.subtitle_distance, settings_.subtitle_angle, settings_.subtitle_follow, delta);
            signs.push_back({picture, pose, metres * static_cast<float>(picture->width)});
        }
        if (const auto& line = shooting_.line(); line && settings_.laser) {
            if (!beam_ || beam_opacity_ != settings_.laser_opacity) {
                beam_opacity_ = settings_.laser_opacity;
                beam_ = std::make_shared<const coc::Picture>(coc::draw_beam(beam_opacity_ / 100));
                glow_ = std::make_shared<const coc::Picture>(coc::draw_glow(beam_opacity_ / 100));
            }
            const coc::Vec3 to = coc::stage_from_world(camera_, line->to, tracking_);
            const coc::Strip strip = coc::strip_between(coc::stage_from_world(camera_, line->from, tracking_), to, head.position);
            signs.push_back({beam_, strip.pose, strip.length, kBeamWidth});
            signs.push_back({glow_, {to, coc::facing(to, head.position)}, coc::length(to - head.position) * kGlowAngle});
        }
        std::size_t prompt = 0;
        for (const auto& [world, label] : writing.prompts) {
            if (signs.size() == coc::kMostSigns) break;
            const coc::Vec3 place = coc::stage_from_world(camera_, world, tracking_);
            const float away = coc::length(place - head.position);
            std::shared_ptr<const coc::Picture> picture;
            float width = away * kDotAngle;
            if (label.empty()) picture = dot_;
            else {
                picture = draw(prompts_[prompt++], label);
                width = away * kLine * kPromptLine / kFont * static_cast<float>(picture->width);
            }
            signs.push_back({picture, {place, coc::facing(place, head.position)}, width});
        }
        coc::show_signs(std::move(signs));
    }

    struct Drawn {
        std::wstring text;
        std::shared_ptr<const coc::Picture> picture;
    };

    // Only drawn again when the text is another.
    static std::shared_ptr<const coc::Picture> draw(Drawn& drawn, const std::wstring& text) {
        if (!drawn.picture || drawn.text != text) {
            drawn = {text, std::make_shared<const coc::Picture>(coc::draw_caption(text, kFont, coc::kWidestPicture))};
        }
        return drawn.picture;
    }

    void draw_vignette(float strength, float clear_angle) {
        const auto& api = uevr::API::get();
        const auto* const renderer = api->param()->renderer;
        const auto* const target = uevr::API::StereoHook::get_scene_render_target();
        if (!target || !api->param()->vr->is_hmd_active()) return;
        std::array<coc::EyeEdges, 2> eyes;
        for (int eye = 0; eye < 2; ++eye) {
            UEVR_Matrix4x4f projection{};
            api->param()->vr->get_ue_projection_matrix(eye, &projection);
            const auto edges = coc::edges_of(projection.m);
            if (!edges) return;
            eyes[eye] = *edges;
        }
        vignette_failed_ = renderer->renderer_type != UEVR_RENDERER_D3D11 ||
                           !painter_.draw(static_cast<ID3D11Device*>(renderer->device), static_cast<ID3D11Texture2D*>(target->get_native_resource()), eyes, strength, clear_angle);
        if (vignette_failed_) api->log_warn("[coc2018vr] vignette: off, it could not be drawn");
    }

    // The screen of UEVR that shows the game as on a monitor, placed as the panel.
    void show_flat() const { uevr::API::get()->param()->vr->set_mod_value("VR_2DScreenMode", flat_ ? "true" : "false"); }

    // UEVR draws the panel, and the interface of the game on it. Not only once:
    // UEVR reads its own options after the plugins start, and when asked to.
    void shape_panel() const {
        const auto set = uevr::API::get()->param()->vr->set_mod_value;
        show_flat();
        set("VR_SwapControllerInputs", settings_.main_hand == coc::Hand::left ? "true" : "false");
        // The thumb rest of the main hand, with the stick of the other, is the d-pad.
        set("VR_DPadShiftingMethod", settings_.main_hand == coc::Hand::left ? "1" : "0");
        set("UI_OverlayType", settings_.panel_curve > 0 ? "1" : "0");
        set("UI_Distance", std::to_string(settings_.panel_distance).c_str());
        set("UI_Size", std::to_string(settings_.panel_height).c_str());
        set("UI_Cylinder_Angle", std::to_string(settings_.panel_curve).c_str());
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
        api->log_info("[coc2018vr] config: panel_distance=%g panel_height=%g panel_curve=%g panel_background=%g panel_follow=%g",
                      settings_.panel_distance, settings_.panel_height, settings_.panel_curve, settings_.panel_background, settings_.panel_follow);
        const auto word = [](bool on) { return on ? "on" : "off"; };
        api->log_info("[coc2018vr] config: dialogue_3d=%s scene_3d=%s", word(settings_.dialogue_3d), word(settings_.scene_3d));
        api->log_info("[coc2018vr] config: hands=%s arms=%s arm_size=%g grip_uses=%s inspect_by_hand=%s hand_size=%g hand_forward=%g hand_out=%g hand_up=%g hand_pitch=%g hand_yaw=%g hand_roll=%g", word(settings_.hands), word(settings_.arms), settings_.arm_size, word(settings_.grip_uses), word(settings_.inspect_by_hand),
                      settings_.hand_size, settings_.hand_forward, settings_.hand_out, settings_.hand_up, settings_.hand_pitch, settings_.hand_yaw, settings_.hand_roll);
        api->log_info("[coc2018vr] config: physical_items=%s holster_height=%g laser=%s laser_opacity=%g", word(settings_.physical_items), settings_.holster_height, word(settings_.laser), settings_.laser_opacity);
        api->log_info("[coc2018vr] config: subtitles=%s subtitle_distance=%g subtitle_angle=%g subtitle_size=%g subtitle_follow=%g crosshair=%s prompts=%s hud_follow=%g",
                      word(settings_.subtitles), settings_.subtitle_distance, settings_.subtitle_angle, settings_.subtitle_size, settings_.subtitle_follow,
                      word(settings_.crosshair), word(settings_.prompts), settings_.hud_follow);
        api->log_info("[coc2018vr] config: main_hand=%s follow_head=%s crouch_depth=%g turn=%s turn_speed=%g turn_angle=%g vignette=%s vignette_angle=%g motion_blur=%s depth_of_field=%s chromatic_aberration=%s camera_shake=%s sanity_effects=%g",
                      settings_.main_hand == coc::Hand::left ? "left" : "right", word(settings_.follow_head), settings_.crouch_depth, settings_.turn == coc::Turn::snap ? "snap" : "smooth",
                      settings_.turn_speed, settings_.turn_angle, word(settings_.vignette), settings_.vignette_angle, word(settings_.motion_blur), word(settings_.depth_of_field),
                      word(settings_.chromatic_aberration), word(settings_.camera_shake), settings_.sanity_effects);
    }

    std::optional<coc::ConfigFile> config_;
    coc::Settings settings_;
    coc::Effects effects_;
    coc::GameScreen screen_;
    coc::Room room_;
    coc::Controls controls_;
    bool flat_ = false;
    bool was_panel_ = false;
    coc::GameWriting writing_;
    coc::SubtitlePlace subtitle_place_;
    Drawn subtitle_;
    std::array<Drawn, coc::kMostSigns> prompts_; // more than one object may be in focus
    const std::shared_ptr<const coc::Picture> dot_ = std::make_shared<const coc::Picture>(coc::draw_dot(kDot));
    std::shared_ptr<const coc::Picture> beam_, glow_; // the laser
    float beam_opacity_ = 0;
    float silent_ = 0;
    bool signs_tried_ = false, draws_ = false;
    coc::CameraPose camera_{}; // of the game, as UEVR receives it
    coc::Tracking tracking_{}; // of UEVR, at the time of that camera
    coc::Player player_{room_};
    coc::PlayerHands hands_;
    coc::Carrying carrying_;
    coc::Shooting shooting_;
    coc::Using using_;
    coc::Inspecting inspecting_;
    coc::PanelBackground darkness_;
    coc::ViewExtensionsFix view_extensions_;
    // Given to the render thread, that owns the other two.
    std::atomic<float> vignette_ = 0, vignette_angle_ = 0, background_ = 0;
    coc::VignettePainter painter_;
    bool vignette_failed_ = false;
    std::unique_ptr<coc::Explorer> explorer_; // null unless a developer asks for it
    Clock::time_point next_poll_{};
};

CocPlugin g_plugin;

} // namespace
