// Blackout: Kane's relay, with its fuses and the guns they feed, the ring round its core, the three locks, and the
// surge that it sends at a ship that shoots at what is under power.

#include <algorithm>
#include <cmath>
#include <numbers>

#include "game/story.hpp"
#include "game/world.hpp"

namespace shooter {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kTurn = 2.0f * kPi;

/// Which plate of a ring, if any, is where something of size `r` is.
int plate_at(Vec2 at, float r, float radius, float turned, int places, unsigned plates) {
    const Vec2 out = at - Relay::kRing;
    if (std::abs(out.length() - radius) > Relay::kThick * 0.5f + r) {
        return -1;
    }
    const float angle = wrap(heading_of(out) - turned, kTurn);
    const int place = static_cast<int>(angle / kTurn * static_cast<float>(places)) % places;
    return ((plates >> static_cast<unsigned>(place)) & 1U) != 0 ? place : -1;
}

}  // namespace

Vec2 Relay::lock_pos(int i) const {
    const float side = static_cast<float>(i - 1);
    return {kCore.x + side * kLockApart + kSlide * reach * std::sin(slide + side * 2.1f), kLockY};
}

unsigned Relay::plates(bool inner_one) const {
    if (inner_one) {
        return phase >= 2 ? 0b110110U : 0U;
    }
    return 0b11101110U;  // the gaps stay where they are, or a ship in one would be in a plate
}

// ---------------------------------------------------------------- the act

void World::open_relay(MissionState& m) {
    const int surges = m.act == m.first_act ? 0 : m.relay.surges;
    m.relay = {};
    m.relay.surges = surges;
    Relay& r = m.relay;
    const float scale = wave_.difficulty.enemy_hp;
    for (std::size_t i = 0; i < r.guns.size(); ++i) {
        r.guns[i].hp = RelayGun::kHp * scale;
        r.guns[i].timer = kMissionIntroSeconds + 1.0f + 0.55f * static_cast<float>(i);
    }
    for (Circuit& c : r.circuits) {
        c.fuse_hp = Circuit::kFuseHp * scale;
    }
    for (RelayLock& lock : r.locks) {
        lock.hp = RelayLock::kHp * scale;
    }
    r.core_hp = r.core_full = (m.relay_plan()->stage == RelayStage::Core ? Relay::kRoundHp : Relay::kPhaseHp[0]) * scale;
    r.fan_timer += kMissionIntroSeconds;
    r.burst_timer += kMissionIntroSeconds;
}

const Relay* World::relay() const {
    return mission_ && mission_->relay_plan() != nullptr ? &mission_->relay : nullptr;
}

std::vector<Vec2> World::relay_marks() const {
    std::vector<Vec2> marks;
    if (relay() == nullptr || mission_->outcome != MissionState::Outcome::Flying || relay()->dark > 0.0f) {
        return marks;
    }
    const Relay& r = *relay();
    switch (mission_->relay_plan()->stage) {
        case RelayStage::Fuses:
            for (int i = 0; i < Relay::kGuns; ++i) {
                if (!r.guns[static_cast<std::size_t>(i)].gone() && !r.powered(i)) {
                    marks.push_back(Relay::gun_pos(i));
                }
            }
            for (int c = 0; c < Relay::kCircuits; ++c) {
                if (!r.finished(c) && r.circuits[static_cast<std::size_t>(c)].live()) {
                    marks.push_back(r.fuse_pos(c));
                }
            }
            break;
        case RelayStage::Ring: marks.push_back(Relay::kRing); break;
        case RelayStage::Core:
            if (r.open > 0.0f) {
                marks.push_back(Relay::kCore);
                break;
            }
            for (int i = 0; i < 3; ++i) {
                if (!r.locks[static_cast<std::size_t>(i)].broken()) {
                    marks.push_back(r.lock_pos(i));
                }
            }
            break;
    }
    return marks;
}

// ---------------------------------------------------------------- shots at it

void World::load_relay(MissionState& m, float damage) {
    Relay& r = m.relay;
    r.calm = 0.0f;
    if (!r.waves.empty()) {
        return;  // it has only just let go
    }
    r.load += damage / (Relay::kLoad * wave_.difficulty.enemy_hp);
    if (r.load < 1.0f) {
        return;
    }
    r.load = 0.0f;
    ++r.surges;
    m.bonus_missed = true;
    // The gap is close enough to be reached.
    const float from = player_.position().x;
    r.waves.push_back({.gap_x = std::clamp(from + rng_.range(-190.0f, 190.0f), 80.0f, kWidth - 80.0f)});
    effects_.sound(Sound::Alert, from);
    rumble({0.5f, 0.6f, 0.3f});
    cue(Cue::PowerSurge);
}

