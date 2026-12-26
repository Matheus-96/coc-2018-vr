#include "belongings.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace coc {
namespace {

using At = Belonging::At;

constexpr float kAnswer = 2.5f; // seconds that the game takes, at most, to do what it is asked
constexpr int kTries = 3;
constexpr float kSlack = 5; // centimetres, so that a hand at the edge does not come and go
constexpr float kRow = 0.14f; // metres
constexpr float kSmooth = 20; // of the speed of a hand, per second
constexpr float kNeckTurns = 30; // degrees
constexpr float kGlance = 20; // degrees per second, that the head at rest does not reach
constexpr float kSettles = 1.5f; // seconds at rest, before the chest follows
constexpr float kChestTurns = 30; // degrees per second

// Whether the game is to have it taken out. A light on the floor is left as the
// game has it, lit or not: its button, and another light, put it out from there.
bool wanted(const Belonging& thing, bool shown) {
    return thing.at == At::hand || (thing.at == At::floor && thing.spot != Spot::weapon && shown);
}

} // namespace

Torso torso_of(const Shoulders& shoulders, float units_per_meter) {
    return {(shoulders.at[kLeft] + shoulders.at[kRight]) * 0.5f, shoulders.chest, units_per_meter};
}

float Facing::update(float head, float body, bool looks_down, float seconds) {
    const float game = shortest(body - head);
    float own = known_ ? shortest(yaw_ - head) : game;
    // Walking and recentring turn the body to where the player really faces.
    if (known_ && std::fabs(shortest(body - body_)) > 0.01f && std::fabs(game) < std::fabs(own)) own = game;
    const bool rests = known_ && !looks_down && std::fabs(shortest(head - head_)) <= kGlance * seconds;
    if (seconds > 0) still_ = rests ? still_ + seconds : 0;
    if (still_ >= kSettles) own -= std::clamp(own, -kChestTurns * seconds, kChestTurns * seconds);
    known_ = true;
    head_ = head;
    body_ = body;
    return yaw_ = shortest(head + std::clamp(own, -kNeckTurns, kNeckTurns));
}

Vec3 place_of(Spot spot, const Torso& torso, int main_side, float height, int row) {
    const float main = main_side == kRight ? 1.0f : -1.0f;
    // Ahead, to the main side and up, in metres.
    Vec3 from;
    switch (spot) {
    case Spot::light: from = {0.12f, -0.22f, -0.42f}; break;
    case Spot::weapon: from = {0.12f, 0.22f, -0.42f}; break;
    case Spot::chest: from = {0.22f, -0.09f, -0.14f}; break;
    }
    return torso.shoulders + rotate(torso.facing, Vec3{from.x - kRow * static_cast<float>(row), from.y * main, from.z + height / 100} * torso.units_per_meter);
}

Vec3 Belongings::home_of(const Belonging& thing, const Now& now) { return place_of(thing.spot, *now.torso, now.main_side, now.height, thing.row); }

void Belongings::own(const std::vector<Belonging>& all) {
    std::vector<Belonging> now;
    for (const Belonging& each : all) {
        const auto known = std::ranges::find(all_, each.id, &Belonging::id);
        now.push_back(known != all_.end() ? *known : each);
        now.back().row = static_cast<int>(std::ranges::count(now, each.spot, &Belonging::spot)) - 1;
    }
    all_ = std::move(now);
}

Belonging* Belongings::in_hand(int side) {
    const auto found = std::ranges::find_if(all_, [&](const Belonging& each) { return each.at == At::hand && each.side == side; });
    return found == all_.end() ? nullptr : &*found;
}

// Lights go to the other hand and weapons to the main one, unless it is taken.
int Belongings::free_hand(const Belonging& thing, int main_side) {
    const int wanted = thing.spot == Spot::weapon ? main_side : kLeft + kRight - main_side;
    const Belonging* const there = in_hand(wanted);
    return there && there != &thing ? kLeft + kRight - wanted : wanted;
}

void Belongings::take(Belonging& thing, int side) {
    if (thing.at != At::hand) thing.agreed = false, thing.tries = 0;
    thing.at = At::hand;
    thing.side = side;
    thing.gripped = true;
}

void Belongings::let_go(Belonging& thing, const Now& now, const Pose& pose, const Cast& cast) {
    const HandNow& hand = now.hands[thing.side];
    thing.gripped = false;
    thing.agreed = false;
    thing.tries = 0;
    const float reach = kPutAway / 100 * now.torso->units_per_meter;
    if (length(hand.palm->position - home_of(thing, now)) <= reach) {
        thing.at = At::body;
        return;
    }
    thing.at = At::floor;
    thing.fall.start(pose, speeds_[thing.side], thing.solid, now.torso->shoulders, cast);
}

