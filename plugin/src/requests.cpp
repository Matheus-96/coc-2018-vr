#include "requests.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <utility>

namespace coc {
namespace {

constexpr std::string_view kBlank = " \t\r";

constexpr std::pair<std::string_view, Verb> kVerbs[] = {
    {"classes", Verb::classes}, {"class", Verb::describe},        {"objects", Verb::objects},
    {"values", Verb::values},   {"components", Verb::components}, {"call", Verb::call},
    {"run", Verb::run},         {"cvars", Verb::cvars},           {"view", Verb::view},
    {"config", Verb::config},    {"bones", Verb::bones},
    {"goto", Verb::go},         {"touch", Verb::touch},
    {"set", Verb::set},
};

std::string_view trim(std::string_view text) {
    const auto first = text.find_first_not_of(kBlank);
    if (first == std::string_view::npos) return {};
    return text.substr(first, text.find_last_not_of(kBlank) - first + 1);
}

std::string_view next_word(std::string_view& text) {
    text = trim(text);
    const auto word = text.substr(0, text.find_first_of(kBlank));
    text = trim(text.substr(word.size()));
    return word;
}

template <typename T> std::optional<T> number(std::string_view word) {
    T value{};
    const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), value);
    if (error != std::errc{} || end != word.data() + word.size()) return std::nullopt;
    return value;
}

char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

// Returns what is wrong with the line, or null.
const char* parse_line(std::string_view line, Request& request) {
    const auto time = number<double>(next_word(line));
    if (!time || !std::isfinite(*time) || *time < 0) return "invalid time";
    request.time = *time;
    const auto verb = std::ranges::find(kVerbs, next_word(line), &std::pair<std::string_view, Verb>::first);
    if (verb == std::end(kVerbs)) return "expected classes, class, objects, values, components, cvars, view, call, run, config, bones, goto, touch or set";
    request.verb = verb->second;
    if (request.verb == Verb::view) return line.empty() ? nullptr : "too many words";
    if (line.empty()) return "expected what to look for";
    if (request.verb == Verb::run || request.verb == Verb::config) {
        request.subject = line;
        return nullptr;
    }
    request.subject = next_word(line);
    if (request.verb == Verb::call && line.empty()) return "expected the function to call";
    if (request.verb == Verb::go || request.verb == Verb::touch) {
        while (!line.empty()) request.arguments.emplace_back(next_word(line));
        if (request.verb == Verb::go) {
            return request.arguments.size() == 2 && number<float>(request.arguments[0]) && (request.arguments[1] == "front" || number<float>(request.arguments[1])) ? nullptr : "expected a distance, and a direction or front";
        }
        const bool hand = !request.arguments.empty() && (request.arguments[0] == "left" || request.arguments[0] == "right");
        return hand && request.arguments.size() == 2 && number<float>(request.arguments[1]) ? nullptr : "expected left or right and a distance";
    }
    if (request.verb == Verb::set) {
        request.filter = next_word(line);
        request.arguments.emplace_back(next_word(line));
        const std::string& value = request.arguments[0];
        return line.empty() && (value == "on" || value == "off" || number<float>(value)) ? nullptr : "expected a property, and a number, on or off";
    }
    if (!line.empty()) request.filter = next_word(line);
    while (request.verb == Verb::call && !line.empty()) request.arguments.emplace_back(next_word(line));
    return line.empty() ? nullptr : "too many words";
}

} // namespace

ParsedRequests parse_requests(std::string_view text) {
    ParsedRequests result;
    for (int number = 1; !text.empty(); ++number) {
        const auto end = std::min(text.find('\n'), text.size());
        const auto whole = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        const auto line = trim(whole.substr(0, whole.find('#')));
        if (line.empty()) continue;
        Request request;
        request.line = number;
        if (const char* problem = parse_line(line, request)) {
            result.errors.push_back("line " + std::to_string(number) + ": " + problem);
        } else {
            result.requests.push_back(std::move(request));
        }
    }
    return result;
}

bool matches(std::string_view pattern, std::string_view name) {
    std::size_t p = 0, n = 0, star = std::string_view::npos, resume = 0;
    while (n < name.size()) {
        if (p < pattern.size() && pattern[p] == '*') {
            star = p++;
            resume = n;
        } else if (p < pattern.size() && lower(pattern[p]) == lower(name[n])) {
            ++p;
            ++n;
        } else if (star != std::string_view::npos) {
            // The last * takes one more letter.
            p = star + 1;
            n = ++resume;
        } else {
            return false;
        }
    }
    return pattern.find_first_not_of('*', p) == std::string_view::npos;
}

std::vector<PathStep> parse_path(std::string_view path) {
    std::vector<PathStep> steps;
    for (;;) {
        const auto dot = path.find('.');
        std::string_view name = path.substr(0, dot);
        PathStep step;
        if (const auto bracket = name.find('['); bracket != std::string_view::npos) {
            if (!name.ends_with(']')) return {};
            step.index = number<int>(name.substr(bracket + 1, name.size() - bracket - 2));
            if (!step.index || *step.index < 0) return {};
            name = name.substr(0, bracket);
        }
        if (name.empty()) return {};
        step.name = name;
        steps.push_back(std::move(step));
        if (dot == std::string_view::npos) return steps;
        path.remove_prefix(dot + 1);
    }
}

} // namespace coc