void World::blow_fuse(MissionState& m, int circuit) {
    Circuit& c = m.relay.circuits[static_cast<std::size_t>(circuit)];
    explode(m.relay.fuse_pos(circuit), 70.0f, 18, Blast::Shield);
    rumble({0.3f, 0.4f, 0.2f});
    c.dark = Circuit::kDarkSeconds;
    c.socket = (c.socket + 1) % Circuit::kSockets;
    c.fuse_hp = Circuit::kFuseHp * wave_.difficulty.enemy_hp;
    score_ += 150;
    cue(Cue::FuseBlown);
}

bool World::strike_relay(Vec2 at, float radius, float shot, float force) {
    MissionState& m = *mission_;
    Relay& r = m.relay;
    const auto touches = [&](Vec2 part, float size) { return circles_overlap(at, radius, part, size); };
    const float damage = shot * force;
    const auto resist = [&] {  // it is under power, and takes the shot for what it is
        load_relay(m, shot);
        return true;
    };
    switch (m.relay_plan()->stage) {
        case RelayStage::Fuses:
            for (int c = 0; c < Relay::kCircuits; ++c) {
                Circuit& circuit = r.circuits[static_cast<std::size_t>(c)];
                if (circuit.live() && !r.finished(c) && touches(r.fuse_pos(c), Circuit::kFuseRadius)) {
                    circuit.fuse_hp -= damage;
                    circuit.fuse_flash = Relay::kFlashSeconds;
                    if (circuit.fuse_hp <= 0.0f) {
                        blow_fuse(m, c);
                    }
                    return true;
                }
            }
            for (int i = 0; i < Relay::kGuns; ++i) {
                RelayGun& gun = r.guns[static_cast<std::size_t>(i)];
                if (gun.gone() || !touches(Relay::gun_pos(i), RelayGun::kRadius)) {
                    continue;
                }
                if (r.powered(i)) {
                    return resist();
                }
                gun.hp -= damage;
                gun.flash = Relay::kFlashSeconds;
                if (gun.gone()) {
                    explode(Relay::gun_pos(i), 110.0f, 24, Blast::Fire);
                    rumble({0.5f, 0.4f, 0.25f});
                    score_ += 400;
                    earn_xp(400 / kScorePerXp);
                    if (r.finished(Relay::kGunOf[static_cast<std::size_t>(i)])) {
                        cue(Cue::CircuitOut);
                    }
                }
                return true;
            }
            return false;
        case RelayStage::Ring: {
            if (const int place = plate_at(at, radius, Relay::kOuter, r.outer, Relay::kOuterPlates, r.plates(false)); place >= 0) {
                return ((r.live_plates() >> static_cast<unsigned>(place)) & 1U) != 0 ? resist() : true;
            }
            if (plate_at(at, radius, Relay::kInner, r.inner, Relay::kInnerPlates, r.plates(true)) >= 0) {
                return true;
            }
            if (!touches(Relay::kRing, Relay::kCoreRadius)) {
                return false;
            }
            if (r.phase >= Relay::kPhases) {
                return true;  // it is out, and the act ends this tick
            }
            r.core_hp -= damage;
            r.core_flash = Relay::kFlashSeconds;
            if (r.core_hp <= 0.0f) {
                explode(Relay::kRing, 150.0f, 30, Blast::Fire);
                rumble({0.7f, 0.5f, 0.35f});
                score_ += 800;
                earn_xp(800 / kScorePerXp);
                if (++r.phase < Relay::kPhases) {
                    r.core_hp = r.core_full = Relay::kPhaseHp[static_cast<std::size_t>(r.phase)] * wave_.difficulty.enemy_hp;
                    r.settle = Relay::kSettleSeconds;
                    cue(r.phase == 1 ? Cue::RingLive : Cue::RingTwo);
                }
            }
            return true;
        }
        case RelayStage::Core: {
            for (int i = 0; i < 3; ++i) {
                RelayLock& lock = r.locks[static_cast<std::size_t>(i)];
                if (r.open > 0.0f || lock.broken() || !touches(r.lock_pos(i), RelayLock::kRadius)) {
                    continue;
                }
                lock.hp -= damage;
                lock.flash = Relay::kFlashSeconds;
                if (lock.hp <= 0.0f) {
                    lock.mend = Relay::kMendSeconds[static_cast<std::size_t>(r.phase)];
                    explode(r.lock_pos(i), 80.0f, 18, Blast::Shield);
                    rumble({0.3f, 0.4f, 0.2f});
                    score_ += 200;
                    if (std::ranges::all_of(r.locks, &RelayLock::broken)) {
                        r.open = Relay::kOpenSeconds;
                        effects_.sound(Sound::Dock, kWidth * 0.5f);
                        cue(Cue::CoreOpen);
                    } else {
                        aside(Cue::LockBroken);  // how the locks work comes first
                    }
                }
                return true;
            }
            if (!touches(Relay::kCore, Relay::kCoreRadius)) {
                return false;
            }
            if (r.open <= 0.0f) {
                return resist();
            }
            r.core_hp -= damage;
            r.core_flash = Relay::kFlashSeconds;
            if (r.core_hp <= 0.0f) {
                explode(Relay::kCore, 170.0f, 34, Blast::Fire);
                rumble({0.8f, 0.6f, 0.4f});
                score_ += 1200;
                earn_xp(1200 / kScorePerXp);
                r.core_hp = r.core_full = Relay::kRoundHp * wave_.difficulty.enemy_hp;
                shut_core(m);
                if (++r.phase >= Relay::kPhases) {
                    go_dark(m);
                }
            }
            return true;
        }
    }
    return false;
}

