// The lane of a Race mission: what the ship and its shots do to it, the clock and the doors at the end.

#include <algorithm>
#include <cmath>

#include "game/world.hpp"

namespace shooter {

void World::win_time(Vec2 at, float seconds, bool hers) {
    Lane& lane = mission_->lane;
    if (mission_->chase_plan() != nullptr) {
        return;  // there is no clock
    }
    mission_->clock = std::clamp(mission_->clock + seconds, 0.0f, Lane::kMostClock);
    lane.notes.push_back({.pos = at, .seconds = static_cast<int>(seconds), .hers = hers});
}

void World::break_lane_thing(LaneThing& t) {
    t.gone = true;
    const float size = t.round() ? t.radius * 3.2f : 80.0f;
    explode(t.pos, size, t.kind == LaneThing::Kind::Poster ? 10 : 14, Blast::Fire);
    hear(t.pos, Chase::kBlastHeard, 1.0f);
}

void World::damage_lane_thing(LaneThing& t, float damage, bool hers) {
    if (t.gone || t.hp <= 0.0f || !t.open()) {
        return;
    }
    t.flash = LaneThing::kFlashSeconds;
    t.hp -= damage / wave_.difficulty.enemy_hp;
    if (t.kind == LaneThing::Kind::Sleeper) {
        t.age = 1.0f;  // whatever is left of it is awake
    }
    if (t.hp <= 0.0f) {
        break_lane_thing(t);
        if (t.counts()) {
            count_beacon(t, hers);
        } else if (!ending() && !hers) {
            score_ += 50;
        }
    }
}

bool World::lane_stops(Bullet& b) {
    if (!mission_ || mission_->spec->kind != MissionKind::Race || b.pos.y < 0.0f) {
        return false;
    }
    if (mission_->doors()) {
        const float door = mission_->lane.door_y(mission_->spec->lane.back());
        if (std::abs(b.pos.y - door) < Lane::kDoorHalf &&
            std::abs(b.pos.x - kWidth * 0.5f) > mission_->lane.door_gap(mission_->clock) * 0.5f) {
            b.dead = true;
            effects_.hit(b);
            return true;
        }
    }
    LaneThing* t = mission_->lane.hit(b.pos, b.radius);
    if (t == nullptr) {
        return false;
    }
    b.dead = true;  // either side's: a wall is cover as well
    effects_.hit(b);
    if (b.from_player()) {
        if (t->hp > 0.0f && t->open()) {
            damage_lane_thing(*t, b.damage, b.wing >= 0);
        } else {
            effects_.spark({b.pos, {rng_.range(-70.0f, 70.0f), 110.0f}, 0.0f, 0.2f});  // it glances off
        }
    }
    return true;
}

void World::update_lane(MissionState& m, float dt) {
    Lane& lane = m.lane;
    const LanePlan plan = m.spec->lane[static_cast<std::size_t>(m.act)];
    // Nothing counts while an act is announced: neither the clock nor how far it is, though a messenger that is on its way can still get there.
    const bool announced = wave_.phase == WavePhase::Intro && wave_.intro == kMissionIntroSeconds;
    const bool flying = m.outcome == MissionState::Outcome::Flying;
    const Vec2 before = player_.position();
    // Once it is won the doors still come down to where they stop, clear of the ship, before they shut.
    const float time = lane.time;
    lane.wake += std::clamp(in_wake(m) - lane.wake, -dt / BeaconRace::kWakeSeconds, dt / BeaconRace::kWakeSeconds);
    lane.advance(plan, player_.alive() ? before.y : Lane::kSlowY, announced || m.outcome == MissionState::Outcome::Lost, dt);
    if (!flying) {
        lane.time = time;
    }
    background_.set_rush(lane.pace());
    for (LaneThing& t : lane.things) {
        if (t.kind == LaneThing::Kind::Runner) {
            fly_runner(m, t, dt);  // whatever has become of the race
        }
    }
    if (m.chase_plan() != nullptr) {
        steer_quarry(m, announced, dt);
    }
    if (!flying) {
        return;
    }
    // Without a ship, a gate is only lost once it is past where the next one comes in.
    const float line = player_.alive() ? before.y : player_start().y;
    for (LaneThing& t : lane.things) {
        if (t.kind != LaneThing::Kind::Gate || t.passed || t.missed || t.pos.y < line) {
            continue;
        }
        if (player_.alive() && std::abs(before.x - t.pos.x) < LaneThing::kGateHalf - 4.0f) {
            t.passed = true;
            ++lane.gates;
            win_time(t.pos, Lane::kGateSeconds);
            rumble({0.1f, 0.3f, 0.08f});
            effects_.sound(Sound::Gate, t.pos.x);
        } else {
            t.missed = true;
            ++lane.gates_missed;
        }
    }
    if (player_.alive()) {
        while (LaneThing* t = lane.crash(player_.position(), player_.spec().hitbox_radius)) {
            // Whatever it is gives way, but it costs the ship time as well.
            break_lane_thing(*t);
            lane.drag = std::max(lane.drag, Lane::kCrashSeconds * (hull_ == Hull::Aegis ? 0.6f : 1.0f));  // the heavy one ploughs on
            rumble({0.6f, 0.5f, 0.2f});
            if (player_hittable() && damage_player(1)) {
                player_destroyed();
                break;
            }
        }
    }
    if (m.outcome != MissionState::Outcome::Flying) {
        return;  // that was the last ship: the act it was about to finish doesn't count
    }
    if (m.chase_plan() != nullptr) {
        update_chase(m, announced, dt);
        return;  // there is no clock
    }
    if (m.heat() != nullptr) {
        update_race(m, announced, dt);
    } else if (m.lane.time > m.spec->par) {
        m.bonus_missed = true;
    }
    if (announced) {
        return;
    }
    if (m.doors() && lane.door_y(plan) > 0.0f) {
        lane.seen += dt;
    }
    // Checked before it counts down: getting there on the final tick still wins.
    if (m.doors()) {
        if (update_doors(m)) {
            win_mission();
            return;
        }
    } else if (lane.run >= lane_seconds(plan) && (!m.last_leg() || mast_dark(m))) {
        if (m.heat() != nullptr) {
            settle_heat(m);
        }
        next_act();  // or it is won
        return;
    }
    if (m.clock > 0.0f) {
        lane.stuck = 0.0f;  // an elite shot down at the doors frees them again
        m.clock = std::max(m.clock - dt, 0.0f);
        return;
    }
    // Out of time. In sight of the doors that is not quite the end: they stick.
    const bool in_sight = m.doors() && lane.door_y(plan) > 0.0f;
    if (in_sight) {
        lane.stuck += dt;
    }
    if (!in_sight || lane.stuck >= Lane::kStickSeconds) {
        lose_mission(m.heat() != nullptr ? MissionState::Loss::AlarmRaised : MissionState::Loss::OutOfTime);
    }
}

bool World::update_doors(MissionState& m) {
    const Lane& lane = m.lane;
    const float door = lane.door_y(m.spec->lane[static_cast<std::size_t>(m.act)]);
    if (door < -Lane::kDoorHalf || !player_.alive()) {
        return false;
    }
    const Vec2 at = player_.position();
    const float r = player_.spec().hitbox_radius;
    if (at.y > door + Lane::kDoorHalf + r) {
        return false;
    }
    const float room = lane.door_gap(m.clock) * 0.5f - r;
    const float off = at.x - kWidth * 0.5f;
    if (std::abs(off) <= room) {
        return at.y < door;  // through
    }
    // Held up by the doors, or squeezed by them once it is between the two.
    const bool between = at.y < door + Lane::kDoorHalf && room > 0.0f && std::abs(off) < room + 14.0f;
    player_.teleport(between ? Vec2{kWidth * 0.5f + std::copysign(room, off), at.y} : Vec2{at.x, door + Lane::kDoorHalf + r + 0.5f},
                     play_bounds());
    return between && at.y < door;  // it got through all the same
}

}  // namespace shooter
