// Bring It Back: Bear on the end of a line, what he swings into, the raiders who cut it, and Kane's mines.

#include <algorithm>
#include <cmath>
#include <numbers>

#include "game/story.hpp"
#include "game/world.hpp"

namespace shooter {

// ---------------------------------------------------------------- the act

void World::open_tow(MissionState& m) {
    const TowPlan& plan = *m.tow_plan();
    Tow& t = m.tow;
    if (m.act == m.first_act) {
        t = {};
        t.end = player_.position();
        if (m.act == 0) {
            t.pos = {kWidth * 0.5f, 540.0f};  // where he broke down, below where the act is announced
            t.heading = 2.4f;
        } else {
            t.pos = t.end + Vec2{0.0f, -Tow::kLine * 0.9f};
            t.heading = std::numbers::pi_v<float>;
            t.hooked = true;
        }
    }
    t.hits = Tow::kHits;  // he has had a moment with a hammer
    t.hauled = 0.0f;
    t.rock_timer = kMissionIntroSeconds + 2.0f;
    t.mine_timer = kMissionIntroSeconds + plan.first_mines;
}

const Tow* World::towed() const {
    return mission_ && mission_->outcome == MissionState::Outcome::Flying && mission_->tow_plan() != nullptr ? &mission_->tow : nullptr;
}

// ---------------------------------------------------------------- Bear

void World::hurt_towed(MissionState& m, float amount, Vec2 at) {
    Tow& t = m.tow;
    if (m.outcome != MissionState::Outcome::Flying) {
        return;
    }
    t.calm = 0.0f;
    if (!t.shield_down) {
        t.shield -= amount;
        t.shield_flash = Tow::kFlashSeconds;
        effects_.sound(Sound::Shield, t.pos.x, 0.5f);
        effects_.spark({at, (at - t.pos) * 2.0f, 0.0f, 0.25f});
        if (t.shield <= 0.0f) {
            t.shield = 0.0f;
            t.shield_down = true;
            explode(t.pos, Tow::kShield * 2.6f, 14, Blast::Shield);
            rumble({0.4f, 0.3f, 0.2f});
            cue(Cue::TowShieldDown);
        }
        return;
    }
    t.hits = std::max(t.hits - static_cast<int>(std::ceil(amount)), 0);
    t.flash = Tow::kFlashSeconds;
    effects_.sound(Sound::Station, t.pos.x);
    if (t.hits <= 0) {
        for (const Vec2 off : {Vec2{-16.0f, 4.0f}, Vec2{14.0f, -8.0f}, Vec2{0.0f, 10.0f}}) {
            explode(t.pos + off, 90.0f, 14);
        }
        rumble({1.0f, 0.8f, 0.6f});
        lose_mission(MissionState::Loss::BearDown);
    }
}

bool World::tow_stops(Bullet& b) {
    if (towed() == nullptr) {
        return false;
    }
    MissionState& m = *mission_;
    if (b.from_player()) {
        for (TowHazard& h : m.tow.hazards) {
            if (h.gone || h.pos.y < 0.0f || !circles_overlap(b.pos, b.radius, h.pos, h.radius)) {
                continue;
            }
            b.dead = true;
            effects_.hit(b);
            if (h.mine) {
                // Kane has put plates on them.
                h.flash = TowHazard::kFlashSeconds;
                effects_.spark({b.pos, {(b.pos.x - h.pos.x) * 6.0f, 120.0f}, 0.0f, 0.25f});
                if (b.wing < 0) {
                    aside(Cue::MinesPlated);
                }
            } else {
                hurt_rock(h, b.damage);
            }
            return true;
        }
        return false;
    }
    if (!circles_overlap(b.pos, b.radius, m.tow.pos, m.tow.radius())) {
        return false;
    }
    b.dead = true;
    effects_.hit(b);
    hurt_towed(m, 1.0f, b.pos);
    return true;
}

void World::swing_towed(MissionState& m, float dt) {
    Tow& t = m.tow;
    const bool won = m.outcome == MissionState::Outcome::Won;
    if (t.hooked && !player_.alive()) {
        t.let_go();
    }
    if (t.hooked) {
        const Vec2 tied = player_.position();
        const Vec2 pace = (tied - t.end) * (1.0f / dt);
        t.end = tied;
        t.vel = t.vel * (1.0f - Tow::kDrag * dt);
        t.pos += t.vel * dt;
        const Vec2 out = t.pos - tied;
        const float far = out.length();
        t.taut = far > Tow::kLine;
        if (t.taut) {
            // The line doesn't stretch: whatever would have done so goes round instead.
            const Vec2 along = out * (1.0f / far);
            t.pos = tied + along * Tow::kLine;
            const Vec2 past = t.vel - pace;
            const float pull = past.x * along.x + past.y * along.y;
            if (pull > 0.0f) {
                t.vel = t.vel - along * pull;
            }
        }
        t.vel = t.vel.clamped(Tow::kFastest);
        t.heading = turn_towards(t.heading, heading_of(tied - t.pos), (t.taut ? 7.0f : 2.0f) * dt);
    } else {
        t.taut = false;
        const Vec2 drift = t.adrift ? Vec2{t.pos.x < kWidth * 0.5f ? -Tow::kDrift : Tow::kDrift, Tow::kDrift * 0.7f} : Vec2{};
        t.vel += (drift - t.vel) * std::min(1.4f * dt, 1.0f);
        t.pos += t.vel * dt;
        t.heading += (t.adrift ? 0.9f : 0.12f) * dt;
    }
    if (won) {
        t.cut = 0.0f;
        return;  // off the top, behind the ship
    }
    const auto bump = [](float& at, float& speed, float low, float high) {
        if (at < low || at > high) {
            at = std::clamp(at, low, high);
            speed = (at == low ? 1.0f : -1.0f) * std::abs(speed) * Tow::kBounce;
        }
    };
    bump(t.pos.x, t.vel.x, Tow::kMargin, kWidth - Tow::kMargin);
    bump(t.pos.y, t.vel.y, Tow::kMargin, kHeight - Tow::kMargin);
}

void World::hook_towed(MissionState& m) {
    Tow& t = m.tow;
    t.hooked = true;
    t.end = player_.position();
    effects_.sound(Sound::Dock, t.pos.x);
    rumble({0.3f, 0.4f, 0.15f});
    cue(t.adrift ? Cue::HookedAgain : Cue::Hooked);
    t.adrift = false;
}

void World::snap_line(MissionState& m) {
    Tow& t = m.tow;
    t.hooked = t.taut = false;
    t.adrift = true;
    t.away = t.cut = 0.0f;
    t.loose = Tow::kLoose;
    ++t.cuts;
    effects_.sound(Sound::Alert, t.pos.x);
    rumble({0.5f, 0.3f, 0.2f});
    const Vec2 at = t.middle();
    for (int i = 0; i < 9; ++i) {
        effects_.spark({at, {rng_.range(-150.0f, 150.0f), rng_.range(-150.0f, 150.0f)}, 0.0f, 0.4f});
    }
    m.bonus_missed = true;
    cue(Cue::LineCut);
}

void World::saw_line(Enemy& e, float dt) {
    // One to each side of the middle of the line, wherever that goes.
    e.cutting = false;
    MissionState& m = *mission_;
    Tow& t = m.tow;
    if (m.outcome != MissionState::Outcome::Flying || t.adrift || e.fleeing) {
        e.fleeing = true;  // it has done what it came for
        e.pos.y -= kRaiderSpeed * dt;
        e.facing = turn_towards(e.facing, 0.0f, 4.0f * dt);
        e.dead = e.dead || e.pos.y < -e.radius();
        return;
    }
    const Vec2 line = t.pos - t.end;
    const Vec2 aside = line.length() > 1.0f ? Vec2{-line.y, line.x}.normalized() : Vec2{1.0f, 0.0f};
    const Vec2 post = t.middle() + aside * (e.phase * 27.0f);
    const Vec2 way = post - e.pos;
    const float step = kCutterSpeed * dt;
    e.pos = way.length() <= step ? post : e.pos + way.normalized() * step;
    e.facing = turn_towards(e.facing, heading_of(aim_direction(e.pos, t.middle())), 6.0f * dt);
    if (!t.hooked || way.length() > 22.0f) {
        return;
    }
    e.cutting = true;
    e.grip = t.middle();
    ++t.cutters;
    if ((e.fire_timer -= dt) <= 0.0f) {
        e.fire_timer = 0.15f;
        effects_.spark({e.grip, {rng_.range(-90.0f, 90.0f), rng_.range(-90.0f, 90.0f)}, 0.0f, 0.3f});
    }
}

// ---------------------------------------------------------------- rocks and mines

void World::hurt_rock(TowHazard& h, float damage) {
    h.hp -= damage / wave_.difficulty.enemy_hp;
    h.flash = TowHazard::kFlashSeconds;
    if (h.hp <= 0.0f && !h.gone) {
        h.gone = true;
        explode(h.pos, h.radius * 3.0f, 12, Blast::Rock);
        score_ += 60;
    }
}

void World::set_off_mine(MissionState& m, TowHazard& h, int links) {
    if (h.gone) {
        return;
    }
    h.gone = true;
    explode(h.pos, TowHazard::kMineBlast * 1.7f, 14, Blast::Fire);
    rumble({0.4f, 0.3f, 0.12f});
    for (Enemy& e : enemies_) {
        if (!e.dead && e.targetable() && circles_overlap(h.pos, TowHazard::kMineBlast, e.pos, e.radius())) {
            damage_enemy(e, TowHazard::kMineDamage * wave_.difficulty.enemy_hp);
        }
    }
    if (links > 0) {
        for (TowHazard& o : m.tow.hazards) {
            if (o.mine && !o.gone && o.row == h.row && o.fuse <= 0.0f && std::abs(o.pos.x - h.pos.x) < TowHazard::kMineApart * 1.3f) {
                o.fuse = TowHazard::kChainSeconds;
                o.links = links - 1;
            }
        }
    }
}

void World::throw_hazards(MissionState& m, float dt) {
    const TowPlan& plan = *m.tow_plan();
    Tow& t = m.tow;
    if (plan.rocks > 0.0f && (t.rock_timer -= dt) <= 0.0f) {
        t.rock_timer += plan.rocks;
        TowHazard h;
        h.radius = rng_.range(20.0f, 36.0f);
        h.hp = h.radius * TowHazard::kRockHp;
        h.pos = {rng_.range(40.0f, kWidth - 40.0f), -h.radius};
        h.vel = {rng_.range(-34.0f, 34.0f), rng_.range(88.0f, 128.0f)};
        h.turn = rng_.range(0.0f, 360.0f);
        h.spin = rng_.range(-60.0f, 60.0f);
        t.hazards.push_back(h);
    }
    if (plan.mines > 0.0f && (t.mine_timer -= dt) <= 0.0f && t.hauled < plan.seconds - 6.0f) {
        t.mine_timer += plan.mines;
        ++t.rows;
        for (int i = 0; i < 10; ++i) {
            TowHazard h;
            h.mine = true;
            h.row = t.rows;
            h.pos = {30.0f + TowHazard::kMineApart * static_cast<float>(i), -20.0f - (i % 2 == 0 ? 0.0f : 12.0f)};
            h.vel = {0.0f, TowHazard::kMineFall};
            h.turn = rng_.range(0.0f, 360.0f);
            h.spin = rng_.range(-16.0f, 16.0f);
            t.hazards.push_back(h);
        }
        cue(Cue::MinesAhead);
    }
}

void World::drift_hazards(MissionState& m, float dt) {
    std::vector<TowHazard>& all = m.tow.hazards;
    for (TowHazard& h : all) {
        h.pos += h.vel * dt;
        h.turn = wrap(h.turn + h.spin * dt, 360.0f);
        h.flash = std::max(h.flash - dt, 0.0f);
        if (h.fuse > 0.0f && !h.gone && (h.fuse -= dt) <= 0.0f) {
            set_off_mine(m, h, h.links);
        }
    }
    std::erase_if(all, [](const TowHazard& h) {
        return h.gone || h.pos.y > kHeight + h.radius || h.pos.x < -h.radius || h.pos.x > kWidth + h.radius;
    });
}

void World::strike_hazards(const std::function<bool(Vec2, float)>& struck, float damage) {
    if (towed() == nullptr) {
        return;
    }
    for (TowHazard& h : mission_->tow.hazards) {
        if (h.gone || h.pos.y <= 0.0f || !struck(h.pos, h.radius)) {
            continue;
        }
        if (h.mine) {
            set_off_mine(*mission_, h, 0);
        } else {
            hurt_rock(h, damage);
        }
    }
}

// ---------------------------------------------------------------- every tick

void World::ram_with_towed(MissionState& m, float dt) {
    Tow& t = m.tow;
    t.bump = std::max(t.bump - dt, 0.0f);
    for (Enemy& e : enemies_) {
        if (e.dead || !e.targetable() || !circles_overlap(e.pos, e.radius(), t.pos, t.radius())) {
            continue;
        }
        const bool light = e.minion || e.kind == EnemyKind::Drone || e.kind == EnemyKind::Dart || e.kind == EnemyKind::Raider;
        if (t.swinging()) {
            if ((!light || e.elite) && t.bump > 0.0f) {
                continue;
            }
            t.shield_flash = Tow::kFlashSeconds;
            effects_.sound(Sound::Shield, t.pos.x);
            rumble({0.3f, 0.3f, 0.1f});
            const float damage = Tow::kSwingDamage * t.vel.length() / 300.0f * wave_.difficulty.enemy_hp;
            damage_enemy(e, light && !e.elite ? std::max(damage, e.hp) : damage);
            if (!light || e.elite) {
                t.bump = Tow::kBumpSeconds;
                // He bounces off.
                const Vec2 off = aim_direction(e.pos, t.pos);
                const float into = t.vel.x * off.x + t.vel.y * off.y;
                if (into < 0.0f) {
                    t.vel = t.vel - off * (1.6f * into);
                }
            }
            aside(Cue::TowSwings);
        } else if (t.bump <= 0.0f) {
            t.bump = Tow::kBumpSeconds;
            hurt_towed(m, 1.0f, e.pos);
            damage_enemy(e, 5.0f * wave_.difficulty.enemy_hp);
        }
    }
    for (TowHazard& h : t.hazards) {
        if (m.outcome != MissionState::Outcome::Flying) {
            return;
        }
        // A mine whose fuse burns goes by itself, and costs him nothing.
        if (h.gone || h.fuse > 0.0f || !circles_overlap(h.pos, h.mine ? TowHazard::kTowedReach : h.radius, t.pos, t.radius())) {
            continue;
        }
        const bool free = t.swinging();
        if (h.mine) {
            // He pays for a row once, however fast he sweeps along it.
            if (h.row > t.paid) {
                t.paid = h.row;
                hurt_towed(m, t.shield_down ? 3.0f : 2.0f, h.pos);
                set_off_mine(m, h, TowHazard::kChain);
            } else {
                set_off_mine(m, h, 0);
            }
            cue(Cue::MinesOpened);
            continue;
        }
        h.gone = true;
        explode(h.pos, h.radius * 3.0f, 12, Blast::Rock);
        if (!free) {
            hurt_towed(m, 2.0f, h.pos);
        }
        if (m.outcome == MissionState::Outcome::Flying) {
            score_ += 60;
        }
    }
}

void World::drift_tow(MissionState& m, float dt) {
    Tow& t = m.tow;
    t.flash = std::max(t.flash - dt, 0.0f);
    t.shield_flash = std::max(t.shield_flash - dt, 0.0f);
    swing_towed(m, dt);
    drift_hazards(m, dt);
}

void World::update_tow(MissionState& m, float dt) {
    const TowPlan& plan = *m.tow_plan();
    Tow& t = m.tow;
    t.calm += dt;
    if (t.calm >= Tow::kCalm) {
        t.shield = std::min(t.shield + Tow::kRecharge * dt, Tow::kCharge);
        if (t.shield_down && t.shield >= Tow::kCharge * Tow::kBack) {
            t.shield_down = false;
            t.shield_flash = 0.3f;
        }
    }
    ram_with_towed(m, dt);
    if (m.outcome != MissionState::Outcome::Flying) {
        return;
    }
    if (player_hittable()) {
        const float ship = player_.spec().hitbox_radius;
        for (TowHazard& h : t.hazards) {
            if (h.gone || !circles_overlap(h.pos, h.mine ? TowHazard::kMineReach : h.radius * 0.85f, player_.position(), ship)) {
                continue;
            }
            if (h.mine) {
                set_off_mine(m, h, 1);
            }
            if (damage_player(1)) {
                player_destroyed();
                t.let_go();  // a ship that has just gone holds nobody
            }
            break;  // the first one leaves the ship safe for a moment
        }
    }
    if (m.outcome != MissionState::Outcome::Flying) {
        return;
    }
    t.loose = std::max(t.loose - dt, 0.0f);
    if (!t.hooked && player_.alive() && t.loose <= 0.0f && (player_.position() - t.pos).length() < Tow::kHook) {
        hook_towed(m);
    }
    if (t.hooked && !player_.alive()) {
        t.let_go();
    }
    const bool held = t.hooked;
    if (held) {
        t.cut = t.cutters > 0 ? t.cut + static_cast<float>(t.cutters) * dt / Tow::kCutSeconds : std::max(t.cut - Tow::kMend * dt, 0.0f);
        if (t.cut >= 1.0f) {
            snap_line(m);
        }
    } else if (t.adrift && player_.alive()) {
        t.away += dt;
        if (t.away >= Tow::kReach) {
            lose_mission(MissionState::Loss::BearAdrift);
            return;
        }
    }
    t.cutters = 0;
    throw_hazards(m, dt);
    if (held && t.hooked && !(wave_.phase == WavePhase::Intro && wave_.intro == kMissionIntroSeconds)) {
        t.hauled += dt;
        if (t.hauled >= plan.seconds) {
            t.cut = 0.0f;
            next_act();
        }
    }
}

}  // namespace shooter