void World::shut_core(MissionState& m) {
    Relay& r = m.relay;
    r.open = 0.0f;
    for (RelayLock& lock : r.locks) {
        lock.mend = 0.0f;
        lock.hp = RelayLock::kHp * wave_.difficulty.enemy_hp;
    }
}

void World::go_dark(MissionState& m) {
    Relay& r = m.relay;
    r.dark = 1e-4f;
    r.waves.clear();
    r.load = 0.0f;
    for (Bullet& b : bullets_) {
        b.dead = b.dead || !b.from_player();
    }
    // The last of them arrive without anybody telling them whom to shoot at.
    for (const float x : {110.0f, 230.0f, 370.0f, 490.0f}) {
        births_.push_back(make_enemy(EnemyKind::Fighter, {x, -40.0f}));
    }
    for (const float x : {170.0f, 430.0f}) {
        births_.push_back(make_enemy(EnemyKind::Tank, {x, -70.0f}));
        births_.back().vel.y = 90.0f;
    }
    for (int i = 0; i < 7; ++i) {
        const float x = 60.0f + 80.0f * static_cast<float>(i);
        explode({x, 215.0f}, 120.0f, 16, Blast::Fire);
    }
    effects_.sound(Sound::Lost, kWidth * 0.5f);
    cue(Cue::RelayDark);
}

bool World::relay_stops(Bullet& b) {
    if (relay() == nullptr || mission_->outcome != MissionState::Outcome::Flying || mission_->relay.dark > 0.0f || b.pos.y < 0.0f) {
        return false;
    }
    if (!b.from_player()) {
        // Its own shots only come out through the gaps in the ring, and others stop at it as well.
        const Relay& r = mission_->relay;
        if (mission_->relay_plan()->stage == RelayStage::Ring &&
            (plate_at(b.pos, 0.0f, Relay::kOuter, r.outer, Relay::kOuterPlates, r.plates(false)) >= 0 ||
             plate_at(b.pos, 0.0f, Relay::kInner, r.inner, Relay::kInnerPlates, r.plates(true)) >= 0)) {
            b.dead = true;
            return true;
        }
        return false;
    }
    // A machine in front of it takes the shot.
    const bool taken = std::ranges::any_of(enemies_, [&](const Enemy& e) {
        return !e.dead && ((e.targetable() && circles_overlap(b.pos, b.radius, e.pos, e.radius())) || shield_covers(e, b.pos));
    });
    if (taken || !strike_relay(b.pos, b.radius, b.damage, b.kind == BulletKind::Flak ? Relay::kFlakForce : 1.0f)) {
        return false;
    }
    b.dead = true;
    effects_.hit(b);
    return true;
}

bool World::stray_stops(Bullet& b) {
    if (b.from_player() || !relay_out()) {
        return false;
    }
    for (Enemy& e : enemies_) {
        if (!e.dead && e.serial != b.shooter && e.targetable() && circles_overlap(b.pos, b.radius, e.pos, e.radius())) {
            b.dead = true;
            effects_.hit(b);
            damage_enemy(e, Relay::kStrayHit * wave_.difficulty.enemy_hp);
            return true;
        }
    }
    return false;
}

