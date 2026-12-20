#include "game/world.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace shooter {

namespace {

constexpr float kDegToRad = std::numbers::pi_v<float> / 180.0f;
constexpr float kOffscreenMargin = 60.0f;

Vec2 from_angle(float radians, float speed) { return {std::sin(radians) * speed, -std::cos(radians) * speed}; }

bool outside_arena(Vec2 p, float margin) {
    return p.x < -margin || p.x > World::kWidth + margin || p.y < -margin || p.y > World::kHeight + margin;
}

}  // namespace

World::World(Hull hull, std::uint64_t seed)
    : hull_(hull), rng_(seed ^ 0x9e3779b97f4a7c15ULL), player_(hull, player_start()), background_(seed) {}

void World::start_run() {
    player_ = Player(hull_, player_start());
    player_.respawn(player_start());
    bullets_.clear();
    enemies_.clear();
    explosions_.clear();
    sparks_.clear();
    score_ = 0;
    lives_ = kStartLives;
    run_ticks_ = 0;
    spawn_timer_ = 2.0f;
    respawn_timer_ = 0.0f;
}

void World::tick(const PlayerInput& input) {
    const auto dt = static_cast<float>(kTickSeconds);
    ++ticks_;
    background_.update(dt);

    if (game_over_timer_ > 0.0f) {
        game_over_timer_ -= dt;
        if (game_over_timer_ <= 0.0f) {
            game_over_timer_ = 0.0f;
            start_run();
        }
    } else {
        ++run_ticks_;
        if (player_.alive()) {
            player_.update(input, dt, play_bounds());
            if (player_.tick_weapon(input.fire, primary_weapon(hull_).cooldown, dt)) {
                fire_primary();
            }
        } else if ((respawn_timer_ -= dt) <= 0.0f) {
            player_.respawn(player_start());
        }
    }

    update_bullets(dt);
    update_enemies(dt);
    resolve_collisions();
    update_effects(dt);
    if (spawning_ && game_over_timer_ <= 0.0f) {
        update_spawner(dt);
    }

    std::erase_if(bullets_, [](const Bullet& b) { return b.dead; });
    std::erase_if(enemies_, [](const Enemy& e) { return e.dead; });
    background_.remove_destroyed_asteroids();
}

// ---------------------------------------------------------------- player weapon

void World::fire_primary() {
    const PrimaryWeapon& w = primary_weapon(hull_);
    const Vec2 muzzle = player_.position() + Vec2{0.0f, -22.0f};
    const float centre = static_cast<float>(w.shots - 1) * 0.5f;
    for (int i = 0; i < w.shots; ++i) {
        const float k = static_cast<float>(i) - centre;
        Bullet b;
        b.kind = w.kind;
        b.pos = muzzle + Vec2{k * w.offset_x, 0.0f};
        b.vel = from_angle(k * w.spread_deg * kDegToRad, w.speed);
        b.radius = w.radius;
        b.damage = w.damage;
        b.homing = w.homing;
        bullets_.push_back(b);
    }
}

const Enemy* World::nearest_enemy(Vec2 from) const {
    const Enemy* best = nullptr;
    float best_d2 = 0.0f;
    for (const auto& e : enemies_) {
        if (e.dead || !e.targetable() || e.pos.y > from.y) {
            continue;  // only seek visible targets ahead of the bolt
        }
        const Vec2 d = e.pos - from;
        const float d2 = d.x * d.x + d.y * d.y;
        if (best == nullptr || d2 < best_d2) {
            best = &e;
            best_d2 = d2;
        }
    }
    return best;
}

