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
    power_ups_.clear();
    loadout_ = {};
    specials_ = {};
    prev_input_ = {};
    bomb_flash_ = 0.0f;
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

    if (run_finished_) {
        update_effects(dt);
        return;  // waiting for the game to leave this run
    }
    if (game_over_timer_ > 0.0f) {
        game_over_timer_ -= dt;
        if (game_over_timer_ <= 0.0f) {
            game_over_timer_ = 0.0f;
            if (auto_restart_) {
                start_run();
            } else {
                run_finished_ = true;
                return;  // nothing more happens in a finished run
            }
        }
    } else {
        ++run_ticks_;
        // Respawn first, so the respawn tick also handles this tick's input.
        if (!player_.alive() && (respawn_timer_ -= dt) <= 0.0f) {
            player_.respawn(player_start());
        }
        if (player_.alive()) {
            player_.update(input, dt, play_bounds());
            loadout_.rapid_timer = std::max(loadout_.rapid_timer - dt, 0.0f);
            const float cooldown =
                primary_weapon(hull_).cooldown * (loadout_.rapid_timer > 0.0f ? kRapidCooldownScale : 1.0f);
            if (player_.tick_weapon(input.fire || input.fire_pressed, cooldown, dt)) {
                fire_primary();
            }
            fire_missiles(dt);
            update_specials(input, dt);
            if (input.bomb_pressed || (input.bomb && !prev_input_.bomb)) {
                use_bomb();
            }
        }
    }
    prev_input_ = input.without_edges();

    // Special timers run down even while the ship is dead, so effects finish cleanly.
    specials_.beam_timer = std::max(specials_.beam_timer - dt, 0.0f);
    specials_.dome_timer = std::max(specials_.dome_timer - dt, 0.0f);
    for (auto& a : specials_.afterimages) {
        a.age += dt;
    }
    std::erase_if(specials_.afterimages, [](const Afterimage& a) { return a.age >= Afterimage::kLifetime; });
    bomb_flash_ = std::max(bomb_flash_ - dt, 0.0f);

    update_bullets(dt);
    update_enemies(dt);
    resolve_collisions();
    update_power_ups(dt);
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
    for (const Muzzle& m : primary_volley(hull_, loadout_.weapon_level)) {
        Bullet b;
        b.kind = w.kind;
        b.pos = muzzle + Vec2{m.offset_x, 0.0f};
        b.vel = from_angle(m.angle_deg * kDegToRad, w.speed);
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
    for (auto& b : bullets_) {
        b.age += dt;
        if (b.homing) {
            const float kTurnRate = b.kind == BulletKind::Missile ? 4.5f : 7.0f;  // rad/s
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
    maybe_drop(e.pos, drop_chance(e.kind));
}

void World::damage_enemy(Enemy& e, float damage) {
    if (e.dead) {
        return;
    }
    e.hp -= damage;
    e.hit_flash = 0.06f;
    if (e.hp <= 0.0f) {
        kill_enemy(e);
    }
}

void World::destroy_asteroid(BackgroundSim::Asteroid& a) {
    a.hp = 0.0f;
    if (game_over_timer_ <= 0.0f) {
        score_ += 50;
    }
    explode(a.pos, a.radius() * 2.5f, 10);
    maybe_drop(a.pos, kAsteroidDropChance);
}

bool World::damage_player(int damage) {
    if (!player_.alive() || player_.invulnerable()) {
        return false;
    }
    if (loadout_.shield_hits > 0) {
        --loadout_.shield_hits;
        player_.make_invulnerable(0.5f);  // a short grace so one burst can't strip the whole shield
        explode(player_.position(), 30.0f, 6);
        return false;
    }
    return player_.take_hit(damage);
}

void World::player_destroyed() {
    explode(player_.position(), 90.0f, 30);
    // Dying costs a weapon level and a thrust level; timed power-ups and the shield end.
    loadout_.weapon_level = std::max(loadout_.weapon_level - 1, 1);
    loadout_.rapid_timer = 0.0f;
    loadout_.missile_timer = 0.0f;
    loadout_.missile_cooldown = 0.0f;
    loadout_.shield_hits = 0;
    player_.lose_thrust_level();
    specials_.lance_hold = 0.0f;
    specials_.dome_timer = 0.0f;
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
                    if (b.charges_special) {
                        // Only damage actually dealt counts: overkill on a 1-hp drone doesn't.
                        add_charge(std::min(b.damage, e.hp) * kChargePerDamage);
                    }
                    damage_enemy(e, b.damage);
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
                        destroy_asteroid(a);
                    }
                    break;
                }
            }
        } else {
            const Vec2 p = player_.position();
            // Bulwark: enemy shots meeting the dome, from any side, come back as flak.
            if (specials_.dome_timer > 0.0f && player_.alive() && circles_overlap(b.pos, b.radius, p, kDomeRadius)) {
                b.kind = BulletKind::Flak;
                b.vel = {b.vel.x * 0.5f, -(std::abs(b.vel.y) + 220.0f)};
                b.damage = 2.0f;
                b.radius = 5.0f;
                b.homing = false;
                b.age = 0.0f;
                b.charges_special = false;
                continue;
            }
            if (player_hittable() && circles_overlap(b.pos, b.radius, p, player_r)) {
                b.dead = true;
                if (damage_player(1)) {
                    player_destroyed();
                }
            } else if (hull_ == Hull::Wisp && !b.grazed && player_hittable() &&
                       circles_overlap(b.pos, b.radius, p, player_r + kGrazeDistance)) {
                // Only a real near miss counts: not shots passing through while invulnerable.
                b.grazed = true;  // a near miss charges Phase Drift
                add_charge(kGrazeCharge);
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
            damage_enemy(e, 10.0f);
            if (damage_player(2)) {
                player_destroyed();
            }
            return;
        }
    }
    for (auto& a : asteroids) {
        if (a.hp > 0.0f && circles_overlap(a.pos, a.radius() * 0.85f, player_.position(), player_r)) {
            if (damage_player(1)) {
                player_destroyed();
                return;
            }
        }
    }
}

