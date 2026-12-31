// Keeping Count: Tanaka on the screen, Kane's beacons and his messengers, and who has put out how many.

#include <algorithm>
#include <cmath>

#include "game/world.hpp"

namespace shooter {

void World::open_heat(MissionState& m) {
    BeaconRace& r = m.race;
    r.own = r.hers = r.runners = 0;
    r.warning = r.help = 0.0f;
    r.helped = false;
    r.last_hull = player_.hp();
    // What the last heat has left standing goes out with it. A messenger flies on, and counts in this one.
    for (LaneThing& t : m.lane.things) {
        if (t.kind == LaneThing::Kind::Beacon && !t.gone) {
            break_lane_thing(t);
        }
    }
}

void World::settle_heat(MissionState& m) {
    BeaconRace& r = m.race;
    const auto now = static_cast<std::size_t>(m.act);
    if (now >= r.heats.size()) {
        return;
    }
    r.heats[now] = r.own > r.hers ? 1 : (r.own < r.hers ? -1 : 0);
    if (r.heats[now] != 0) {
        cue(r.heats[now] > 0 ? Cue::HeatWon : Cue::HeatLost);
    }
    const int to_come = BeaconRace::kHeats - 1 - m.act;
    m.bonus_missed = m.bonus_missed || r.won() + to_come < BeaconRace::kToWin;
}

void World::count_beacon(const LaneThing& t, bool hers) {
    if (ending()) {
        return;
    }
    BeaconRace& r = mission_->race;
    const int worth = t.kind == LaneThing::Kind::Runner ? BeaconRace::kRunnerWorth : 1;
    (hers ? r.hers : r.own) += worth;
    win_time(t.pos, (hers ? BeaconRace::kHerSeconds : BeaconRace::kOwnSeconds) * static_cast<float>(worth), hers);
    if (!hers) {
        score_ += static_cast<std::uint64_t>(150 * worth);
        rumble({0.15f, 0.3f, 0.1f});
        effects_.sound(Sound::Gate, t.pos.x);
    }
}

// ---------------------------------------------------------------- Tanaka

void World::steer_rival(MissionState& m, Wingman& w, float dt) {
    BeaconRace& r = m.race;
    Lane& lane = m.lane;
    const HeatPlan& heat = *m.heat();
    const bool flying = m.outcome == MissionState::Outcome::Flying;
    r.drag = std::max(r.drag - dt, 0.0f);
    r.help = player_.alive() ? std::max(r.help - dt, 0.0f) : 0.0f;
    // A ship in trouble comes first. She doesn't say so.
    const int hull = player_.alive() ? player_.hp() : 0;
    if (flying && !r.helped && hull < r.last_hull && hull == 1) {  // there is no helping a wreck
        r.helped = true;
        r.help = BeaconRace::kHelpSeconds;
    }
    r.last_hull = hull;
    const bool helping = r.help > 0.0f;

    // Up or down the screen by as much as she is faster or slower than the ship.
    const float push = std::clamp(static_cast<float>(r.own - r.hers) * BeaconRace::kPush, -BeaconRace::kMostPush, BeaconRace::kMostPush);
    const float crash = std::min(r.drag / Lane::kCrashSeconds, 1.0f);
    const float hold = (w.pos.y - BeaconRace::kPlace) * BeaconRace::kHold;
    const float pace = (heat.pace + push + hold) * (1.0f - (1.0f - Lane::kCrashSpeed) * crash);
    float front = BeaconRace::kFront;
    if (m.last_leg()) {
        front = std::max(front, lane.mast_y(m.spec->lane.back()) + BeaconRace::kMastRoom);
    }
    float rise = (pace - lane.pace()) * Lane::kFlow;
    if (w.pos.y > BeaconRace::kBack) {
        rise = std::max(rise, 160.0f);  // on her way in
    } else if (helping) {
        rise = std::clamp((w.pos.y - player_.position().y) * 2.0f, -180.0f, 180.0f);
    }
    rise = std::max(rise, (w.pos.y - BeaconRace::kBack) * 2.5f);  // she eases off as she gets that far down, too
    rise = std::min(rise, (w.pos.y - front) * 2.5f);  // she eases off as she gets there

    // Across to what she is after, by a way that is clear.
    float want = w.pos.x;
    const LaneThing* prey = nullptr;
    float best = 0.0f;
    for (const LaneThing& t : lane.things) {
        if (!t.counts() || t.gone || t.pos.y < 0.0f || t.pos.y > w.pos.y - 60.0f) {
            continue;
        }
        const bool taken = player_.alive() && std::abs(t.pos.x - player_.position().x) < 45.0f;
        const float cost = std::abs(t.pos.x - w.pos.x) + 0.25f * (w.pos.y - t.pos.y) + (taken ? 60.0f : 0.0f) + (t.open() ? 0.0f : 120.0f);
        if (prey == nullptr || cost < best) {
            prey = &t;
            best = cost;
        }
    }
    if (prey != nullptr) {
        want = prey->pos.x;
    }
    if (helping) {
        want = player_.position().x + (w.pos.x < player_.position().x ? -Wingman::kApart : Wingman::kApart);
    }
    want = lane.way_through(w.pos, want, BeaconRace::kSpeed, BeaconRace::kHitbox + 12.0f);
    if (player_.alive() && std::abs(player_.position().y - w.pos.y) < Wingman::kApart && std::abs(player_.position().x - want) < Wingman::kApart) {
        // The ship is there already, so she has to go round it.
        const float at = player_.position().x;
        const bool room = at > 30.0f + Wingman::kApart && at < kWidth - 30.0f - Wingman::kApart;
        want = at + Wingman::kApart * (room ? (w.pos.x < at ? -1.0f : 1.0f) : (at < kWidth * 0.5f ? 1.0f : -1.0f));
    }
    want = std::clamp(want, 30.0f, kWidth - 30.0f);
    const Vec2 wish{std::clamp((want - w.pos.x) * 6.0f, -BeaconRace::kSpeed, BeaconRace::kSpeed), -rise};
    w.vel += (wish - w.vel) * std::min(8.0f * dt, 1.0f);
    w.pos += w.vel * dt;
    w.pos = {std::clamp(w.pos.x, 26.0f, kWidth - 26.0f), std::max(w.pos.y, BeaconRace::kFront - 20.0f)};

    if (LaneThing* t = flying ? lane.crash(w.pos, BeaconRace::kHitbox) : nullptr) {
        r.drag = std::max(r.drag, t->hp > 0.0f ? 0.5f : Lane::kCrashSeconds);
        w.flash = Wingman::kFlashSeconds;
        break_lane_thing(*t);  // a beacon that she runs into counts for nobody, as it does for you
    }
}

void World::rival_fires(MissionState& m, Wingman& w, float dt) {
    w.cooldown = std::max(w.cooldown - dt, 0.0f);
    if (w.cooldown > 0.0f || w.pos.y > kHeight) {
        return;
    }
    constexpr float kShotSpeed = 760.0f;
    const float reach = std::cos(BeaconRace::kReachDeg * kDegToRad);
    const Lane& lane = m.lane;
    // The lane stops at its end, so nothing in it gets further than that.
    const float left = std::max(lane_seconds(m.spec->lane[static_cast<std::size_t>(m.act)]) - lane.run, 0.0f) * Lane::kFlow;
    const LaneThing* prey = nullptr;
    Vec2 aim;
    if (m.race.help <= 0.0f) {
        for (const LaneThing& t : lane.things) {
            const bool cloth = t.kind == LaneThing::Kind::Poster && std::abs(t.pos.x - w.pos.x) < LaneThing::kCell * 0.5f + BeaconRace::kHitbox;
            if (t.gone || !(cloth || (t.counts() && t.open())) || t.pos.y < 0.0f || t.pos.y > w.pos.y - 30.0f) {
                continue;
            }
            const float far = (t.pos - w.pos).length();
            const float drift = t.kind == LaneThing::Kind::Runner ? 0.0f : std::min(lane.pace() * Lane::kFlow * far / kShotSpeed, left);
            const Vec2 way = aim_direction(w.pos, t.pos + Vec2{0.0f, drift});
            if (-way.y < reach || (prey != nullptr && far >= (prey->pos - w.pos).length())) {
                continue;
            }
            prey = &t;
            aim = way;
        }
    }
    if (prey == nullptr) {
        wingman_fires(w, 0.0f);  // at whoever is after you
        return;
    }
    const float ahead = static_cast<float>(m.race.hers - m.race.own) * BeaconRace::kKeen;
    w.cooldown = BeaconRace::kCooldown * (1.0f + std::clamp(ahead, -BeaconRace::kMostKeen, BeaconRace::kMostKeen));
    squad_shot(w, aim, kShotSpeed, BeaconRace::kDamage);
}

float World::in_wake(const MissionState& m) const {
    const Wingman* tanaka = m.heat() != nullptr && player_.alive() ? m.wingman(Wing::Tanaka) : nullptr;
    if (tanaka == nullptr) {
        return 0.0f;
    }
    const Vec2 behind = player_.position() - tanaka->pos;
    return std::abs(behind.x) < BeaconRace::kWakeHalf && behind.y > BeaconRace::kWakeNear && behind.y < BeaconRace::kWakeFar ? 1.0f : 0.0f;
}

// ---------------------------------------------------------------- the beacons and the messengers

void World::fly_runner(MissionState& m, LaneThing& t, float dt) {
    Lane& lane = m.lane;
    t.age += dt;
    t.swing += 0.8f * dt;
    const float to = lane.way_through(t.pos, kWidth * 0.5f + 210.0f * std::sin(t.swing), BeaconRace::kRunnerSpeed, t.radius);
    const float across = std::clamp((to - t.pos.x) * 5.0f, -BeaconRace::kRunnerSpeed, BeaconRace::kRunnerSpeed);
    t.pos.x = std::clamp(t.pos.x + across * dt, 30.0f, kWidth - 30.0f);
    t.angle = across / BeaconRace::kRunnerSpeed * 26.0f;  // it turns into it
    if (!t.passed) {
        t.pos.y -= BeaconRace::kRunnerSpeed * dt;  // still overtaking
        t.passed = t.pos.y <= BeaconRace::kRunnerLow;
        t.age = 0.0f;
        return;
    }
    const float pace = BeaconRace::kRunnerPace + BeaconRace::kRunnerHurry * t.age;
    t.pos.y = std::min(t.pos.y + (lane.pace() - pace) * Lane::kFlow * dt, BeaconRace::kRunnerLow);
    if (t.pos.y >= -30.0f) {
        return;
    }
    t.gone = true;
    if (!ending()) {
        ++m.race.escaped;
        win_time({t.pos.x, 90.0f}, -BeaconRace::kEscapeSeconds);
        cue(Cue::RunnerAway);
    }
}

void World::update_race(MissionState& m, bool announced, float dt) {
    BeaconRace& r = m.race;
    Lane& lane = m.lane;
    const HeatPlan& heat = *m.heat();
    if (r.warning > 0.0f) {
        r.warning -= dt;
        if (r.warning <= 0.0f) {
            r.warning = 0.0f;
            LaneThing t;
            t.kind = LaneThing::Kind::Runner;
            t.pos = {r.runner_x, kHeight + 40.0f};
            t.anchor_x = t.pos.x;
            t.radius = LaneThing::kRunnerRadius;
            t.hp = LaneThing::kRunnerHp;
            t.swing = r.runner_x < kWidth * 0.5f ? 3.6f : 0.5f;  // on along its own side first
            lane.things.push_back(t);
            cue(Cue::RunnerHere);
        }
    } else if (!announced && r.runners < heat.runners && lane.run >= heat.first_runner + heat.gap * static_cast<float>(r.runners)) {
        ++r.runners;
        r.warning = BeaconRace::kRunnerWarn;
        // Not out of the ship's back.
        const float at = player_.position().x;
        r.runner_x = at < kWidth * 0.5f ? rng_.range(at + 110.0f, kWidth - 50.0f) : rng_.range(50.0f, at - 110.0f);
        effects_.sound(Sound::Alert, r.runner_x, 0.8f);
    }
    for (LaneThing& t : lane.things) {
        if (t.kind == LaneThing::Kind::Beacon && !t.missed && t.pos.y > kHeight + 20.0f) {
            t.missed = true;
            ++r.lit;
            win_time({t.pos.x, kHeight - 70.0f}, -BeaconRace::kLitSeconds);
            cue(Cue::LeftLit);
        }
    }
    if (m.last_leg() && lane.mast_y(m.spec->lane.back()) > -300.0f) {
        cue(Cue::MastInSight);
    }
}

bool World::mast_dark(const MissionState& m) {
    return std::ranges::none_of(m.lane.things, [](const LaneThing& t) { return t.kind == LaneThing::Kind::Lamp && !t.gone; });
}

}  // namespace shooter