void World::update_bullets(float dt) {
    constexpr float kTurnRate = 7.0f;  // rad/s for seeking bolts
    for (auto& b : bullets_) {
        b.age += dt;
        if (b.homing) {
            if (const Enemy* target = nearest_enemy(b.pos)) {
                const float speed = b.vel.length();
                const float current = std::atan2(b.vel.x, -b.vel.y);
                const Vec2 to = target->pos - b.pos;
                if (to.x * to.x + to.y * to.y > 1.0f) {  // on top of the target: keep course
                    const float wanted = std::atan2(to.x, -to.y);
                    float diff = wanted - current;
                    while (diff > std::numbers::pi_v<float>) { diff -= 2.0f * std::numbers::pi_v<float>; }
                    while (diff < -std::numbers::pi_v<float>) { diff += 2.0f * std::numbers::pi_v<float>; }
                    const float step = std::clamp(diff, -kTurnRate * dt, kTurnRate * dt);
                    b.vel = from_angle(current + step, speed);
                }
            }
        }
        b.pos += b.vel * dt;
        if (outside_arena(b.pos, 20.0f) || b.age > Bullet::kMaxLifetime) {
            b.dead = true;
        }
    }
}

// ---------------------------------------------------------------- enemies

void World::spawn_enemy(EnemyKind kind, Vec2 pos, std::optional<float> weave_phase) {
    Enemy e;
    e.kind = kind;
    e.pos = pos;
    e.hp = e.spec().hp;
    e.anchor_x = pos.x;
    e.phase = weave_phase ? *weave_phase : random_weave_phase();
    switch (kind) {
        case EnemyKind::Drone:
            e.vel = {0.0f, 85.0f};
            break;
        case EnemyKind::Dart: {
            // Short entry, then a straight dive at where the player was.
            e.vel = {0.0f, 60.0f};
            e.fire_timer = 0.6f;  // reused as the dive countdown
            break;
        }
        case EnemyKind::Fighter:
            e.vel = {0.0f, 140.0f};
            e.target_y = rng_.range(110.0f, 260.0f);
            e.fire_timer = rng_.range(0.8f, 1.6f);
            break;
        case EnemyKind::Tank:
            e.vel = {0.0f, 32.0f};
            e.fire_timer = 2.0f;
            break;
    }
    enemies_.push_back(e);
}

float World::random_weave_phase() {
    // 0 or pi: sin(phase) == 0, so the weave stays centred on the spawn x (within the
    // +-amplitude the spawn ranges allow for) while the first swing goes left or right at random.
    return rng_.unit() < 0.5f ? 0.0f : std::numbers::pi_v<float>;
}

void World::enemy_fire(Enemy& e) {
    const Vec2 aim = player_.alive() ? aim_direction(e.pos, player_.position()) : Vec2{0.0f, 1.0f};
    if (e.kind == EnemyKind::Fighter) {
        Bullet b;
        b.kind = BulletKind::EnemyOrb;
        b.pos = e.pos + Vec2{0.0f, 18.0f};
        b.vel = aim * 210.0f;
        b.radius = 5.0f;
        bullets_.push_back(b);
    } else if (e.kind == EnemyKind::Tank) {
        const float base = std::atan2(aim.x, -aim.y);
        for (int i = -2; i <= 2; ++i) {
            Bullet b;
            b.kind = BulletKind::EnemyOrbBig;
            b.pos = e.pos + Vec2{0.0f, 26.0f};
            b.vel = from_angle(base + static_cast<float>(i) * 14.0f * kDegToRad, 150.0f);
            b.radius = 7.0f;
            bullets_.push_back(b);
        }
    }
}