// ---------------------------------------------------------------- specials, bombs, missiles

void World::add_charge(float amount) {
    if (game_over_timer_ <= 0.0f) {
        loadout_.special_charge = std::min(loadout_.special_charge + amount, 1.0f);
    }
}

void World::fire_missiles(float dt) {
    if (loadout_.missile_timer <= 0.0f) {
        loadout_.missile_cooldown = 0.0f;  // the next pod fires at once
        return;
    }
    loadout_.missile_timer = std::max(loadout_.missile_timer - dt, 0.0f);
    if ((loadout_.missile_cooldown -= dt) > 0.0f) {
        return;
    }
    loadout_.missile_cooldown = kMissileInterval;
    for (const float side : {-1.0f, 1.0f}) {
        Bullet m;
        m.kind = BulletKind::Missile;
        m.pos = player_.position() + Vec2{side * 18.0f, -4.0f};
        m.vel = {side * 70.0f, -300.0f};
        m.radius = 4.0f;
        m.damage = 3.0f;
        m.homing = true;
        bullets_.push_back(m);
    }
}

void World::update_specials(const PlayerInput& input, float dt) {
    const bool full = loadout_.special_charge >= 1.0f;
    const bool pressed = input.special_pressed || (input.special && !prev_input_.special);
    const bool released = input.special_released || (!input.special && prev_input_.special);
    switch (hull_) {
        case Hull::Lance:
            // Hold to charge for a second, release to fire. Letting go early cancels.
            if (released && specials_.lance_hold >= kLanceChargeSeconds) {
                fire_rail_lance();
            }
            if (input.special && full && !released) {
                specials_.lance_hold += dt;
            } else {
                specials_.lance_hold = 0.0f;
            }
            break;
        case Hull::Aegis:
            if (pressed && full && specials_.dome_timer <= 0.0f) {  // no wasting a running dome
                loadout_.special_charge = 0.0f;
                specials_.dome_timer = kDomeSeconds;
            }
            break;
        case Hull::Wisp:
            if (pressed && full) {
                loadout_.special_charge = 0.0f;
                phase_drift(input.move);
            }
            break;
    }
}

void World::fire_rail_lance() {
    loadout_.special_charge = 0.0f;
    const Vec2 p = player_.position();
    specials_.beam_timer = kBeamSeconds;
    specials_.beam_x = p.x;
    specials_.beam_bottom = p.y - 24.0f;
    // A piercing beam: everything in the column above the ship takes the hit.
    for (auto& e : enemies_) {
        if (!e.dead && e.targetable() && e.pos.y < p.y &&
            std::abs(e.pos.x - p.x) < kBeamHalfWidth + e.spec().radius * 0.6f) {
            damage_enemy(e, kBeamDamage);
        }
    }
    for (auto& a : background_.asteroids()) {
        if (a.hp > 0.0f && a.pos.y > 0.0f && a.pos.y < p.y &&
            std::abs(a.pos.x - p.x) < kBeamHalfWidth + a.radius() * 0.6f) {
            destroy_asteroid(a);
        }
    }
}

