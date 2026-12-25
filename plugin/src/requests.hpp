// What the exploration tool is asked to list, read from a text file.
// See docs/mapa-do-jogo.md.
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace coc {

enum class Verb { classes, describe, objects, values, components, cvars, view, call, run, config, bones, go, touch, set };

// "12.5 values pawn *Light*"
struct Request {
    double time{}; // seconds
    Verb verb{};
    std::string subject; // class, path of an object or, in run and config, the rest of the line
    std::string filter = "*"; // of names or, in call, the function
    std::vector<std::string> arguments; // of call, goto, touch and set
    int line{};
};

struct ParsedRequests {
    std::vector<Request> requests; // in the order of the file
    std::vector<std::string> errors; // "line N: what is wrong"
};

ParsedRequests parse_requests(std::string_view text);

// Whether the whole name fits the pattern, in which * is any text. Ignores case.
bool matches(std::string_view pattern, std::string_view name);

// A step of "pawn.GetInventory().Items[2]".
struct PathStep {
    std::string name;
    std::optional<int> index;
    bool operator==(const PathStep&) const = default;
};

// Empty if the path is not valid.
std::vector<PathStep> parse_path(std::string_view path);

} // namespace coc
