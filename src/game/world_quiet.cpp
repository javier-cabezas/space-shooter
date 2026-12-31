// Hale's Hour: the search lights of the old machines, the wrecks that stop them, the ship that drifts while its engine
// is off, and Hale, who knows when to switch his off.

#include <algorithm>
#include <cmath>
#include <optional>

#include "game/story.hpp"
#include "game/world.hpp"

namespace shooter {

namespace {

constexpr float kHaleRoom = 34.0f;  // that he leaves to a wreck

/// The difference between two headings, from -180 to 180.
float between(float a, float b) { return wrap(a - b + 180.0f, 360.0f) - 180.0f; }

/// Where the ship can be: behind him.
constexpr Rect room_behind() {
    const Rect all = World::play_bounds();
    return {all.x, Quiet::kHighest, all.w, all.y + all.h - Quiet::kHighest};
}

float turned_to(float from, float to, float most) { return from + std::clamp(between(to, from), -most, most); }

}  // namespace

void Searcher::advance(float dt) {
    switch (kind) {
        case QuietThing::Kind::Post:
            phase += kPostRate * dt;
            angle = base + swing * std::sin(phase);
            pos.y += Quiet::kFlow * dt;
            gone = gone || pos.y > kFieldHeight + 60.0f;
            break;
        case QuietThing::Kind::Across:
        case QuietThing::Kind::Down: {
            const bool across = kind == QuietThing::Kind::Across;
            const float at = across ? pos.x : pos.y;
            const float forth = across ? way.x : way.y;
            if (!back && (forth > 0.0f ? at >= turn_at : at <= turn_at)) {
                back = true;
                way = way * -1.0f;
            }
            // It comes to a stop, turns, and goes.
            const float want = across ? (way.x > 0.0f ? 90.0f : 270.0f) : (way.y > 0.0f ? 180.0f : 0.0f);
            if (listens <= 0.0f) {
                angle = turned_to(angle, want, kPatrolTurn * dt);
            }
            const float off = std::abs(between(angle, want));
            pos += way * (kPatrolSpeed * (listens > 0.0f || off > 60.0f ? 0.0f : 1.0f - off / 60.0f) * dt);
            gone = gone || (back && (pos.x < -50.0f || pos.x > kFieldWidth + 50.0f || pos.y < -50.0f));
            break;
        }
        case QuietThing::Kind::Wall:
            // It goes with what is left of the step once it has waited, for a look ahead is one long step.
            pos += way * (kWallSpeed * std::max(dt - wait, 0.0f));
            wait = std::max(wait - dt, 0.0f);
            gone = gone || (way.y > 0.0f ? pos.y > kFieldHeight + 60.0f : pos.y < -60.0f);
            break;
        case QuietThing::Kind::Hulk: break;
    }
}

bool Quiet::lights(const Searcher& s, Vec2 at, float radius) const {
    if (s.gone) {
        return false;
    }
    if (s.wall()) {
        return s.wait <= 0.0f && std::abs(at.y - s.pos.y) < Searcher::kWallHalf + radius;
    }
    const Vec2 way = at - s.pos;
    const float far = way.length();
    if (far > s.reach() || std::abs(between(heading_of(way) / kDegToRad, s.angle)) * kDegToRad * far > s.half() * kDegToRad * far + radius) {
        return false;
    }
    return std::ranges::none_of(hulks, [&](const Hulk& h) {
        const Vec2 to = h.pos - s.pos;
        const float along = far > 0.0f ? (to.x * way.x + to.y * way.y) / far : 0.0f;
        return along > 0.0f && along < far && (to - way * (along / far)).length() < h.radius * 0.85f;
    });
}

bool Quiet::searched(Vec2 at, float ahead) const {
    return std::ranges::any_of(searchers, [&](Searcher s) {  // a copy
        if (ahead > 0.0f) {
            s.advance(ahead);
        }
        return lights(s, at);
    });
}

const Quiet* World::quiet() const { return mission_ && mission_->quiet_plan() != nullptr ? &mission_->quiet : nullptr; }

void World::open_quiet(MissionState& m) {
    Quiet& q = m.quiet;
    q.run = 0.0f;
    q.next = 0;
    q.seen = 0;
    q.notice = q.behind = 0.0f;
    if (m.act == m.first_act) {
        q.hale = {kWidth * 0.5f, Quiet::kHaleY};
    }
}

bool World::steer_quietly(const PlayerInput& input, float dt) {
    if (!mission_ || mission_->quiet_plan() == nullptr) {
        return false;
    }
    Quiet& q = mission_->quiet;
    if (input.move.length() > 0.15f) {
        q.heat = std::min(q.heat + dt / Quiet::kWarmSeconds, 1.0f);
        player_.update(input, dt, room_behind(), Quiet::kSpeedScale);
    } else {
        q.heat = std::max(q.heat - dt / Quiet::kCoolSeconds, 0.0f);
        const bool announced = wave_.phase == WavePhase::Intro && wave_.intro == kMissionIntroSeconds;
        player_.drift({0.0f, announced || q.stopped > 0.0f ? 0.0f : Quiet::kFall}, {Quiet::kGlide, Quiet::kFallRate}, input, dt, room_behind());
    }
    return true;
}

void World::bring_quiet_things(MissionState& m) {
    Quiet& q = m.quiet;
    const auto things = m.quiet_plan()->things;
    for (; q.next < things.size() && q.run >= things[q.next].at; ++q.next) {
        const QuietThing& t = things[q.next];
        if (t.kind == QuietThing::Kind::Hulk) {
            const float spin = rng_.range(-7.0f, 7.0f);
            const float angle = rng_.range(0.0f, 360.0f);
            q.hulks.push_back({{t.x, -t.size - 20.0f}, t.size, angle, spin});
            continue;
        }
        Searcher s;
        s.kind = t.kind;
        s.angle = s.base = t.angle;
        s.swing = t.swing;
        s.pos = {t.x, -40.0f};
        if (t.kind == QuietThing::Kind::Across) {
            const bool left = t.x < kWidth * 0.5f;
            s.pos = {left ? -40.0f : kWidth + 40.0f, t.y};
            s.way = {left ? 1.0f : -1.0f, 0.0f};
            s.angle = left ? 90.0f : 270.0f;
            s.turn_at = left ? kWidth - Searcher::kFarSide : Searcher::kFarSide;
        } else if (t.kind == QuietThing::Kind::Down) {
            s.way = {0.0f, 1.0f};
            s.angle = 180.0f;
            s.turn_at = t.y;
        } else if (t.kind == QuietThing::Kind::Wall) {
            const bool up = t.y > 0.0f;
            s.pos = {kWidth * 0.5f, up ? kHeight + 40.0f : -40.0f};
            s.way = {0.0f, up ? -1.0f : 1.0f};
            s.wait = Searcher::kWallWarn;
            effects_.sound(Sound::Alert, kWidth * 0.5f, 0.6f);
            cue(Cue::WallComes);
        }
        q.searchers.push_back(s);
    }
}

void World::steer_hale(MissionState& m, float dt) {
    Quiet& q = m.quiet;
    q.hale_age += dt;
    // He knows when they are about to look at him.
    bool soon = false;
    for (float ahead = 0.0f; ahead <= Quiet::kHaleSees && !soon; ahead += 0.2f) {
        soon = q.searched(q.hale + q.hale_vel * ahead, ahead);
    }
    if (soon) {
        if (q.hale_dark <= 0.0f && q.stopped <= 0.0f) {
            cue(Cue::HaleDark);
        }
        q.hale_dark = Quiet::kHaleWaits;
    } else {
        q.hale_dark = std::max(q.hale_dark - dt, 0.0f);
    }
    // Round what is in his way, on the side that he is on.
    std::optional<float> round;
    float closest = 260.0f;
    const auto avoid = [&](Vec2 at, float radius) {
        const float room = radius + kHaleRoom;
        const float ahead = q.hale.y - at.y;
        if (ahead < -room || ahead > closest || std::abs(q.hale.x - at.x) > room + 60.0f) {
            return;
        }
        closest = ahead;
        const bool left = at.x > kWidth - room - 30.0f || (at.x > room + 30.0f && q.hale.x < at.x);
        round = at.x + (left ? -room : room);
    };
    for (const Hulk& h : q.hulks) {
        avoid(h.pos, h.radius);
    }
    for (const Searcher& s : q.searchers) {
        if (!s.wall()) {
            avoid(s.pos, Searcher::kBody);
        }
    }
    if (m.outcome == MissionState::Outcome::Won) {
        q.hale_vel += (Vec2{0.0f, -260.0f} - q.hale_vel) * std::min(1.2f * dt, 1.0f);
        q.hale_dark = 0.0f;
    } else if (q.hale_dark > 0.0f || q.stopped > 0.0f) {
        const Vec2 want = q.stopped > 0.0f ? Vec2{kWidth * 0.5f, Quiet::kStopY} : Vec2{q.hale.x, Quiet::kHaleY + 30.0f};
        q.hale_vel += ((want - q.hale) * 0.8f - q.hale_vel * 1.4f) * dt;
        if (round && std::abs(*round - q.hale.x) > 2.0f) {
            // A breath of air to the side, which nothing sees. He has done this for years.
            q.hale_vel.x += (std::clamp((*round - q.hale.x) * 2.0f, -70.0f, 70.0f) - q.hale_vel.x) * std::min(3.0f * dt, 1.0f);
        }
    } else {
        float want = kWidth * 0.5f + 165.0f * std::sin(q.hale_age * 0.31f);
        if (round) {
            want = *round;
        }
        const Vec2 wish{std::clamp((want - q.hale.x) * 3.0f, -Quiet::kHaleSpeed, Quiet::kHaleSpeed), (Quiet::kHaleY - q.hale.y) * 0.9f};
        q.hale_vel += (wish - q.hale_vel) * std::min(4.0f * dt, 1.0f);
    }
    q.hale += q.hale_vel * dt;
}

void World::knock_on_hulks(Quiet& q) {
    if (!player_.alive()) {
        return;
    }
    const auto knock = [&](Vec2 at, float radius) {
        const float room = radius + player_.spec().hitbox_radius;
        const Vec2 off = player_.position() - at;
        if (off.length() >= room || !player_.alive()) {
            return;
        }
        const Vec2 out = off.length() > 0.0f ? off.normalized() : Vec2{0.0f, 1.0f};
        player_.bounce(at + out * room, out, room_behind());
        if (player_hittable()) {
            cue(Cue::Knocked);
            if (damage_player(1)) {
                player_destroyed();
            }
        }
    };
    for (const Hulk& h : q.hulks) {
        knock(h.pos, h.radius * 0.9f);
    }
    for (const Searcher& s : q.searchers) {
        if (!s.wall()) {
            knock(s.pos, Searcher::kBody);
        }
    }
}

void World::spotted(MissionState& m, float x) {
    Quiet& q = m.quiet;
    ++q.seen;
    q.notice = 0.0f;
    q.alarm = Quiet::kAlarmSeconds;
    m.bonus_missed = true;
    effects_.sound(Sound::Warning, x);
    rumble({0.5f, 0.3f, 0.4f});
    if (q.seen >= Quiet::kTimes) {
        lose_mission(MissionState::Loss::HaleTurnedBack);
        return;
    }
    cue(Cue::Spotted);
}

void World::update_quiet(MissionState& m, bool skip, float dt) {
    Quiet& q = m.quiet;
    const QuietPlan& plan = *m.quiet_plan();
    const bool flying = m.outcome == MissionState::Outcome::Flying && game_over_timer_ <= 0.0f;
    const bool announced = wave_.phase == WavePhase::Intro && wave_.intro == kMissionIntroSeconds;
    // Everything comes down until he stops.
    const float flow = q.stopped > 0.0f ? std::max(1.0f - q.stopped / 2.0f, 0.0f) : 1.0f;
    for (Hulk& h : q.hulks) {
        h.pos.y += Quiet::kFlow * flow * dt;
        h.angle += h.spin * dt;
    }
    std::erase_if(q.hulks, [](const Hulk& h) { return h.pos.y > kHeight + h.radius + 20.0f; });
    q.lit = false;
    std::optional<float> seen_from;  // where the light on the ship comes from
    const Vec2 ship = player_.position();
    if (!player_.alive()) {
        q.heat = 0.0f;
    }
    for (Searcher& s : q.searchers) {
        s.advance(s.kind == QuietThing::Kind::Post ? dt * flow : dt);
        s.listens = std::max(s.listens - dt, 0.0f);
        const bool there = flying && player_.alive() && q.stopped <= 0.0f;
        if (there && s.patrol() && !q.cold() && s.pos.x > 0.0f && s.pos.x < kWidth && (ship - s.pos).length() < Searcher::kHears) {
            s.listens = Searcher::kListens;
            cue(Cue::Heard);
        }
        if (there && s.listens > 0.0f && !q.cold()) {
            s.angle = turned_to(s.angle, heading_of(ship - s.pos) / kDegToRad, Searcher::kLookTurn * dt);
        }
        if (!player_.alive() || !q.lights(s, ship)) {
            continue;
        }
        q.lit = true;
        seen_from = s.pos.x;
        if (there && q.cold() && !s.passed && q.alarm <= 0.0f) {
            // It has had a good look at a wreck.
            s.passed = true;
            score_ += 150;
            cue(Cue::TakenForWreck);
        }
    }
    std::erase_if(q.searchers, [](const Searcher& s) { return s.gone; });
    steer_hale(m, dt);
    q.alarm = std::max(q.alarm - dt, 0.0f);
    if (!flying) {
        return;
    }
    knock_on_hulks(q);
    if (game_over_timer_ > 0.0f) {
        return;
    }
    if (q.stopped > 0.0f) {
        hale_calls(m, skip, dt);
        return;
    }
    if (announced) {
        return;
    }
    q.run += dt;
    bring_quiet_things(m);
    if (seen_from && !q.cold() && q.alarm <= 0.0f && player_hittable()) {
        q.notice += q.heat * dt / Quiet::kNoticeSeconds;  // less as it cools down
        if (q.notice >= 1.0f) {
            spotted(m, *seen_from);
            if (m.outcome != MissionState::Outcome::Flying) {
                return;
            }
        }
    } else {
        q.notice = std::max(q.notice - dt / Quiet::kForgetSeconds, 0.0f);
    }
    if (player_.alive()) {
        q.behind = player_.position().y > Quiet::kBehindY ? q.behind + dt : std::max(q.behind - 2.0f * dt, 0.0f);
    }
    if (q.behind > 1.0f) {
        cue(Cue::FallsBehind);
    }
    if (q.behind >= Quiet::kBehindSeconds) {
        lose_mission(MissionState::Loss::HaleLost);
        return;
    }
    if (q.run >= plan.seconds) {
        if (static_cast<std::size_t>(m.act) + 1 < m.spec->quiets.size()) {
            next_act();
            return;
        }
        q.stopped = dt;
        q.notice = q.behind = 0.0f;
        m.radio = m.radio_next = nullptr;
    }
}

void World::hale_calls(MissionState& m, bool skip, float dt) {
    Quiet& q = m.quiet;
    const auto calls = find_story(m.spec->id)->calls;
    const float due = Quiet::kStopSeconds + Quiet::kCallSeconds * static_cast<float>(q.calls);
    q.stopped += dt;
    if (skip && q.calls > 0 && m.radio_age > MissionState::kSkipAfter) {
        q.stopped = std::max(q.stopped, due);
    }
    if (q.stopped < due) {
        return;
    }
    if (q.calls >= static_cast<int>(calls.size())) {
        win_mission();
        return;
    }
    say(&calls[static_cast<std::size_t>(q.calls)]);
    m.radio_seconds = Quiet::kCallSeconds;
    if (q.calls == 3) {  // one more goes over the two of them, and sees two wrecks
        q.searchers.push_back({.kind = QuietThing::Kind::Wall, .pos = {kWidth * 0.5f, -40.0f}, .way = {0.0f, 1.0f}});
    }
    ++q.calls;
}

}  // namespace shooter
