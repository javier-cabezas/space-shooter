// The raid on the depot: the overdrive, the riveters with their armour patches, and the two sentries that have
// lost the signal.

#include <algorithm>
#include <cmath>

#include "game/story.hpp"
#include "game/world.hpp"

namespace shooter {

namespace {

/// How much charge is in one of these.
float worth(const Enemy& e) {
    float points = 1.0f;
    switch (e.kind) {
        case EnemyKind::Mine: return 0.0f;
        case EnemyKind::Drone:
        case EnemyKind::Dart: break;
        case EnemyKind::Tank:
        case EnemyKind::Warden: points = 4.0f; break;
        case EnemyKind::Captain:
        case EnemyKind::Sentry: points = 12.0f; break;
        default: points = 2.0f; break;
    }
    return e.elite ? points * 2.0f : points;
}

}  // namespace

// ---------------------------------------------------------------- the overdrive

float World::fire_tempo() const {
    if (!mission_) {
        return 1.0f;
    }
    return mission_->spec->tempo * (mission_->overdrive.burn > 0.0f ? Overdrive::kBurnRate : 1.0f);
}

void World::charge_up(const Enemy& e) {
    MissionState& m = *mission_;
    Overdrive& a = m.overdrive;
    if (m.spec->overdrive.points <= 0) {
        return;
    }
    a.quiet = 0.0f;
    if (a.burn > 0.0f) {
        return;  // no more goes in until it is out
    }
    a.level += worth(e) / static_cast<float>(m.spec->overdrive.points);
    if (a.level < 1.0f) {
        return;
    }
    a.level = 1.0f;
    a.burn = Overdrive::kBurnSeconds;
    a.lit = 0.0f;
    ++a.surges;
    rumble({0.3f, 0.5f, 0.3f});
    cue(Cue::Overdriven);
}

void World::jolt() {
    if (mission_ && mission_->spec->overdrive.points > 0 && mission_->overdrive.burn <= 0.0f) {
        mission_->overdrive.level *= Overdrive::kJolt;
        mission_->overdrive.jolted = 0.5f;
    }
}

void World::update_overdrive(MissionState& m, float dt) {
    Overdrive& a = m.overdrive;
    a.age += dt;
    a.lit += dt;
    a.jolted = std::max(a.jolted - dt, 0.0f);
    if (m.outcome != MissionState::Outcome::Flying) {
        a.sweep = std::max(a.sweep - dt / Overdrive::kSweepSeconds, 0.0f);
        a.level = std::min(a.level, a.sweep);
        a.burn = a.sweep > 0.0f ? a.burn : 0.0f;
        if (m.spec->overdrive.points > 0 && m.outcome == MissionState::Outcome::Won && (a.blast -= dt) <= 0.0f) {
            // There it goes, rack by rack.
            a.blast = Overdrive::kBlastSeconds;
            const float side = rng_.unit() < 0.5f ? rng_.range(20.0f, 170.0f) : rng_.range(kWidth - 170.0f, kWidth - 20.0f);
            const float up = rng_.range(60.0f, kHeight - 60.0f);
            explode({side, up}, rng_.range(90.0f, 190.0f), 12, Blast::Fire);
        }
        return;
    }
    if (a.burn > 0.0f) {
        a.burn = std::max(a.burn - dt, 0.0f);
        a.level = a.burn / Overdrive::kBurnSeconds;  // it runs out as it shows
        a.quiet = 0.0f;
        return;
    }
    // Nobody is blamed for there being nothing to shoot at, or nothing to shoot with: the wait only goes on while there is.
    if (!player_.alive() || std::ranges::none_of(enemies_, [](const Enemy& e) { return !e.dead && e.targetable(); })) {
        return;
    }
    a.quiet += dt;
    if (a.quiet > Overdrive::kPatience) {
        a.level = std::max(a.level - Overdrive::kFade * dt, 0.0f);
    }
}

// ---------------------------------------------------------------- the patches

void World::throw_patch(const Enemy& e) {
    if (!mission_ || ending() || static_cast<int>(mission_->patches.size()) >= Patch::kMost) {
        return;
    }
    Patch p;
    const Vec2 way = aim_direction(e.pos, enemy_target(e.pos).value_or(e.pos + Vec2{0.0f, 100.0f}));
    p.pos = e.pos + way * 20.0f;
    p.vel = way * Patch::kSpeed;
    p.hp = p.max_hp = Patch::kHp * wave_.difficulty.enemy_hp;
    p.spin = rng_.range(-26.0f, 26.0f);
    mission_->patches.push_back(p);
}

void World::update_patches(MissionState& m, float dt) {
    const auto target = enemy_target();
    for (Patch& p : m.patches) {
        p.age += dt;
        p.flash = std::max(p.flash - dt, 0.0f);
        const bool domed = specials_.dome_timer > 0.0f && player_.alive();
        if (domed && circles_overlap(p.pos, Patch::kRadius, player_.position(), specials_.dome_radius)) {
            hurt_patch(p, 90.0f * wave_.difficulty.enemy_hp * dt);  // it burns up on the dome, or under it
        }
        if (p.stuck > 0.0f) {
            p.stuck += dt;
            if (!player_on_field() || p.stuck > Patch::kStuckSeconds || m.outcome == MissionState::Outcome::Won) {
                p.stuck = 0.0f;  // off it comes, and away down the screen
                p.age = Patch::kBendSeconds;
                p.vel = {player_.velocity().x * 0.3f, 190.0f};
                p.spin = 150.0f;
                p.fallen = true;
                continue;
            }
            p.pos = player_.mount({0.0f, -Patch::kNose});
            p.turn = player_.facing() / kDegToRad + 5.0f * std::sin(p.age * 9.0f);
            continue;
        }
        if (target && p.age < Patch::kBendSeconds) {
            const float want = heading_of(aim_direction(p.pos, *target));
            p.vel = from_angle(turn_towards(heading_of(p.vel), want, Patch::kTurnRate * dt), p.vel.length());
        }
        p.pos += p.vel * dt;
        p.turn += p.spin * dt;
        const auto on_nose = [](const Patch& other) { return other.stuck > 0.0f; };
        if (!p.fallen && p.hp > 0.0f && !domed && player_hittable() && circles_overlap(p.pos, Patch::kRadius, player_.position(), player_.spec().hitbox_radius + 8.0f) &&
            std::ranges::none_of(m.patches, on_nose)) {
            p.stuck = dt;
            p.pos = player_.mount({0.0f, -Patch::kNose});
            p.turn = player_.facing() / kDegToRad;
            rumble({0.15f, 0.25f, 0.12f});
            cue(Cue::PatchStuck);
        }
    }
    std::erase_if(m.patches, [](const Patch& p) {
        constexpr float kGone = 50.0f;
        return p.hp <= 0.0f || p.pos.x < -kGone || p.pos.x > kWidth + kGone || p.pos.y < -kGone || p.pos.y > kHeight + kGone;
    });
}

void World::hurt_patch(Patch& p, float damage) {
    if (p.hp <= 0.0f) {
        return;
    }
    p.hp -= damage;
    p.flash = Patch::kFlashSeconds;
    if (p.hp <= 0.0f) {
        explode(p.pos, 44.0f, 10, Blast::Fire);
        if (!ending()) {
            score_ += 50;
        }
    }
}

bool World::patch_stops(Bullet& b) {
    if (!mission_) {
        return false;
    }
    for (Patch& p : mission_->patches) {
        if (p.hp > 0.0f && circles_overlap(b.pos, b.radius, p.pos, Patch::kRadius)) {
            b.dead = true;
            effects_.hit(b);
            hurt_patch(p, b.from_player() ? b.damage : Patch::kEnemyShot * wave_.difficulty.enemy_hp);
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------- the riveters

void World::update_riveter(Enemy& e, float dt) {
    // While there is neither a ship nor its decoy they wait round the place where the next one comes in, and throw nothing.
    const auto target = enemy_target(e.pos);
    const Vec2 around = target.value_or(player_start());
    if (e.fleeing || e.age > kRiveterStaySeconds) {
        // It has no plates left, and goes off to the nearer side.
        e.fleeing = true;
        const Vec2 pace{e.pos.x < kWidth * 0.5f ? -kRiveterSpeed : kRiveterSpeed, -40.0f};
        e.vel += (pace - e.vel) * std::min(4.0f * dt, 1.0f);
    } else {
        // They crowd round the ship from above and never quite touch it.
        const Vec2 off = e.pos - around;
        Vec2 post = around + from_angle(e.phase * kRiveterSpread * kDegToRad, kRiveterDistance);
        post.x = std::clamp(post.x, 34.0f, kWidth - 34.0f);
        post.y = std::clamp(post.y + 12.0f * std::sin(e.age * 2.1f + e.phase), 120.0f, kHeight - 120.0f);
        Vec2 pace = ((post - e.pos) * 2.5f).clamped(kRiveterSpeed);
        if (const float far = off.length(); far < kRiveterClosest && far > 1.0f) {
            Vec2 out = off * (1.0f / far);
            if (e.pos.y < 30.0f && out.y < 0.0f) {
                out = {off.x >= 0.0f ? 0.95f : -0.95f, 0.3f};  // no room above: round the side of it
            }
            const float inward = std::min(pace.x * out.x + pace.y * out.y, 0.0f);
            pace = pace - out * inward + out * kRiveterSpeed;
        }
        e.vel += (pace - e.vel) * std::min(5.0f * dt, 1.0f);
    }
    e.pos += e.vel * dt;
    if (!e.fleeing && e.age > kRiveterArriveSeconds) {
        e.pos = {std::clamp(e.pos.x, 20.0f, kWidth - 20.0f), std::clamp(e.pos.y, 20.0f, kHeight - 20.0f)};  // backing off never takes it away
    }
    e.facing = turn_towards(e.facing, heading_of(aim_direction(e.pos, around)), 5.0f * dt);
    if (!target) {
        e.fire_timer = std::max(e.fire_timer, 0.5f);  // the next ship isn't met with one at once
    }
    if (e.fleeing || !target || e.pos.x < 0.0f || e.pos.x > kWidth || e.pos.y < 0.0f || (e.fire_timer -= dt) > 0.0f) {
        return;
    }
    e.fire_timer = kRiveterPatchSeconds * e.fire_scale;
    throw_patch(e);
}

// ---------------------------------------------------------------- the sentries

void World::update_sentry(Enemy& e, float dt) {
    using Quarrel = Enemy::Quarrel;
    const auto rival = std::ranges::find_if(enemies_, [&](const Enemy& o) { return o.kind == EnemyKind::Sentry && !o.dead && o.phase != e.phase; });
    const bool alone = rival == enemies_.end();
    const auto target = enemy_target(e.pos);
    const auto turn_to = [&](Vec2 at) { e.facing = turn_towards(e.facing, heading_of(aim_direction(e.pos, at)), 5.0f * dt); };
    // Shots that nothing without the signal is safe from, the other one first of all.
    const auto fire = [&](auto&& volley) {
        const std::size_t first = bullets_.size();
        volley();
        for (Bullet& b : std::span(bullets_).subspan(first)) {
            b.rival = e.phase < 0.0f ? -1 : 1;
        }
    };
    if (!e.settled) {
        e.pos.y = std::min(e.pos.y + e.vel.y * dt, e.target_y);
        e.settled = e.pos.y >= e.target_y;
        e.age = 0.0f;  // its sway starts from there
        return;
    }
    if (alone && e.calls == 0) {
        // Nothing keeps it busy any more, and what repairs the depot comes to its help.
        e.calls = 1;
        e.quarrel = Quarrel::None;
        e.volley = 0;
        e.fire_timer = 1.6f;
    }
    const Vec2 want = alone ? Vec2{kWidth * 0.5f + 190.0f * std::sin(e.age * 0.8f), kSentryLine + 25.0f * std::sin(e.age * 1.3f)}
                            : Vec2{kWidth * 0.5f + e.phase * (165.0f + 45.0f * std::sin(e.age * 0.7f)), e.target_y + e.phase * 35.0f * std::sin(e.age * 0.45f)};
    e.vel = ((want - e.pos) * 3.0f).clamped(170.0f);
    e.pos += e.vel * dt;
    e.fire_timer -= dt;
    switch (e.quarrel) {
        case Quarrel::None: {
            turn_to(target.value_or(Vec2{e.pos.x, kHeight}));
            if (e.fire_timer > 0.0f) {
                return;
            }
            e.fire_timer = kSentryFireSeconds * e.fire_scale * (alone ? 0.8f : 1.0f);
            const Vec2 muzzle = e.pos + e.forward() * 30.0f;
            const int step = e.volley++ % 5;
            if (step == 4 && !alone) {
                e.quarrel = Quarrel::Warning;
                e.fire_timer = kQuarrelWarnSeconds;
            } else if (step == 2 || step == 4) {
                fire([&] { fire_ring(e.pos, alone ? 18 : 12, rng_.range(0.0f, 0.5f), 125.0f * e.shot_speed, true); });
            } else {
                fire([&] { fire_fan(muzzle, step == 1 ? 3 : 5, step == 1 ? 7.0f : 13.0f, (step == 1 ? 250.0f : 200.0f) * e.shot_speed, false); });
            }
            return;
        }
        case Quarrel::Warning:
            turn_to(rival->pos);
            if (e.fire_timer <= 0.0f) {
                e.quarrel = Quarrel::Firing;
                e.fire_timer = 0.0f;
                e.bursts = kQuarrelShots;
            }
            return;
        case Quarrel::Firing:
            turn_to(rival->pos);
            if (e.fire_timer > 0.0f) {
                return;
            }
            fire([&] { fire_orb(e.pos + e.forward() * 30.0f, aim_direction(e.pos, rival->pos) * 330.0f, true); });
            e.fire_timer = kQuarrelGapSeconds;
            if (--e.bursts <= 0) {
                e.quarrel = Quarrel::None;
                e.fire_timer = kSentryFireSeconds * e.fire_scale;
            }
            return;
    }
}

bool World::rival_stops(Bullet& b) {
    if (b.rival == 0) {
        return false;
    }
    for (Enemy& e : enemies_) {
        const bool own = e.kind == EnemyKind::Sentry && (e.phase < 0.0f ? -1 : 1) == b.rival;
        if (!own && !e.dead && e.targetable() && circles_overlap(b.pos, b.radius, e.pos, e.radius())) {
            b.dead = true;
            effects_.hit(b);
            damage_enemy(e, kSentryHit * wave_.difficulty.enemy_hp);
            return true;
        }
    }
    return false;
}

}  // namespace shooter
