#include "writing.hpp"

#include "objects.hpp"

#include <algorithm>
#include <format>

namespace coc {
namespace {

using uevr::API;
using Object = API::UObject;

constexpr int kSearchFrames = 20; // to go through all the objects: at once would delay the frame, and slower loses the first subtitle
constexpr std::uint8_t kCollapsed = 1, kHidden = 2, kShown = 4; // ESlateVisibility; shown lets the pointer through

struct String {
    wchar_t* data;
    int count, capacity;
};

struct Objects {
    Object** data;
    int count, capacity;
};

std::wstring string(const String& value) {
    if (!value.data || value.count <= 1 || value.count > 4096) return {};
    return {value.data, static_cast<std::size_t>(value.count) - 1};
}

bool alive(const Object* object, int index) {
    const auto* const item = API::FUObjectArray::get()->get_item(index);
    return item && item->object == object;
}

bool visible(const Object* widget) {
    const auto visibility = property<std::uint8_t>(widget, L"Visibility");
    return widget && visibility != kCollapsed && visibility != kHidden;
}

// A widget, with everything in it. Hidden ones keep their place in the layout.
// The colour of a user widget does not work for this: the game draws it the same.
void hide(Object* widget, bool hidden) {
    std::uint8_t visibility = hidden ? kHidden : kShown;
    if (widget && property<std::uint8_t>(widget, L"Visibility") != visibility) widget->call_function(L"SetVisibility", &visibility);
}

// Of a block of text, which its opacity leaves.
void shade(Object* block, float alpha) {
    float colour[4]{0, 0, 0, alpha};
    if (block) block->call_function(L"SetShadowColorAndOpacity", colour);
}

// An image or a block of text.
void opacity(Object* widget, float alpha) {
    if (widget) widget->call_function(L"SetOpacity", &alpha);
}

// Only the game can read a text of it, in the language it is in.
std::wstring text(const Object* object, const wchar_t* name) {
    const auto* const data = object ? static_cast<const std::byte*>(object->get_property_data(name)) : nullptr;
    static auto* const type = API::get()->find_uobject<API::UClass>(L"Class /Script/Engine.KismetTextLibrary");
    static auto* const function = type ? type->find_function(L"Conv_TextToString") : nullptr;
    struct {
        std::byte text[24];
        String result;
    } call{};
    if (!data || !function || !*reinterpret_cast<void* const*>(data)) return {};
    std::copy_n(data, sizeof(call.text), call.text);
    type->get_class_default_object()->process_event(function, &call);
    std::wstring result = string(call.result);
    if (call.result.data) API::FMalloc::get()->free(call.result.data);
    return result;
}

} // namespace

void GameWriting::find_widgets() {
    static const int subtitle = API::FName(L"Subtitle_C").comparison_index;
    static const int cinematic = API::FName(L"Cinematic_C").comparison_index;
    static const int hud = API::FName(L"PlayerHud_C").comparison_index;
    const auto* const array = API::FUObjectArray::get();
    const int count = array->get_object_count(), end = std::min(count, next_ + count / kSearchFrames + 1);
    for (int i = next_; i < end; ++i) {
        const auto* const item = array->get_item(i);
        Object* const object = item ? reinterpret_cast<Object*>(item->object) : nullptr;
        const auto* const type = object ? object->get_class() : nullptr;
        if (!type) continue;
        const int name = type->get_fname()->comparison_index;
        auto* const list = name == subtitle ? &subtitles_ : name == cinematic ? &cinematics_ : name == hud ? &huds_ : nullptr;
        if (!list || type->get_class_default_object() == object) continue;
        if (std::ranges::none_of(*list, [&](const Found& known) { return known.object == object && known.index == i; })) list->push_back({object, i});
    }
    next_ = end;
    if (end < count) return;
    next_ = 0;
    for (auto* const list : {&subtitles_, &cinematics_, &huds_}) std::erase_if(*list, [](const Found& known) { return !alive(known.object, known.index); });
}

std::wstring GameWriting::subtitle(bool hidden) {
    std::wstring result;
    const bool change = hidden || hidden_;
    const float alpha = hidden ? 0.0f : 1.0f;
    for (const auto& [widget, index] : subtitles_) {
        if (!alive(widget, index)) continue;
        Object* const lines = property<Object*>(widget, L"Subtitle-formater");
        if (change) {
            // The words are in a box of the formater, which goes on working.
            hide(property<Object*>(lines, L"Container"), hidden);
            hide(property<Object*>(property<Object*>(widget, L"Subtitle-text"), L"SubTitle"), hidden); // its shadow too
        }
        if (!result.empty() || !visible(widget) || !ask(widget, L"IsInViewport")) continue;
        result = string(property<String>(lines, L"FinalText"));
    }
    // That of videos has the video in it, so only its text is hidden.
    for (const auto& [widget, index] : cinematics_) {
        if (!alive(widget, index)) continue;
        Object* const lines = property<Object*>(widget, L"Subtitle-formater");
        Object* const block = property<Object*>(widget, L"SubTitle");
        if (change) hide(property<Object*>(lines, L"Container"), hidden), opacity(block, alpha), shade(block, alpha);
        if (!result.empty() || !visible(widget) || !ask(widget, L"IsInViewport")) continue;
        if (visible(lines)) result = string(property<String>(lines, L"FinalText"));
        if (result.empty() && visible(block)) result = text(block, L"Text");
    }
    hidden_ = hidden;
    // The lines of the game are for its width; the caption breaks its own.
    std::erase(result, L'\r');
    std::ranges::replace(result, L'\n', L' ');
    return result;
}

std::vector<Prompt> GameWriting::prompts() {
    std::vector<Prompt> result;
    const Object* const controller = API::get()->get_player_controller(0);
    const Object* const manager = property<Object*>(controller, L"InteractionManager");
    const auto shown = property<Objects>(manager, L"Interactions");
    const auto focus = property<Objects>(manager, L"Focus");
    for (int i = 0; shown.data && i < shown.count; ++i) {
        Object* const interaction = shown.data[i];
        if (!interaction) continue;
        Object* const icon = property<Object*>(interaction, L"UI");
        for (const wchar_t* const part : {L"Interaction-icon", L"Interaction-input", L"Interaction-image"}) hide(property<Object*>(icon, part), true);
        const bool focused = focus.data && std::find(focus.data, focus.data + focus.count, interaction) != focus.data + focus.count;
        Prompt prompt;
        if (Object* const place = property<Object*>(interaction, L"VisibleLocation")) place->call_function(L"K2_GetComponentLocation", &prompt.world);
        else interaction->call_function(L"K2_GetActorLocation", &prompt.world);
        if (focused) {
            const std::wstring description = text(interaction, L"Description");
            prompt.label = description.empty() ? L"Ⓐ" : L"Ⓐ " + description;
        }
        // First, because there is a limit to how many are drawn.
        result.insert(focused ? result.begin() : result.end(), std::move(prompt));
    }
    return result;
}

void GameWriting::crosshair(bool shown, bool with_gun) {
    const bool change = !with_gun || gun_hidden_;
    gun_hidden_ = !with_gun;
    for (const auto& [hud, index] : huds_) {
        if (!alive(hud, index)) continue;
        opacity(property<Object*>(hud, L"Center"), shown ? 1.0f : 0.0f);
        if (change) hide(property<Object*>(hud, L"Gun"), !with_gun);
    }
}

Writing GameWriting::read(const Settings& settings, bool draws, bool playing) {
    find_widgets();
    // The marks at whom the game would fire at are of no use with a barrel to aim.
    crosshair(settings.crosshair, settings.crosshair || !settings.hands || !settings.physical_items);
    Writing writing;
    writing.subtitle = subtitle(draws && settings.subtitles);
    if (!settings.subtitles || !draws) writing.subtitle.clear();
    if (draws && settings.prompts && playing) writing.prompts = prompts();

    const auto& api = API::get();
    if (writing.subtitle != last_) {
        last_ = writing.subtitle;
        api->log_info("[coc2018vr] subtitle: \"%ls\"", last_.c_str());
    }
    if (writing.prompts.size() != last_prompts_) {
        last_prompts_ = writing.prompts.size();
        api->log_info("[coc2018vr] prompts: %d", static_cast<int>(last_prompts_));
    }
    return writing;
}

} // namespace coc
