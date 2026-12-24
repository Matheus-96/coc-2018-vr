#include "menu_button.hpp"

namespace coc {
namespace {

constexpr double kBack = 0.5, kRecentre = 1.0; // held for this long, in seconds
constexpr double kPress = 0.1; // that the game sees

} // namespace

MenuButton::Output MenuButton::update(bool touch, bool start, double now) {
    Output out;
    const bool held = touch || start;
    if (held && !held_) {
        since_ = now;
        touch_ = recentred_ = false;
    }
    if (held) {
        touch_ = touch_ || touch;
        if (!recentred_ && now - since_ >= kRecentre) out.recentre = recentred_ = true;
    } else if (held_ && !recentred_) {
        const bool back = touch_ && now - since_ >= kBack;
        (back ? back_until_ : start_until_) = now + kPress;
    }
    held_ = held;
    out.start = !held && now < start_until_;
    out.back = !held && now < back_until_;
    return out;
}

} // namespace coc
