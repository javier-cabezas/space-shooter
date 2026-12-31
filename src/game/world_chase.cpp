// The Ninth Seat: the ship ahead, the lamp, the machines that are asleep in the yard and the lights that watch it.

#include <algorithm>
#include <cmath>

#include "game/world.hpp"

namespace shooter {

void World::open_chase(MissionState& m) {
    Chase& c = m.chase;
    c.blackouts = 0;
    c.dark = c.blink = c.bolt = 0.0f;
    c.signal = 1.0f;
    if (c.age == 0.0f) {
        c.pos = {kWidth * 0.5f, Chase::kPlace};
    }
}

bool World::in_lamp(Vec2 at) const {
    if (!player_.alive()) {
        return false;
    }
    const Vec2 way = at - player_.position();
    const float far = way.length();
    if (far < Chase::kHalo) {
        return true;
    }
    static const float kCos = std::cos(Chase::kLampHalfDeg * kDegToRad);
    const Vec2 ahead = player_.forward();
    return far < Chase::kLampReach && (way.x * ahead.x + way.y * ahead.y) / far > kCos;
}

// ---------------------------------------------------------------- the ship ahead

void World::steer_quarry(MissionState& m, bool announced, float dt) {
    Chase& c = m.chase;
    const Lane& lane = m.lane;
    const ChasePlan& plan = *m.chase_plan();
    c.age += dt;
    c.bolt = std::max(c.bolt - dt, 0.0f);
    c.used = std::max(c.used - dt, 0.0f);
    for (Chase::Ember& e : c.trail) {
        e.age += dt;
        e.pos.y += lane.pace() * Lane::kFlow * dt;
    }
    std::erase_if(c.trail, [](const Chase::Ember& e) { return e.age > Chase::Ember::kSeconds || e.pos.y > kHeight + 20.0f; });
    if (c.gone) {
        return;
    }
    if (m.outcome != MissionState::Outcome::Flying) {
        c.blink = std::max(c.blink - dt, 0.0f);  // it says goodbye even if the crate is aboard already
    }

    float rise = 0.0f;
    float want = kWidth * 0.5f + 190.0f * std::sin(c.age * 0.55f);
    if (c.parting > 0.0f) {
        rise = c.crate && c.blink <= 0.0f ? 700.0f : std::clamp((c.pos.y - Chase::kStopY) * 2.0f, -160.0f, 160.0f);
        want = kWidth * 0.5f;
    } else if (announced) {
        rise = std::clamp((c.pos.y - Chase::kPlace) * 1.5f, -200.0f, 200.0f);
    } else {
        // Never at one speed for long, so that there is something to follow.
        float pace = plan.pace + 0.09f * std::sin(c.age * 0.43f);
        if (c.bolt > 0.0f) {
            // Away from the ship however fast that is.
            pace = std::max(pace + Chase::kBoltPace * std::min(c.bolt / 0.6f, 1.0f), lane.pace() + Chase::kBoltLead);
        }
        rise = std::min((pace - lane.pace()) * Lane::kFlow, (c.pos.y - Chase::kFarthest) * 1.5f);
    }
    want = lane.way_through(c.pos, want, Chase::kSpeed, Chase::kRoom);
    const Vec2 wish{std::clamp((want - c.pos.x) * 5.0f, -Chase::kSpeed, Chase::kSpeed), -rise};
    c.vel += (wish - c.vel) * std::min(6.0f * dt, 1.0f);
    c.pos += c.vel * dt;
    c.pos.x = std::clamp(c.pos.x, 30.0f, kWidth - 30.0f);

    if ((c.ember -= dt) <= 0.0f) {
        c.ember = Chase::Ember::kEvery;
        c.trail.push_back({c.pos + Vec2{0.0f, 24.0f}});
    }
    if (c.pos.y < -60.0f && c.crate) {
        c.gone = true;
    }
}

void World::bolt(Chase& c) {
    c.bolt = Chase::kBoltSeconds;
    effects_.sound(Sound::Dash, c.pos.x);
    cue(Cue::QuarryBolts);
}

void World::update_chase(MissionState& m, bool announced, float dt) {
    Chase& c = m.chase;
    const Lane& lane = m.lane;
    const ChasePlan& plan = *m.chase_plan();
    update_sleepers(m, dt);

    // Its lights, which it puts out where the plan says.
    if (c.blink > 0.0f) {
        c.blink -= dt;
        if (c.blink <= 0.0f) {
            c.blink = 0.0f;
            if (c.parting <= 0.0f) {
                c.dark = plan.dark;
                cue(Cue::QuarryDark);
            }
        }
    } else if (!announced && c.parting <= 0.0f && c.dark <= 0.0f && c.blackouts < plan.blackouts &&
               lane.run >= plan.first_blackout + plan.gap * static_cast<float>(c.blackouts)) {
        ++c.blackouts;
        c.blink = Chase::kBlinkSeconds;
    }
    c.dark = std::max(c.dark - dt, 0.0f);
    c.seen = c.pos.y > 0.0f && c.pos.y < kHeight && (c.dark <= 0.0f || in_lamp(c.pos));

    if (c.parting > 0.0f) {
        c.parting += c.crate || std::abs(c.pos.y - Chase::kStopY) < 40.0f ? dt : 0.0f;
        if (!c.crate && c.parting >= Chase::kDropSeconds) {
            c.crate = true;
            c.blink = Chase::kBlinkSeconds;  // goodbye
            effects_.sound(Sound::Crate, kWidth * 0.5f);
            cue(Cue::CrateLeft);
        }
        if (c.crate && player_.alive() && circles_overlap(player_.position(), player_.spec().hitbox_radius, {kWidth * 0.5f, Chase::kCrateY}, Chase::kCrateRadius)) {
            win_mission();
        }
        return;
    }
    if (announced || !player_.alive()) {
        return;  // the scope keeps what it has until there is a ship to look from
    }
    const float far = (c.pos - player_.position()).length();
    if ((far < Chase::kNear || c.pos.y > player_.position().y - Chase::kAhead) && c.bolt <= 0.0f) {
        bolt(c);
    }
    c.signal = std::clamp(c.signal + (c.seen ? dt / Chase::kFindSeconds : -dt / Chase::kKeepSeconds), 0.0f, 1.0f);
    if (c.signal < Chase::kBonus) {
        m.bonus_missed = true;
        cue(Cue::SignalLow);
    }
    if (c.signal <= 0.0f) {
        lose_mission(MissionState::Loss::QuarryLost);
        return;
    }
    if (lane.run >= lane_seconds(m.spec->lane[static_cast<std::size_t>(m.act)])) {
        if (m.last_leg()) {
            c.parting = dt;
            c.dark = c.blink = c.bolt = 0.0f;
            return;
        }
        next_act();
    }
}

// ---------------------------------------------------------------- what sleeps in the yard, and what watches it

void World::hear(Vec2 at, float reach, float stir) {
    if (!mission_ || mission_->chase_plan() == nullptr || ending()) {
        return;
    }
    for (LaneThing& t : mission_->lane.things) {
        if (t.kind == LaneThing::Kind::Sleeper && !t.gone && t.pos.y > 0.0f && t.pos.y < kHeight && (t.pos - at).length() < reach) {
            t.age += stir;
        }
    }
}

void World::wake_up(LaneThing& t) {
    t.gone = true;
    ++mission_->chase.woken;
    // Not all of a kind.
    const EnemyKind kind = mission_->chase.woken % 3 == 0 ? EnemyKind::Fighter : EnemyKind::Dart;
    spawn_enemy(kind, t.pos);
    enemies_.back().hp *= std::max(t.hp / LaneThing::kSleeperHp, 0.2f);
    effects_.sound(Sound::Alert, t.pos.x, 0.8f);
    cue(Cue::SleeperWakes);
}

void World::update_sleepers(MissionState& m, float dt) {
    Chase& c = m.chase;
    bool firing = false;
    for (const Bullet& b : bullets_) {
        if (b.from_player() && c.parting <= 0.0f && c.bolt <= 0.0f && c.used <= 0.0f && (b.pos - c.pos).length() < Chase::kShotNear) {
            bolt(c);
            c.used = Chase::kShotAgain;
        }
        firing = firing || (b.from_player() && b.wing < 0 && b.age < 0.2f);
    }
    if (firing) {
        hear(player_.position(), Chase::kShotHeard, dt / Chase::kShotSeconds + dt / Chase::kCalmSeconds);
    }
    bool alarm = false;
    for (LaneThing& t : m.lane.things) {
        if (t.gone || t.pos.y < 0.0f || t.pos.y > kHeight) {
            continue;
        }
        if (t.kind == LaneThing::Kind::Watch) {
            if (t.age < 0.0f) {
                t.age = std::min(t.age + dt, 0.0f);
                continue;
            }
            const Vec2 way = player_.position() - t.pos;
            const bool caught = player_hittable() && way.length() < Chase::kWatchReach &&
                                std::abs(wrap(heading_of(way) / kDegToRad - t.angle + 180.0f, 360.0f) - 180.0f) < Chase::kWatchHalfDeg;
            t.age = caught ? t.age + dt : std::max(t.age - 0.5f * dt, 0.0f);
            if (t.age >= Chase::kWatchSeconds) {
                t.age = -Chase::kWatchBlind;
                alarm = true;
            }
        } else if (t.kind == LaneThing::Kind::Sleeper && t.age < 1.0f) {
            t.age = in_lamp(t.pos) ? t.age + dt / Chase::kStirSeconds : std::max(t.age - dt / Chase::kCalmSeconds, 0.0f);
        }
    }
    if (alarm) {
        effects_.sound(Sound::Warning, kWidth * 0.5f);
        cue(Cue::Watched);
        spawn_formation(Formation::DartAmbush, kWidth * 0.5f);
    }
    for (std::size_t i = 0; i < m.lane.things.size(); ++i) {
        if (LaneThing& t = m.lane.things[i]; t.kind == LaneThing::Kind::Sleeper && !t.gone && t.pos.y > 0.0f && t.pos.y < kHeight && (alarm || t.age >= 1.0f)) {
            wake_up(t);
        }
    }
}

}  // namespace shooter
