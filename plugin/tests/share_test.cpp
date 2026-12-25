#include "check.hpp"
#include "share.hpp"

int main() {
    using coc::Share;
    Share weight;
    CHECK(weight.of(1, 0.5f) == 0.5f);
    CHECK(weight.of(0.5f, 0.5f) == 0.5f); // not half again
    CHECK(weight.of(0.5f, 0.25f) == 0.25f); // the option changed
    CHECK(weight.of(0.25f, 0) == 0);
    CHECK(weight.of(0, 1) == 1); // all of it comes back, even from nothing
    CHECK(weight.of(0.8f, 0.5f) == 0.4f); // the game wrote another
    return test_result();
}
