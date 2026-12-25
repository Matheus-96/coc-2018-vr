#include "script.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <optional>

namespace coc::sim {
namespace {

constexpr std::size_t kHeadPosition = 0;
constexpr std::size_t kHeadRotation = 1;

enum class Kind { pose, analog, button };

struct Property {
    std::string_view name;
    Control control;
    Kind kind;
    bool left, right;
    std::size_t numbers = 1;
    float minimum = 0.0f;
};

constexpr Property kProperties[] = {
    {"pos", Control::position, Kind::pose, true, true, 3},
    {"rot", Control::rotation, Kind::pose, true, true, 3},
    {"active", Control::active, Kind::button, true, true},
    {"trigger", Control::trigger, Kind::analog, true, true},
    {"grip", Control::grip, Kind::analog, true, true},
    {"stick", Control::stick, Kind::analog, true, true, 2, -1.0f},
    {"stickclick", Control::stick_click, Kind::button, true, true},
    {"x", Control::lower_button, Kind::button, true, false},
    {"y", Control::upper_button, Kind::button, true, false},
    {"menu", Control::menu, Kind::button, true, false},
    {"a", Control::lower_button, Kind::button, false, true},
    {"b", Control::upper_button, Kind::button, false, true},
    {"system", Control::menu, Kind::button, false, true},
    {"triggertouch", Control::trigger_touch, Kind::button, true, true},
    {"sticktouch", Control::stick_touch, Kind::button, true, true},
    {"xtouch", Control::lower_touch, Kind::button, true, false},
    {"ytouch", Control::upper_touch, Kind::button, true, false},
    {"atouch", Control::lower_touch, Kind::button, false, true},
    {"btouch", Control::upper_touch, Kind::button, false, true},
    {"thumbrest", Control::thumbrest_touch, Kind::button, true, true},
};

std::vector<std::string_view> split(std::string_view line) {
    constexpr std::string_view blank = " \t\r";
    std::vector<std::string_view> words;
    line = line.substr(0, line.find('#'));
    for (;;) {
        const auto first = line.find_first_not_of(blank);
        if (first == std::string_view::npos) return words;
        const auto last = std::min(line.find_first_of(blank, first), line.size());
        words.push_back(line.substr(first, last - first));
        line.remove_prefix(last);
    }
}

template <typename T> std::optional<T> number(std::string_view word) {
    T value{};
    const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), value);
    if (error != std::errc{} || end != word.data() + word.size()) return std::nullopt;
    if constexpr (std::is_floating_point_v<T>) {
        if (!std::isfinite(value)) return std::nullopt;
    }
    return value;
}

// Yaw, pitch and roll in degrees, with the signs of Unreal.
Pose make_pose(const Value& position, const Value& rotation) {
    return {rotation_to_openxr(quat_from_rotator({.pitch = rotation[1], .yaw = rotation[0], .roll = rotation[2]})),
            {position[0], position[1], position[2]}};
}

} // namespace

Script::Script() {
    tracks_[kHeadPosition].initial = {0.0f, 1.6f, 0.0f};
    for (const Hand hand : {Hand::left, Hand::right}) {
        tracks_[index(hand, Control::position)].initial = {hand == Hand::left ? -0.2f : 0.2f, 1.2f, -0.35f};
        tracks_[index(hand, Control::active)].initial = {1.0f};
    }
}

std::size_t Script::index(Hand hand, Control control) {
    const auto first = hand == Hand::left ? 2 : 2 + static_cast<std::size_t>(Control::count);
    return first + static_cast<std::size_t>(control);
}

Value Script::Track::at(double time) const {
    Value value = initial;
    for (const Step& step : steps) {
        if (time < step.start) break;
        if (time >= step.end) {
            value = step.target;
            continue;
        }
        const auto part = static_cast<float>((time - step.start) / (step.end - step.start));
        for (std::size_t i = 0; i < value.size(); ++i) value[i] += (step.target[i] - value[i]) * part;
        break;
    }
    return value;
}

Pose Script::head(double time) const {
    return make_pose(tracks_[kHeadPosition].at(time), tracks_[kHeadRotation].at(time));
}

Pose Script::hand(Hand hand, double time) const {
    const Moved& moved = moved_[static_cast<std::size_t>(hand)];
    const auto later = [&](const Step& step) { return step.start > moved.time && step.start <= time; };
    if (moved.time >= 0 && time >= moved.time && std::ranges::none_of(tracks_[index(hand, Control::position)].steps, later)) return moved.pose;
    return make_pose(value(hand, Control::position, time), value(hand, Control::rotation, time));
}