void World::update_enemies(float dt) {
    for (auto& e : enemies_) {
        e.age += dt;
        e.hit_flash = std::max(e.hit_flash - dt, 0.0f);
        switch (e.kind) {
            case EnemyKind::Drone:
                e.pos.y += e.vel.y * dt;
                // Offset by sin(phase) so the weave starts exactly at the spawn point.
                e.pos.x = e.anchor_x + (std::sin(e.age * 2.2f + e.phase) - std::sin(e.phase)) * 46.0f;
                break;
            case EnemyKind::Dart:
                // The dive countdown only runs once the dart is visible, so it never dives in unseen.
                if (e.fire_timer > 0.0f && e.pos.y > 0.0f && (e.fire_timer -= dt) <= 0.0f) {
                    const Vec2 target = player_.alive() ? player_.position() : Vec2{e.pos.x, kHeight};
                    e.vel = (target - e.pos).normalized() * 290.0f;
                    if (e.vel.y < 80.0f) {
                        e.vel.y = 80.0f;  // always keep diving downward
                    }
                }
                e.pos += e.vel * dt;
                break;
            case EnemyKind::Fighter:
                if (e.age < 9.0f) {
                    // Drop in to the patrol line, then strafe side to side.
                    if (e.pos.y < e.target_y) {
                        e.pos.y = std::min(e.pos.y + e.vel.y * dt, e.target_y);
                    }
                    e.pos.x = std::clamp(
                        e.anchor_x + (std::sin(e.age * 0.9f + e.phase) - std::sin(e.phase)) * 120.0f, 30.0f,
                        kWidth - 30.0f);
                } else {
                    e.pos.y += 170.0f * dt;  // leave downward
                }
                break;
            case EnemyKind::Tank:
                e.pos.y += e.vel.y * dt;
                break;
        }
        if ((e.kind == EnemyKind::Fighter || e.kind == EnemyKind::Tank) && e.pos.y > 0.0f && e.pos.y < kHeight &&
            e.age < 30.0f) {
            if ((e.fire_timer -= dt) <= 0.0f) {
                enemy_fire(e);
                e.fire_timer = e.kind == EnemyKind::Fighter ? 1.6f : 2.4f;
            }
        }
        if (e.pos.y > kHeight + kOffscreenMargin || e.pos.x < -kOffscreenMargin * 2 ||
            e.pos.x > kWidth + kOffscreenMargin * 2) {
            e.dead = true;  // escaped: no score
        }
    }
}

// ---------------------------------------------------------------- collisions

void World::kill_enemy(Enemy& e) {
    e.dead = true;
    if (game_over_timer_ <= 0.0f) {  // shots still in flight after game over don't score
        score_ += static_cast<std::uint64_t>(e.spec().score);
    }
    explode(e.pos, e.spec().radius * 3.0f, e.kind == EnemyKind::Tank ? 24 : 12);
}

void World::player_destroyed() {
    explode(player_.position(), 90.0f, 30);
    --lives_;
    if (lives_ <= 0) {
        game_over_timer_ = kGameOverDelay;
    } else {
        respawn_timer_ = kRespawnDelay;
    }
}

void World::resolve_collisions() {
    auto& asteroids = background_.asteroids();
    const float player_r = player_.spec().hitbox_radius;
    // Re-evaluated for every shot: the first hit this tick makes the player invulnerable (or dead),
    // and later shots must then pass through rather than be consumed.
    auto player_hittable = [&] { return player_.alive() && !player_.invulnerable() && game_over_timer_ <= 0.0f; };

    for (auto& b : bullets_) {
        if (b.dead) {
            continue;
        }
        if (b.from_player()) {
            for (auto& e : enemies_) {
                if (!e.dead && e.targetable() && circles_overlap(b.pos, b.radius, e.pos, e.spec().radius)) {
                    b.dead = true;
                    e.hp -= b.damage;
                    e.hit_flash = 0.06f;
                    if (e.hp <= 0.0f) {
                        kill_enemy(e);
                    }
                    break;
                }
            }
            if (b.dead) {
                continue;
            }
            for (auto& a : asteroids) {
                if (a.hp > 0.0f && circles_overlap(b.pos, b.radius, a.pos, a.radius())) {
                    b.dead = true;
                    a.hp -= b.damage;
                    if (a.hp <= 0.0f) {
                        if (game_over_timer_ <= 0.0f) {
                            score_ += 50;
                        }
                        explode(a.pos, a.radius() * 2.5f, 10);
                    }
                    break;
                }
            }
        } else if (player_hittable() && circles_overlap(b.pos, b.radius, player_.position(), player_r)) {
            b.dead = true;
            if (player_.take_hit(1)) {
                player_destroyed();
            }
        }
    }

    if (!player_hittable()) {
        return;  // no ramming while invulnerable: otherwise a fresh respawn could plough through a wave
    }
    // Ramming: the enemy takes heavy damage, the player two hull points. One ram per tick at most;
    // the hit makes the player invulnerable anyway.
    for (auto& e : enemies_) {
        if (!e.dead && circles_overlap(e.pos, e.spec().radius, player_.position(), player_r)) {
            e.hp -= 10.0f;
            e.hit_flash = 0.06f;
            if (e.hp <= 0.0f) {
                kill_enemy(e);
            }
            if (player_.take_hit(2)) {
                player_destroyed();
            }
            return;
        }
    }
    for (auto& a : asteroids) {
        if (a.hp > 0.0f && circles_overlap(a.pos, a.radius() * 0.85f, player_.position(), player_r)) {
            if (player_.take_hit(1)) {
                player_destroyed();
                return;
            }
        }
    }
}