void World::phase_drift(Vec2 move) {
    const Vec2 dir = move.length() > 0.2f ? move.normalized() : Vec2{0.0f, -1.0f};
    const Vec2 from = player_.position();
    const Vec2 to = clamp_to(from + dir * kDashDistance, play_bounds());
    // Three afterimages along the path, each loosing a fan of seeking bolts.
    for (const float t : {0.25f, 0.5f, 0.75f}) {
        const Vec2 at{lerp(from.x, to.x, t), lerp(from.y, to.y, t)};
        specials_.afterimages.push_back({at, 0.0f});
        for (const float angle : {-20.0f, 0.0f, 20.0f}) {
            Bullet b;
            b.kind = BulletKind::Bolt;
            b.pos = at + Vec2{0.0f, -16.0f};
            b.vel = from_angle(angle * kDegToRad, 520.0f);
            b.radius = 4.0f;
            b.damage = 1.5f;
            b.homing = true;
            b.charges_special = false;
            bullets_.push_back(b);
        }
    }
    player_.teleport(to, play_bounds());
    player_.make_invulnerable(kDashSeconds);  // untouchable mid-dash
}

void World::use_bomb() {
    if (loadout_.bombs <= 0) {
        return;
    }
    --loadout_.bombs;
    bomb_flash_ = kBombFlashSeconds;
    player_.make_invulnerable(1.0f);
    for (auto& b : bullets_) {
        if (!b.from_player() && !b.dead) {
            b.dead = true;
            sparks_.push_back({b.pos, {0.0f, -40.0f}, 0.0f, 0.4f});
        }
    }
    for (auto& e : enemies_) {
        if (e.targetable() && e.pos.y < kHeight) {
            damage_enemy(e, kBombDamage);
        }
    }
    for (auto& a : background_.asteroids()) {
        if (a.hp > 0.0f && a.pos.y > 0.0f && a.pos.y < kHeight) {
            destroy_asteroid(a);
        }
    }
}

// ---------------------------------------------------------------- power-ups

void World::add_power_up(PowerUpKind kind, Vec2 pos) {
    PowerUp p;
    p.kind = kind;
    p.pos = pos;
    p.anchor_x = pos.x;
    power_ups_.push_back(p);
}

void World::maybe_drop(Vec2 pos, float chance) {
    if (game_over_timer_ <= 0.0f && rng_.unit() < chance) {
        add_power_up(roll_power_up(rng_), {std::clamp(pos.x, 20.0f, kWidth - 20.0f), pos.y});
    }
}

void World::apply_power_up(PowerUpKind kind) {
    switch (kind) {
        case PowerUpKind::Weapon:
            loadout_.weapon_level = std::min(loadout_.weapon_level + 1, kMaxWeaponLevel);
            break;
        case PowerUpKind::Heal:
            player_.heal(2);
            break;
        case PowerUpKind::Speed:
            player_.add_thrust_level();
            break;
        case PowerUpKind::Rapid:
            loadout_.rapid_timer = kRapidSeconds;
            break;
        case PowerUpKind::Shield:
            loadout_.shield_hits = kMaxShield;
            break;
        case PowerUpKind::Missile:
            loadout_.missile_timer = kMissileSeconds;
            break;
        case PowerUpKind::Bomb:
            loadout_.bombs = std::min(loadout_.bombs + 1, kMaxBombs);
            break;
        case PowerUpKind::Life:
            lives_ = std::min(lives_ + 1, kMaxLives);
            break;
    }
}

void World::update_power_ups(float dt) {
    const bool can_collect = player_.alive() && game_over_timer_ <= 0.0f;
    for (auto& p : power_ups_) {
        p.age += dt;
        p.pos.y += PowerUp::kFallSpeed * dt;
        p.pos.x = p.anchor_x + std::sin(p.age * 2.0f) * 10.0f;
        if (can_collect && !p.taken &&
            circles_overlap(p.pos, PowerUp::kRadius, player_.position(), player_.spec().hitbox_radius + 6.0f)) {
            p.taken = true;
            score_ += 50;
            apply_power_up(p.kind);
        }
    }
    std::erase_if(power_ups_, [](const PowerUp& p) { return p.taken || p.pos.y > kHeight + 30.0f; });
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
