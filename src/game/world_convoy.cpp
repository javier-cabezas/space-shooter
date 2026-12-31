// Straight Through: three freighters that only go on while the ship is with them, the raiders who board them, Kane's
// toll gates with their curtains, and the damaged one that is left behind.

#include <algorithm>
#include <cmath>

#include "game/story.hpp"
#include "game/world.hpp"

namespace shooter {

namespace {

/// Where each of them flies, from the middle of them.
constexpr std::array<Vec2, Convoy::kShips> kPosts{Vec2{0.0f, -72.0f}, Vec2{-88.0f, 40.0f}, Vec2{88.0f, 40.0f}};

bool touches(const Freighter& f, Vec2 at, float radius) {
    const Vec2 near{f.pos.x, f.pos.y + std::clamp(at.y - f.pos.y, -Freighter::kHalfLength, Freighter::kHalfLength)};
    return circles_overlap(near, Freighter::kRadius, at, radius);
}

}  // namespace

Vec2 Convoy::middle() const {
    if (lame >= 0) {
        return {kFieldWidth * 0.5f + kSwayLame * std::sin(course * 0.33f), kHomeY + 45.0f * std::sin(course * 0.21f)};
    }
    return {kFieldWidth * 0.5f + kSway * std::sin(course * 0.16f), kHomeY};
}

const Convoy* World::convoy() const {
    return mission_ && mission_->convoy_plan() != nullptr ? &mission_->convoy : nullptr;
}

void World::open_convoy(MissionState& m) {
    Convoy& c = m.convoy;
    const bool lame = m.convoy_plan()->lame;
    if (m.act == m.first_act) {
        c = {};
        c.ships[0].hull = c.ships[0].whole = Freighter::kBearHull;
        for (int i = 0; i < Convoy::kShips; ++i) {
            c.ships[static_cast<std::size_t>(i)].pos = c.middle() + kPosts[static_cast<std::size_t>(i)] + Vec2{0.0f, 420.0f};
        }
    }
    c.moved = 0.0f;
    c.gates = 0;
    c.gate.reset();
    c.stall_in = Convoy::kStallEvery * 0.6f;
    c.stall = 0.0f;
    c.turned = false;
    c.lame = -1;
    for (Freighter& f : c.ships) {
        f.hull += (f.whole - f.hull) * Convoy::kMendAct;
    }
    if (lame) {
        // The worse of the two that Bear doesn't fly.
        c.lame = c.ships[1].lost || (!c.ships[2].lost && c.ships[2].hull <= c.ships[1].hull) ? 2 : 1;
        c.course = 0.0f;
        for (int i = 0; i < Convoy::kShips; ++i) {
            c.ships[static_cast<std::size_t>(i)].ahead = i != c.lame;
        }
    }
}

/// One that has gone on ahead turns round. If it is still in sight it does so from where it is.
void World::bring_back(Convoy& c, Freighter& f) {
    f.ahead = false;
    if (f.pos.y <= -70.0f) {
        f.pos = {std::clamp(c.middle().x, 60.0f, kWidth - 60.0f), -70.0f};
    }
}

void World::hurt_freighter(MissionState& m, Freighter& f, float amount) {
    if (m.outcome != MissionState::Outcome::Flying || !f.in_reach()) {
        return;
    }
    f.flash = Freighter::kFlashSeconds;
    f.hull -= amount;
    if (f.hull > 0.0f) {
        return;
    }
    f.hull = 0.0f;
    f.lost = true;
    m.bonus_missed = true;
    explode(f.pos, 150.0f, 34, Blast::Fire);
    rumble({0.8f, 0.6f, 0.5f});
    Convoy& c = m.convoy;
    if (c.ships[0].lost) {
        lose_mission(MissionState::Loss::BearDown);
    } else if (c.ships[1].lost && c.ships[2].lost) {
        lose_mission(MissionState::Loss::ConvoyLost);
    } else {
        cue(Cue::FreighterLost);
        if (c.lame >= 0) {
            // They come back for the other one.
            c.lame = 3 - c.lame;
            c.stall = 0.0f;
            bring_back(c, c.ships[static_cast<std::size_t>(c.lame)]);
        }
    }
}

int World::curtain_side(Vec2 at) const {
    const Convoy* c = convoy();
    return c == nullptr || !c->gate || !c->gate->shut() ? 0 : c->gate->inside(at) ? 1 : -1;
}

bool World::convoy_stops(Bullet& b) {
    if (convoy() == nullptr || mission_->outcome != MissionState::Outcome::Flying) {
        return false;
    }
    Convoy& c = mission_->convoy;
    if (!b.from_player()) {
        for (Freighter& f : c.ships) {
            if (f.in_reach() && touches(f, b.pos, b.radius)) {
                b.dead = true;
                effects_.hit(b);
                hurt_freighter(*mission_, f, 1.0f);
                return true;
            }
        }
        return false;
    }
    if (!c.gate || !c.gate->shut()) {
        return false;
    }
    TollGate& gate = *c.gate;
    // Neither in nor out: what is fired stays on the side that it was fired from, wherever it starts and however the gate moves.
    if (b.side == 0) {
        b.side = curtain_side(player_.position());
    }
    if (gate.inside(b.pos) != (b.side > 0)) {
        b.dead = true;
        effects_.hit(b);
        if (b.side < 0 && b.pos.y > 0.0f) {
            aside(Cue::CurtainHit);  // not over what they say about the gate
        }
        return true;
    }
    for (int i = 0; i < TollGate::kGuns; ++i) {
        if (!gate.guns[static_cast<std::size_t>(i)].gone() && circles_overlap(b.pos, b.radius, gate.gun_pos(i), TollGate::kGunRadius)) {
            b.dead = true;
            effects_.hit(b);
            hurt_toll_gun(i, b.damage * (b.kind == BulletKind::Flak ? TollGate::kFlakForce : 1.0f));
            return true;
        }
    }
    return false;
}

void World::hurt_toll_gun(int i, float damage) {
    TollGate& gate = *mission_->convoy.gate;
    TollGate::Gun& gun = gate.guns[static_cast<std::size_t>(i)];
    if (gun.gone()) {
        return;
    }
    gun.hp -= damage;
    gun.flash = TollGate::kFlashSeconds;
    if (!gun.gone()) {
        return;
    }
    explode(gate.gun_pos(i), 100.0f, 22, Blast::Fire);
    rumble({0.4f, 0.4f, 0.2f});
    score_ += 300;
    earn_xp(300 / kScorePerXp);
    if (std::ranges::all_of(gate.guns, &TollGate::Gun::gone)) {
        gate.open = 1e-4f;
        effects_.sound(Sound::Dock, kWidth * 0.5f);
        cue(Cue::GateOpen);
    }
}

std::vector<Vec2> World::toll_marks() const {
    std::vector<Vec2> marks;
    const Convoy* c = convoy();
    if (c == nullptr || mission_->outcome != MissionState::Outcome::Flying || !c->gate || !c->gate->shut() || !c->gate->inside(player_.position())) {
        return marks;
    }
    for (int i = 0; i < TollGate::kGuns; ++i) {
        if (!c->gate->guns[static_cast<std::size_t>(i)].gone() && c->gate->y > 0.0f) {
            marks.push_back(c->gate->gun_pos(i));
        }
    }
    return marks;
}

void World::strike_toll_with(const std::function<bool(Vec2, float)>& struck, float damage, Vec2 from) {
    const Convoy* c = convoy();
    if (c == nullptr || mission_->outcome != MissionState::Outcome::Flying || !c->gate || !c->gate->shut() || !c->gate->inside(from)) {
        return;
    }
    for (int i = 0; i < TollGate::kGuns; ++i) {
        if (struck(mission_->convoy.gate->gun_pos(i), TollGate::kGunRadius)) {
            hurt_toll_gun(i, damage);
        }
    }
}

std::optional<Vec2> World::freighter_target(Vec2 from) const {
    const Convoy* c = convoy();
    if (c == nullptr || mission_->outcome != MissionState::Outcome::Flying) {
        return std::nullopt;
    }
    std::optional<Vec2> best;
    float least = player_.alive() ? (player_.position() - from).length() : 1e9f;
    for (const Freighter& f : c->ships) {
        if (f.in_reach() && f.pos.y < kHeight && (f.pos - from).length() < least) {
            least = (f.pos - from).length();
            best = f.pos;
        }
    }
    return best;
}

void World::board_freighter(Enemy& e, float dt) {
    e.cutting = false;
    MissionState& m = *mission_;
    Freighter* prey = nullptr;
    if (m.outcome == MissionState::Outcome::Flying && !e.fleeing) {
        for (Freighter& f : m.convoy.ships) {
            if (f.here() && (prey == nullptr || (f.pos - e.pos).length() < (prey->pos - e.pos).length())) {
                prey = &f;
            }
        }
    }
    if (prey == nullptr) {
        e.fleeing = true;
        e.pos.y -= kRaiderSpeed * dt;
        e.facing = turn_towards(e.facing, 0.0f, 4.0f * dt);
        e.dead = e.dead || e.pos.y < -e.radius();
        return;
    }
    const Vec2 post = prey->pos + Vec2{e.phase * -44.0f, 6.0f};
    const Vec2 way = post - e.pos;
    const float step = kRaiderSpeed * dt;
    e.pos = way.length() <= step ? post : e.pos + way.normalized() * step;
    e.facing = turn_towards(e.facing, heading_of(aim_direction(e.pos, prey->pos)), 6.0f * dt);
    if (way.length() > 20.0f) {
        return;
    }
    e.cutting = true;
    e.grip = prey->pos + Vec2{e.phase * -18.0f, 6.0f};
    cue(Cue::Boarded);
    if ((e.fire_timer -= dt) <= 0.0f) {
        e.fire_timer = Convoy::kBoardSeconds;
        effects_.spark({e.grip, {rng_.range(-90.0f, 90.0f), 40.0f}, 0.0f, 0.3f});
        hurt_freighter(m, *prey, 1.0f);
    }
}

void World::update_toll(MissionState& m, float dt) {
    Convoy& c = m.convoy;
    const ConvoyPlan& plan = *m.convoy_plan();
    if (!c.gate) {
        if (c.gates < plan.gates && c.moved >= plan.first_gate + plan.gate_every * static_cast<float>(c.gates)) {
            c.gate.emplace();
            ++c.gates;
            for (std::size_t i = 0; i < c.gate->guns.size(); ++i) {
                c.gate->guns[i].hp = TollGate::kGunHp * wave_.difficulty.enemy_hp;
                c.gate->guns[i].timer = 1.4f + 0.6f * static_cast<float>(i);
            }
            effects_.sound(Sound::Alert, kWidth * 0.5f);
            cue(Cue::GateAhead);
        }
        return;
    }
    TollGate& gate = *c.gate;
    if (gate.open > 0.0f) {
        gate.open += dt;
        gate.y += Convoy::kFlow * dt;  // out of the way, or they would wait for it
        if (gate.y > kHeight + 60.0f) {
            c.gate.reset();
        }
        return;
    }
    if (gate.y < TollGate::kArriveY) {
        gate.y = std::min(gate.y + TollGate::kArrive * dt, TollGate::kArriveY);
    }
    for (int i = 0; i < TollGate::kGuns; ++i) {
        TollGate::Gun& gun = gate.guns[static_cast<std::size_t>(i)];
        gun.flash = std::max(gun.flash - dt, 0.0f);
        const Vec2 at = gate.gun_pos(i);
        if (gun.gone() || at.y < 10.0f) {
            continue;
        }
        const auto prey = enemy_target(at);
        if (!prey || (*prey - at).length() > TollGate::kReach) {
            continue;
        }
        gun.facing = turn_towards(gun.facing, heading_of(*prey - at), 2.0f * dt);
        if ((gun.timer -= dt) <= 0.0f) {
            gun.timer += TollGate::kFireSeconds * wave_.difficulty.fire_interval;
            const Vec2 way{std::sin(gun.facing), -std::cos(gun.facing)};
            fire_orb(at + way * 26.0f, way * 230.0f, false);
        }
    }
}

void World::fly_freighters(MissionState& m, float dt) {
    Convoy& c = m.convoy;
    const bool won = m.outcome == MissionState::Outcome::Won;
    for (int i = 0; i < Convoy::kShips; ++i) {
        Freighter& f = c.ships[static_cast<std::size_t>(i)];
        f.flash = std::max(f.flash - dt, 0.0f);
        f.bump = std::max(f.bump - dt, 0.0f);
        if (f.lost) {
            continue;
        }
        Vec2 post = c.middle() + kPosts[static_cast<std::size_t>(i)];
        if (won) {
            post.y = -400.0f;
        } else if (f.ahead) {
            post.y = -120.0f;
        } else if (i == c.lame) {
            post = c.middle();
        } else if (c.lame >= 0) {
            post = c.ships[static_cast<std::size_t>(c.lame)].pos + Vec2{0.0f, -104.0f};  // Bear, in front of it
        }
        const Vec2 before = f.pos;
        const Vec2 way = post - f.pos;
        const float step = (won ? 1.6f : 1.0f) * Freighter::kSpeed * dt;
        f.pos = way.length() <= step ? post : f.pos + way.normalized() * step;
        f.vel = (f.pos - before) * (1.0f / dt);
    }
}

void World::ram_freighters(MissionState& m) {
    for (Freighter& f : m.convoy.ships) {
        for (Enemy& e : enemies_) {
            if (m.outcome != MissionState::Outcome::Flying) {
                return;
            }
            if (!f.in_reach() || e.dead || e.kind == EnemyKind::Raider || !e.targetable() || !touches(f, e.pos, e.radius())) {
                continue;
            }
            if (e.kind == EnemyKind::Drone || e.kind == EnemyKind::Dart) {
                e.dead = true;  // nobody shot it, so it pays nothing
                explode(e.pos, e.radius() * 3.0f, 12);
                hurt_freighter(m, f, 2.0f);
            } else if (f.bump <= 0.0f) {
                f.bump = Freighter::kBumpSeconds;
                hurt_freighter(m, f, 2.0f);
            }
        }
    }
}

void World::update_convoy(MissionState& m, float dt) {
    Convoy& c = m.convoy;
    const ConvoyPlan& plan = *m.convoy_plan();
    ram_freighters(m);
    if (m.outcome != MissionState::Outcome::Flying) {
        return;
    }
    const bool announced = wave_.phase == WavePhase::Intro && wave_.intro == kMissionIntroSeconds;
    const bool with = player_.alive() && (player_.position() - c.middle()).length() <= c.near();
    c.held = c.gate && c.gate->shut() && c.gate->curtain() + Convoy::kGateGap > c.middle().y + kPosts[0].y;
    c.alone = with || announced ? 0.0f : c.alone + dt;
    if (c.alone > 1.5f && !c.at_gate(player_.position())) {
        aside(Cue::ConvoyWaits);
    }
    if (c.lame >= 0 && c.stall > 0.0f) {
        c.stall = std::max(c.stall - dt, 0.0f);
    }
    c.moving = with && !c.held && !announced && c.stall <= 0.0f;
    update_toll(m, dt);
    if (!c.moving) {
        return;
    }
    c.moved += dt;
    c.course += dt;
    if (c.gate && c.gate->shut()) {
        c.gate->y += TollGate::kFlow * dt;
    }
    if (c.lame >= 0) {
        if ((c.stall_in -= dt) <= 0.0f) {
            c.stall_in = Convoy::kStallEvery;
            c.stall = Convoy::kStallSeconds;
            effects_.sound(Sound::Alert, c.middle().x);
            cue(Cue::EngineOut);
        }
        if (!c.turned && c.moved >= plan.seconds * 0.5f) {
            c.turned = true;
            bring_back(c, c.ships[0]);
            cue(Cue::BearTurns);
        }
    }
    if (c.moved >= plan.seconds && !(c.gate && c.gate->shut())) {
        next_act();
    }
}

}  // namespace shooter