// ---------------------------------------------------------------- effects

void World::explode(Vec2 pos, float size, int sparks) {
    explosions_.push_back({pos, size, 0.0f, 0.45f + size * 0.002f});
    for (int i = 0; i < sparks; ++i) {
        const float angle = rng_.range(0.0f, 2.0f * std::numbers::pi_v<float>);
        const float speed = rng_.range(60.0f, 260.0f);
        sparks_.push_back({pos, from_angle(angle, speed), 0.0f, rng_.range(0.3f, 0.7f)});
    }
}

void World::update_effects(float dt) {
    for (auto& x : explosions_) {
        x.age += dt;
    }
    for (auto& s : sparks_) {
        s.age += dt;
        s.pos += s.vel * dt;
        s.vel *= std::exp(-3.0f * dt);  // drag
    }
    std::erase_if(explosions_, [](const Explosion& x) { return x.age >= x.lifetime; });
    std::erase_if(sparks_, [](const Spark& s) { return s.age >= s.lifetime; });
}

// ---------------------------------------------------------------- spawner

void World::update_spawner(float dt) {
    if ((spawn_timer_ -= dt) > 0.0f) {
        return;
    }
    spawn_wave();
    // Waves come faster as the run goes on, down to one every 1.4 s.
    spawn_timer_ = std::max(1.4f, 3.6f - run_time() * 0.02f) * rng_.range(0.85f, 1.15f);
}

void World::spawn_wave() {
    const float roll = rng_.unit();
    const float t = run_time();
    const bool tanks_unlocked = t > 30.0f;
    const bool fighters_unlocked = t > 10.0f;
    if (tanks_unlocked && roll < 0.12f) {
        spawn_enemy(EnemyKind::Tank, {rng_.range(80.0f, kWidth - 80.0f), -50.0f});
    } else if (fighters_unlocked && roll < 0.38f) {
        const int count = t > 45.0f ? 2 : 1;
        for (int i = 0; i < count; ++i) {
            spawn_enemy(EnemyKind::Fighter, {rng_.range(70.0f, kWidth - 70.0f), -30.0f - 50.0f * static_cast<float>(i)});
        }
    } else if (roll < 0.62f) {
        const float x = rng_.range(60.0f, kWidth - 60.0f);
        spawn_enemy(EnemyKind::Dart, {x - 22.0f, -30.0f});
        spawn_enemy(EnemyKind::Dart, {x + 22.0f, -60.0f});
    } else {
        // A column of drones weaving in step (shared phase).
        const float x = rng_.range(90.0f, kWidth - 90.0f);
        const float phase = random_weave_phase();
        for (int i = 0; i < 5; ++i) {
            spawn_enemy(EnemyKind::Drone, {x, -30.0f - 44.0f * static_cast<float>(i)}, phase);
        }
    }
}

}  // namespace shooter
