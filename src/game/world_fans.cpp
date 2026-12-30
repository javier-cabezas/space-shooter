// Kane's fan club: the applause, the fans with their photographs, and the two who say they are its president.

#include <algorithm>
#include <cmath>

#include "game/story.hpp"
#include "game/world.hpp"

namespace shooter {

namespace {

/// How much the crowd likes to see one of these go.
float worth(const Enemy& e) {
    float points = 1.0f;
    switch (e.kind) {
        case EnemyKind::Mine: return 0.0f;
        case EnemyKind::Drone:
        case EnemyKind::Dart: break;
        case EnemyKind::Tank:
        case EnemyKind::Warden: points = 4.0f; break;
        case EnemyKind::Captain:
        case EnemyKind::President: points = 12.0f; break;
        default: points = 2.0f; break;
    }
    return e.elite ? points * 2.0f : points;
}

}  // namespace

// ---------------------------------------------------------------- the applause

float World::fire_tempo() const {
    if (!mission_) {
        return 1.0f;
    }
    return mission_->spec->tempo * (mission_->applause.house > 0.0f ? Applause::kHouseRate : 1.0f);
}

void World::applaud(const Enemy& e) {
    MissionState& m = *mission_;
    Applause& a = m.applause;
    if (m.spec->applause.points <= 0) {
        return;
    }
    a.quiet = 0.0f;
    if (a.house > 0.0f) {
        return;  // it can't get any louder
    }
    a.level += worth(e) / static_cast<float>(m.spec->applause.points);
    if (a.level < 1.0f) {
        return;
    }
    a.level = 1.0f;
    a.house = Applause::kHouseSeconds;
    a.party = 0.0f;
    ++a.houses;
    rumble({0.3f, 0.5f, 0.3f});
    cue(Cue::HouseDown);
}

void World::boo() {
    if (mission_ && mission_->spec->applause.points > 0 && mission_->applause.house <= 0.0f) {
        mission_->applause.level *= Applause::kBoo;
        mission_->applause.booed = 0.5f;
    }
}

void World::update_applause(MissionState& m, float dt) {
    Applause& a = m.applause;
    a.age += dt;
    a.party += dt;
    a.booed = std::max(a.booed - dt, 0.0f);
    if (m.outcome != MissionState::Outcome::Flying) {
        a.sweep = std::max(a.sweep - dt / Applause::kSweepSeconds, 0.0f);
        a.level = std::min(a.level, a.sweep);
        a.house = a.sweep > 0.0f ? a.house : 0.0f;
        return;
    }
    if (a.house > 0.0f) {
        a.house = std::max(a.house - dt, 0.0f);
        a.level = a.house / Applause::kHouseSeconds;  // it runs out as it shows
        a.quiet = 0.0f;
        return;
    }
    a.quiet += dt;
    // Nobody is blamed for there being nothing to shoot at.
    const bool anyone = std::ranges::any_of(enemies_, [](const Enemy& e) { return !e.dead && e.targetable(); });
    if (a.quiet > Applause::kPatience && anyone) {
        a.level = std::max(a.level - Applause::kFade * dt, 0.0f);
    }
}

// ---------------------------------------------------------------- the photographs

void World::throw_photo(const Enemy& e) {
    if (!mission_ || ending() || static_cast<int>(mission_->photos.size()) >= Photo::kMost) {
        return;
    }
    Photo p;
    const Vec2 way = aim_direction(e.pos, enemy_target(e.pos).value_or(e.pos + Vec2{0.0f, 100.0f}));
    p.pos = e.pos + way * 20.0f;
    p.vel = way * Photo::kSpeed;
    p.hp = p.max_hp = Photo::kHp * wave_.difficulty.enemy_hp;
    p.spin = rng_.range(-26.0f, 26.0f);
    mission_->photos.push_back(p);
}

void World::update_photos(MissionState& m, float dt) {
    const auto target = enemy_target();
    for (Photo& p : m.photos) {
        p.age += dt;
        p.flash = std::max(p.flash - dt, 0.0f);
        const bool domed = specials_.dome_timer > 0.0f && player_.alive();
        if (domed && circles_overlap(p.pos, Photo::kRadius, player_.position(), specials_.dome_radius)) {
            hurt_photo(p, 90.0f * wave_.difficulty.enemy_hp * dt);  // it burns up on the dome, or under it
        }
        if (p.stuck > 0.0f) {
            p.stuck += dt;
            if (!player_.alive() || p.stuck > Photo::kStuckSeconds || m.outcome == MissionState::Outcome::Won) {
                p.stuck = 0.0f;  // off it comes, and away down the screen
                p.age = Photo::kBendSeconds;
                p.vel = {player_.velocity().x * 0.3f, 190.0f};
                p.spin = 150.0f;
                p.fallen = true;
                continue;
            }
            p.pos = player_.mount({0.0f, -Photo::kNose});
            p.turn = player_.facing() / kDegToRad + 5.0f * std::sin(p.age * 9.0f);
            continue;
        }
        if (target && p.age < Photo::kBendSeconds) {
            const float want = heading_of(aim_direction(p.pos, *target));
            p.vel = from_angle(turn_towards(heading_of(p.vel), want, Photo::kTurnRate * dt), p.vel.length());
        }
        p.pos += p.vel * dt;
        p.turn += p.spin * dt;
        const auto on_nose = [](const Photo& other) { return other.stuck > 0.0f; };
        if (!p.fallen && p.hp > 0.0f && !domed && player_hittable() && circles_overlap(p.pos, Photo::kRadius, player_.position(), player_.spec().hitbox_radius + 8.0f) &&
            std::ranges::none_of(m.photos, on_nose)) {
            p.stuck = dt;
            rumble({0.15f, 0.25f, 0.12f});
            cue(Cue::PhotoStuck);
        }
    }
    std::erase_if(m.photos, [](const Photo& p) {
        constexpr float kGone = 50.0f;
        return p.hp <= 0.0f || p.pos.x < -kGone || p.pos.x > kWidth + kGone || p.pos.y < -kGone || p.pos.y > kHeight + kGone;
    });
}

void World::hurt_photo(Photo& p, float damage) {
    if (p.hp <= 0.0f) {
        return;
    }
    p.hp -= damage;
    p.flash = Photo::kFlashSeconds;
    if (p.hp <= 0.0f) {
        explode(p.pos, 44.0f, 10, Blast::Fire);
        if (!ending()) {
            score_ += 50;
        }
    }
}

bool World::photo_stops(Bullet& b) {
    if (!mission_) {
        return false;
    }
    for (Photo& p : mission_->photos) {
        if (p.hp > 0.0f && circles_overlap(b.pos, b.radius, p.pos, Photo::kRadius)) {
            b.dead = true;
            effects_.hit(b);
            hurt_photo(p, b.from_player() ? b.damage : Photo::kEnemyShot * wave_.difficulty.enemy_hp);
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------- the fans

void World::update_fan(Enemy& e, float dt) {
    const auto target = enemy_target(e.pos);
    if (e.fleeing || e.age > kFanStaySeconds || !target) {
        // It has its picture, and goes off to the nearer side.
        e.fleeing = true;
        const Vec2 pace{e.pos.x < kWidth * 0.5f ? -kFanSpeed : kFanSpeed, -40.0f};
        e.vel += (pace - e.vel) * std::min(4.0f * dt, 1.0f);
    } else {
        // They crowd round the ship from above and never quite touch it.
        const Vec2 off = e.pos - *target;
        Vec2 post = *target + from_angle(e.phase * kFanSpread * kDegToRad, kFanDistance);
        post.x = std::clamp(post.x, 34.0f, kWidth - 34.0f);
        post.y = std::clamp(post.y + 12.0f * std::sin(e.age * 2.1f + e.phase), 120.0f, kHeight - 120.0f);
        Vec2 pace = ((post - e.pos) * 2.5f).clamped(kFanSpeed);
        if (const float far = off.length(); far < kFanClosest && far > 1.0f) {
            Vec2 out = off * (1.0f / far);
            if (e.pos.y < 30.0f && out.y < 0.0f) {
                out = {off.x >= 0.0f ? 0.95f : -0.95f, 0.3f};  // no room above: round the side of it
            }
            const float inward = std::min(pace.x * out.x + pace.y * out.y, 0.0f);
            pace = pace - out * inward + out * kFanSpeed;
        }
        e.vel += (pace - e.vel) * std::min(5.0f * dt, 1.0f);
    }
    e.pos += e.vel * dt;
    if (!e.fleeing && e.age > kFanArriveSeconds) {
        e.pos = {std::clamp(e.pos.x, 20.0f, kWidth - 20.0f), std::clamp(e.pos.y, 20.0f, kHeight - 20.0f)};  // backing off never takes it away
    }
    e.facing = turn_towards(e.facing, target ? heading_of(aim_direction(e.pos, *target)) : Enemy::kDown, 5.0f * dt);
    if (e.fleeing || e.pos.x < 0.0f || e.pos.x > kWidth || e.pos.y < 0.0f || (e.fire_timer -= dt) > 0.0f) {
        return;
    }
    e.fire_timer = kFanPhotoSeconds * e.fire_scale;
    throw_photo(e);
}

// ---------------------------------------------------------------- the presidents

void World::update_president(Enemy& e, float dt) {
    using Quarrel = Enemy::Quarrel;
    const auto rival = std::ranges::find_if(enemies_, [&](const Enemy& o) { return o.kind == EnemyKind::President && !o.dead && o.phase != e.phase; });
    const bool alone = rival == enemies_.end();
    const auto target = enemy_target(e.pos);
    const auto turn_to = [&](Vec2 at) { e.facing = turn_towards(e.facing, heading_of(aim_direction(e.pos, at)), 5.0f * dt); };
    // Shots that the other one is not safe from.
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
        // Unopposed: the whole club is on its side now.
        e.calls = 1;
        e.quarrel = Quarrel::None;
        e.volley = 0;
        e.fire_timer = 1.6f;
    }
    const Vec2 want = alone ? Vec2{kWidth * 0.5f + 190.0f * std::sin(e.age * 0.8f), kPresidentLine + 25.0f * std::sin(e.age * 1.3f)}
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
            e.fire_timer = kPresidentFireSeconds * e.fire_scale * (alone ? 0.8f : 1.0f);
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
                e.fire_timer = kPresidentFireSeconds * e.fire_scale;
            }
            return;
    }
}

bool World::rival_stops(Bullet& b) {
    if (b.rival == 0) {
        return false;
    }
    for (Enemy& e : enemies_) {
        if (e.kind == EnemyKind::President && !e.dead && e.targetable() && (e.phase < 0.0f ? -1 : 1) != b.rival &&
            circles_overlap(b.pos, b.radius, e.pos, e.radius())) {
            b.dead = true;
            effects_.hit(b);
            damage_enemy(e, kPresidentHit * wave_.difficulty.enemy_hp);
            return true;
        }
    }
    return false;
}

}  // namespace shooter