std::optional<Vec2> World::stray_target(Vec2 from) const {
    std::optional<Vec2> best;
    for (const Enemy& e : enemies_) {
        const float far = (e.pos - from).length();
        // `from` may be the muzzle of the machine whose turn it is, and that one doesn't aim at itself.
        if (!e.dead && e.targetable() && e.serial != acting_ && (!best || far < (*best - from).length())) {
            best = e.pos;
        }
    }
    return best;
}

void World::strike_relay_with(const std::function<bool(Vec2, float)>& struck, float damage) {
    if (relay() == nullptr || mission_->outcome != MissionState::Outcome::Flying || mission_->relay.dark > 0.0f) {
        return;
    }
    // Only what can be hurt: a beam or a bomb runs off what is under power.
    const RelayStage stage = mission_->relay_plan()->stage;
    for (const Vec2 mark : relay_marks()) {
        const float size = stage == RelayStage::Fuses                             ? (mark.y == Relay::kGunY ? RelayGun::kRadius : Circuit::kFuseRadius)
                           : stage == RelayStage::Ring || mark.y == Relay::kCore.y ? Relay::kCoreRadius
                                                                                   : RelayLock::kRadius;
        if (mission_->relay.dark <= 0.0f && struck(mark, size)) {
            strike_relay(mark, 1.0f, damage);
        }
    }
}

// ---------------------------------------------------------------- every tick

void World::shoot_from_ring(MissionState& m, float dt) {
    Relay& r = m.relay;
    if ((r.fan_timer -= dt) <= 0.0f) {
        r.fan_timer += Relay::kFanSeconds * wave_.difficulty.fire_interval;
        if (player_.alive()) {
            const Vec2 aim = aim_direction(Relay::kRing, player_.position());
            for (const float off : {-0.16f, 0.0f, 0.16f}) {
                fire_orb(Relay::kRing + aim * 30.0f, rotated(aim, off) * 210.0f, false);
            }
        }
    }
    if ((r.burst_timer -= dt) <= 0.0f) {
        r.burst_timer += Relay::kBurstSeconds * wave_.difficulty.fire_interval;
        fire_ring(Relay::kRing, 18, rng_.range(0.0f, kTurn), 135.0f, false);
    }
}

void World::update_ring(MissionState& m, float dt) {
    Relay& r = m.relay;
    constexpr std::array<float, 3> kOuterTurns{0.42f, -0.52f, 0.46f};
    r.outer = wrap(r.outer + kOuterTurns[static_cast<std::size_t>(std::min(r.phase, 2))] * dt, kTurn);
    r.inner = wrap(r.inner - 0.62f * dt, kTurn);
    shoot_from_ring(m, dt);
    if (wave_.phase == WavePhase::Intro && wave_.intro == kMissionIntroSeconds) {
        r.inside = 0.0f;
        return;  // time to get out of where it has just appeared
    }
    r.settle = std::max(r.settle - dt, 0.0f);
    const bool solid = r.settle <= 0.0f;
    const Vec2 at = player_.position();
    const float ship = player_.spec().hitbox_radius;
    if (!player_.alive() || (at - Relay::kRing).length() > Relay::kOuter - Relay::kThick * 0.5f) {
        r.inside = 0.0f;
    } else if ((r.inside += dt) >= Relay::kInsideSeconds) {
        r.inside = 0.0f;
        explode(Relay::kRing, 230.0f, 26, Blast::Shield);
        if (player_hittable() && damage_player(1)) {
            player_destroyed();
        }
        return;
    }
    if (r.inside > Relay::kInsideWarn) {
        cue(Cue::RingInside);
    }
    if (player_hittable() && ((at - Relay::kRing).length() < Relay::kCoreRadius + ship ||
                              (solid && (plate_at(at, ship, Relay::kOuter, r.outer, Relay::kOuterPlates, r.plates(false)) >= 0 ||
                                         plate_at(at, ship, Relay::kInner, r.inner, Relay::kInnerPlates, r.plates(true)) >= 0)))) {
        if (damage_player(1)) {
            player_destroyed();
        }
    }
}

