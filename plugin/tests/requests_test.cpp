#include "requests.hpp"

#include "check.hpp"

using namespace coc;

namespace {

void reads_requests() {
    const auto parsed = parse_requests("# comment\n"
                                       "\r\n"
                                       "0 classes *Player*\n"
                                       "  12.5\tvalues pawn.Mesh  *Light* # why\r\n"
                                       "13 class Character_Player_Base_C\n"
                                       "14 run open Some_Map?a=1 b\n"
                                       "15 call pawn  AddItem ItemSheet_Lamp_C 1 true\n"
                                       "16 cvars r.*Blur*\n"
                                       "17 view\n"
                                       "18 config turn = snap\n");
    CHECK(parsed.errors.empty());
    CHECK(parsed.requests.size() == 8);
    if (parsed.requests.size() != 8) return;
    CHECK(parsed.requests[0].verb == Verb::classes && parsed.requests[0].subject == "*Player*" && parsed.requests[0].line == 3);
    const Request& values = parsed.requests[1];
    CHECK(values.time == 12.5 && values.verb == Verb::values && values.subject == "pawn.Mesh" && values.filter == "*Light*");
    CHECK(parsed.requests[2].verb == Verb::describe && parsed.requests[2].filter == "*");
    CHECK(parsed.requests[3].verb == Verb::run && parsed.requests[3].subject == "open Some_Map?a=1 b");
    const Request& call = parsed.requests[4];
    CHECK(call.verb == Verb::call && call.subject == "pawn" && call.filter == "AddItem");
    CHECK((call.arguments == std::vector<std::string>{"ItemSheet_Lamp_C", "1", "true"}));
    CHECK(parsed.requests[5].verb == Verb::cvars && parsed.requests[5].subject == "r.*Blur*");
    CHECK(parsed.requests[6].verb == Verb::view && parsed.requests[6].subject.empty());
    CHECK(parsed.requests[7].verb == Verb::config && parsed.requests[7].subject == "turn = snap");
}

void tells_what_is_wrong() {
    for (const char* line : {"classes *", "-1 classes *", "nan classes *", "1 list *", "1 values", "1 run", "1 config", "1 class A b c", "1 call pawn", "1 view a", "1", "1 goto a 5", "1 goto a 5 b", "1 touch a up 3", "1 touch a left", "1 set a B", "1 set a B yes"}) {
        const auto parsed = parse_requests(std::string("\n") + line);
        CHECK(parsed.requests.empty());
        CHECK(parsed.errors.size() == 1 && parsed.errors[0].starts_with("line 2: "));
    }
    // One bad line does not hide the others.
    CHECK(parse_requests("x\n1 classes *").requests.size() == 1);
    CHECK(parse_requests("").requests.empty());
}

void reads_places() {
    const auto parsed = parse_requests("1 goto @Door 90 -45\n2 touch @Door left 2.5");
    CHECK(parse_requests("1 set pawn.A Radius 2.5\n1 set pawn.A bNeed off").errors.empty());
    CHECK(parse_requests("1 goto @Door 90 front").errors.empty());
    CHECK(parsed.errors.empty() && parsed.requests.size() == 2);
    CHECK(parsed.requests[0].verb == Verb::go && parsed.requests[0].subject == "@Door" && parsed.requests[0].arguments == (std::vector<std::string>{"90", "-45"}));
    CHECK(parsed.requests[1].verb == Verb::touch && parsed.requests[1].arguments == (std::vector<std::string>{"left", "2.5"}));
}

void matches_names() {
    CHECK(matches("*", ""));
    CHECK(matches("*", "anything"));
    CHECK(matches("mesh", "Mesh"));
    CHECK(!matches("mesh", "Mesh1P"));
    CHECK(!matches("mesh1p", "Mesh"));
    CHECK(matches("*light*", "FlashLightMesh"));
    CHECK(matches("io_*door*", "IO_Actor_Door5"));
    CHECK(matches("*ab", "aab"));
    CHECK(!matches("*ab", "aba"));
    CHECK(!matches("", "a"));
}

void reads_paths() {
    CHECK((parse_path("pawn") == std::vector<PathStep>{{"pawn", {}}}));
    CHECK((parse_path("pawn.List[2].Mesh") == std::vector<PathStep>{{"pawn", {}}, {"List", 2}, {"Mesh", {}}}));
    for (const char* path : {"", ".", "pawn.", ".a", "a..b", "a[", "a[]", "a[x]", "a[-1]", "[1]", "a[1]b"}) CHECK(parse_path(path).empty());
}

} // namespace

int main() {
    reads_requests();
    tells_what_is_wrong();
    reads_places();
    matches_names();
    reads_paths();
    return test_result();
}