// What a hand would take, or where it would put away what it has.
Belonging* Belongings::reachable(int side, const Now& now, const std::vector<Seen>& seen) {
    const Vec3 palm = now.hands[side].palm->position;
    const float unit = now.torso->units_per_meter / 100;
    if (Belonging* const held = in_hand(side)) {
        const float reach = (kPutAway + (near_[side] == held->id ? kSlack : 0)) * unit;
        return held->gripped && length(palm - home_of(*held, now)) <= reach ? held : nullptr;
    }
    Belonging* best = nullptr;
    float closest = std::numeric_limits<float>::max();
    for (std::size_t i = 0; i < all_.size(); ++i) {
        Belonging& each = all_[i];
        float distance = 0, reach = 0;
        switch (each.at) {
        case At::body:
            distance = length(palm - home_of(each, now));
            reach = kDraw;
            break;
        case At::floor:
            distance = length(palm - each.fall.centre());
            reach = kPickUp;
            break;
        case At::hand: {
            distance = length(palm - (seen[i].pose.position + rotate(seen[i].pose.rotation, each.solid.centre)));
            if (const auto& other = now.hands[each.side].palm) distance = std::min(distance, length(palm - other->position));
            reach = kPass;
            break;
        }
        }
        if (each.id == near_[side] && each.at == At::body) reach += kSlack;
        if (distance <= reach * unit && distance < closest) best = &each, closest = distance;
    }
    return best;
}

std::vector<const void*> Belongings::update(const Now& now, const std::vector<Seen>& seen, const Cast& cast) {
    std::vector<const void*> ask;
    arrived_ = {};
    if (seen.size() != all_.size()) return ask;

    for (std::size_t i = 0; i < all_.size(); ++i) {
        Belonging& each = all_[i];
        if (each.told) {
            if (!seen[i].busy) each.waits += now.seconds;
            if (seen[i].shown == *each.told || each.waits >= kAnswer) each.told.reset();
            else continue;
        }
        const bool out = wanted(each, seen[i].shown);
        if (seen[i].shown == out) {
            each.agreed = true;
            each.tries = 0;
        } else if (each.agreed || each.tries == kTries) {
            // The game did it by itself: its own button, a scene, or another light
            // in the place of this one. Or it does not want to, and is the one who
            // knows.
            each.agreed = true;
            each.tries = 0;
            if (out) {
                each.at = At::body;
                each.hidden_in_grip = each.gripped;
                each.gripped = false;
            } else {
                // Back in the hand that never let go of it.
                each.gripped = each.hidden_in_grip && takes_[each.side] && now.hands[each.side].grip && !in_hand(each.side);
                if (!each.gripped) each.side = free_hand(each, now.main_side);
                each.at = At::hand;
            }
        }
    }

    const bool ready = now.playing && now.torso;
    for (const int side : {kLeft, kRight}) {
        const HandNow& hand = now.hands[side];
        const bool pressed = hand.grip && !down_[side], released = !hand.grip && down_[side];
        down_[side] = hand.grip;
        if (!ready || !hand.palm) {
            // In a menu or a scene the grip is not the one that holds it.
            if (Belonging* const held = in_hand(side)) held->gripped = false;
            near_[side] = nullptr;
            palms_[side].reset();
            speeds_[side] = {};
            if (!hand.grip) takes_[side] = false;
            continue;
        }
        const Vec3 from_body = hand.palm->position - now.torso->shoulders;
        if (palms_[side] && now.seconds > 0) {
            const Vec3 speed = (from_body - *palms_[side]) * (1 / now.seconds);
            speeds_[side] = speeds_[side] + (speed - speeds_[side]) * std::min(kSmooth * now.seconds, 1.0f);
        }
        palms_[side] = from_body;

        Belonging* const held = in_hand(side);
        if (released) {
            if (held && held->gripped) {
                let_go(*held, now, seen[held - all_.data()].pose, cast);
                near_[side] = held->id; // no second pulse where it was put away
            }
            takes_[side] = false;
        } else if (pressed) {
            if (held && !hand.at_thing) {
                held->gripped = true;
                takes_[side] = true;
            } else if (Belonging* const found = held ? nullptr : reachable(side, now, seen)) {
                take(*found, side);
                takes_[side] = true;
            }
        }
        const Belonging* const reached = reachable(side, now, seen);
        const void* const id = reached ? reached->id : nullptr;
        arrived_[side] = id && id != near_[side] && !pressed;
        near_[side] = id;
    }

    for (std::size_t i = 0; i < all_.size(); ++i) {
        Belonging& each = all_[i];
        if (each.at == At::floor) {
            each.fall.step(now.seconds, now.torso ? now.torso->units_per_meter : kDefaultUnitsPerMeter, cast);
            if (now.torso && length(each.fall.centre() - now.torso->shoulders) >= kTooFar * now.torso->units_per_meter) {
                each.at = At::body;
                each.agreed = false;
                each.tries = 0;
            }
        }
        const bool out = wanted(each, seen[i].shown);
        if (each.told || each.agreed || seen[i].busy || seen[i].shown == out) continue;
        each.told = out;
        each.waits = 0;
        ++each.tries;
        ask.push_back(each.id);
    }
    return ask;
}

} // namespace coc