Value Script::value(Hand hand, Control control, double time) const {
    return tracks_[index(hand, control)].at(time);
}

struct Parser {
    ParsedScript result;

    // Returns what is wrong with the line, or an empty text.
    std::string line(const std::vector<std::string_view>& words, int line_number) {
        Script& script = result.script;
        if (words[0] == "size") {
            const auto width = words.size() == 3 ? number<int>(words[1]) : std::nullopt;
            const auto height = words.size() == 3 ? number<int>(words[2]) : std::nullopt;
            if (!width || !height || *width < 1 || *height < 1 || *width > 8192 || *height > 8192) return "invalid size";
            script.eye_width = *width;
            script.eye_height = *height;
            script.has_size = true;
            return {};
        }
        if (words[0] == "rate") {
            const auto rate = words.size() == 2 ? number<float>(words[1]) : std::nullopt;
            if (!rate || *rate < 1.0f || *rate > 1000.0f) return "invalid rate";
            script.refresh_rate = *rate;
            script.has_rate = true;
            return {};
        }

        const auto range = words[0].find("..");
        const auto start = number<double>(words[0].substr(0, range));
        const auto end = range == std::string_view::npos ? start : number<double>(words[0].substr(range + 2));
        if (!start || !end || *start < 0 || *end < *start) return "invalid time";

        if (words.size() == 3 && words[1] == "capture") {
            constexpr std::string_view allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_";
            const bool repeated = std::ranges::find(script.captures, words[2], &Capture::name) != script.captures.end();
            if (repeated || words[2].find_first_not_of(allowed) != std::string_view::npos) {
                return "invalid or repeated capture name";
            }
            script.captures.push_back({*start, std::string(words[2])});
            script.end = std::max(script.end, *start);
            return {};
        }

        const bool head = words.size() > 1 && words[1] == "head";
        const bool left = words.size() > 1 && words[1] == "left";
        const bool right = words.size() > 1 && words[1] == "right";
        if (!head && !left && !right) return "expected head, left, right or capture";
        const auto property = std::ranges::find_if(kProperties, [&](const Property& p) {
            return words.size() > 2 && p.name == words[2] && (head ? p.kind == Kind::pose : left ? p.left : p.right);
        });
        if (property == std::end(kProperties)) return "unknown control";

        Script::Step step{*start, *end, {}, line_number};
        bool valid = words.size() == 3 + property->numbers;
        for (std::size_t i = 0; valid && i < property->numbers; ++i) {
            const auto value = number<float>(words[3 + i]);
            valid = value.has_value();
            step.target[i] = value.value_or(0.0f);
        }
        if (!valid) return property->numbers == 1 ? "expected 1 number" : "expected " + std::to_string(property->numbers) + " numbers";
        for (std::size_t i = 0; property->kind != Kind::pose && i < property->numbers; ++i) {
            const float value = step.target[i];
            const bool halfway = property->kind == Kind::button && value != 0.0f && value != 1.0f;
            if (value < property->minimum || value > 1.0f || halfway) return "value out of range";
        }
        if (property->kind == Kind::button && *end != *start) return "a button changes at once, without a range of time";

        const std::size_t track = head ? (property->control == Control::position ? kHeadPosition : kHeadRotation)
                                       : Script::index(left ? Hand::left : Hand::right, property->control);
        auto& steps = script.tracks_[track].steps;
        const auto next = std::ranges::upper_bound(steps, step.start, {}, &Script::Step::start);
        const auto overlap = [](const Script::Step& a, const Script::Step& b) { return b.start < a.end || b.start == a.start; };
        if (next != steps.begin() && overlap(*std::prev(next), step)) return "overlaps line " + std::to_string(std::prev(next)->line);
        if (next != steps.end() && overlap(step, *next)) return "overlaps line " + std::to_string(next->line);
        steps.insert(next, step);
        script.end = std::max(script.end, *end);
        return {};
    }
};

ParsedScript parse_script(std::string_view text) {
    Parser parser;
    for (int line_number = 1; !text.empty(); ++line_number) {
        const auto end = std::min(text.find('\n'), text.size());
        const auto words = split(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
        if (words.empty()) continue;
        const std::string error = parser.line(words, line_number);
        if (!error.empty()) parser.result.errors.push_back("line " + std::to_string(line_number) + ": " + error);
    }
    std::ranges::stable_sort(parser.result.script.captures, {}, &Capture::time);
    return std::move(parser.result);
}

} // namespace coc::sim