void World::update_relay_guns(MissionState& m, float dt) {
    Relay& r = m.relay;
    for (std::size_t c = 0; c < r.circuits.size(); ++c) {
        Circuit& circuit = r.circuits[c];
        circuit.fuse_flash = std::max(circuit.fuse_flash - dt, 0.0f);
        if (circuit.dark > 0.0f && (circuit.dark -= dt) <= 0.0f) {
            circuit.dark = 0.0f;
            if (!r.finished(static_cast<int>(c))) {
                effects_.sound(Sound::Shield, r.fuse_pos(static_cast<int>(c)).x);
                cue(Cue::PowerBack);
            }
        }
    }
    for (int i = 0; i < Relay::kGuns; ++i) {
        RelayGun& gun = r.guns[static_cast<std::size_t>(i)];
        gun.flash = std::max(gun.flash - dt, 0.0f);
        if (gun.gone() || !r.powered(i)) {
            continue;  // it hangs there
        }
        const Vec2 at = Relay::gun_pos(i);
        if (player_.alive()) {
            gun.facing = turn_towards(gun.facing, heading_of(player_.position() - at), 1.6f * dt);
        }
        if ((gun.timer -= dt) <= 0.0f) {
            gun.timer += RelayGun::kFireSeconds * wave_.difficulty.fire_interval;
            const Vec2 way{std::sin(gun.facing), -std::cos(gun.facing)};
            const Vec2 aside{-way.y, way.x};
            for (const float side : {-7.0f, 7.0f}) {
                fire_orb(at + way * 30.0f + aside * side, way * 235.0f, false);
            }
        }
    }
}

void World::update_locks(MissionState& m, float dt) {
    Relay& r = m.relay;
    if (r.open <= 0.0f && r.phase > 0) {
        r.slide += dt * (0.7f + 0.15f * static_cast<float>(r.phase));
        r.reach = std::min(r.reach + dt / Relay::kReachSeconds, 1.0f);
    }
    for (RelayLock& lock : r.locks) {
        lock.flash = std::max(lock.flash - dt, 0.0f);
    }
    if (r.open > 0.0f) {
        if ((r.open -= dt) <= 0.0f) {
            shut_core(m);
            cue(Cue::CoreShut);
        }
        return;
    }
    for (RelayLock& lock : r.locks) {
        if (lock.broken() && (lock.mend -= dt) <= 0.0f) {
            lock.mend = 0.0f;
            lock.hp = RelayLock::kHp * wave_.difficulty.enemy_hp;
            effects_.sound(Sound::Shield, kWidth * 0.5f);
            cue(Cue::LockMended);
        }
    }
    if ((r.fan_timer -= dt) <= 0.0f) {
        r.fan_timer += Relay::kFanSeconds * wave_.difficulty.fire_interval;
        if (player_.alive()) {
            const Vec2 aim = aim_direction(Relay::kCore, player_.position());
            for (const float off : {-0.30f, -0.10f, 0.10f, 0.30f}) {
                fire_orb(Relay::kCore + aim * 40.0f, rotated(aim, off) * 215.0f, false);
            }
        }
    }
}

void World::update_surges(MissionState& m, float dt) {
    Relay& r = m.relay;
    for (PowerSurge& s : r.waves) {
        s.age += dt;
        if (s.age < PowerSurge::kWarnSeconds) {
            continue;
        }
        s.y += PowerSurge::kSpeed * dt;
        const Vec2 at = player_.position();
        const float ship = player_.spec().hitbox_radius;
        if (player_hittable() && std::abs(at.y - s.y) < PowerSurge::kHalfHeight + ship && std::abs(at.x - s.gap_x) > PowerSurge::kGapHalf - ship) {
            if (damage_player(1)) {
                player_destroyed();
                if (m.outcome != MissionState::Outcome::Flying) {
                    return;  // the last ship, and the surges are gone with it
                }
            }
        }
    }
    std::erase_if(r.waves, [](const PowerSurge& s) { return s.y > kHeight + 40.0f; });
}

void World::update_relay(MissionState& m, float dt) {
    Relay& r = m.relay;
    r.age += dt;
    r.core_flash = std::max(r.core_flash - dt, 0.0f);
    if (r.dark > 0.0f) {
        r.dark += dt;
        if (r.dark >= Relay::kDarkSeconds) {
            next_act();
        }
        return;
    }
    if ((r.calm += dt) > Relay::kLoadCalm) {
        r.load = std::max(r.load - Relay::kLoadFade * dt, 0.0f);
    }
    update_surges(m, dt);
    if (m.outcome != MissionState::Outcome::Flying) {
        return;
    }
    switch (m.relay_plan()->stage) {
        case RelayStage::Fuses:
            update_relay_guns(m, dt);
            if (r.finished(0) && r.finished(1) && r.finished(2)) {
                next_act();
            }
            break;
        case RelayStage::Ring:
            if (r.phase >= Relay::kPhases) {
                next_act();
                break;
            }
            update_ring(m, dt);
            break;
        case RelayStage::Core: update_locks(m, dt); break;
    }
}

}  // namespace shooter
