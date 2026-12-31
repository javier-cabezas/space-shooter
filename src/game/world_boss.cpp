#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <optional>

#include "game/world.hpp"

// How the bosses fight: the part of World that flies the Boss of boss.hpp through its script.

namespace shooter {

namespace {

// Where the middle of a dive's column may be, for the hull to stay on screen.
constexpr float kDiveLeft = Boss::kHalfWidth + 10.0f;
constexpr float kDiveRight = World::kWidth - Boss::kHalfWidth - 10.0f;

// The lowest a beaten boss drops its reward, however far down it dived, so there is time to reach it.
constexpr float kLowestReward = World::kHeight * 0.6f;

}  // namespace

void World::spawn_boss() {
    Boss b;
    b.kind = mission_ ? mission_->spec->boss : BossKind::Dreadnought;
    b.pos = {kWidth * 0.5f, Boss::kEntryY};
    b.max_hp = b.hp = wave_.difficulty.boss_hp * b.spec().toughness;
    b.gun_hp.fill(b.gun_max_hp());
    b.loop = wave_.difficulty.loop;
    b.fire_scale = std::max(0.7f, 1.0f - 0.1f * static_cast<float>(b.loop));
    b.shot_speed = std::min(1.0f + 0.1f * static_cast<float>(b.loop), 1.4f);
    boss_ = b;
    boss_beaten_ = false;
    if (wave_.phase == WavePhase::BossWarning) {
        wave_.phase = WavePhase::Boss;  // so the warning can't bring a second boss
        wave_.timer = 0.0f;
    }
}

// ---------------------------------------------------------------- shots

void World::fire_orb(Vec2 pos, Vec2 vel, bool big) {
    Bullet b;
    b.kind = big ? BulletKind::EnemyOrbBig : BulletKind::EnemyOrb;
    b.pos = pos;
    b.vel = vel;
    b.radius = big ? 7.0f : 5.0f;
    bullets_.push_back(b);
    effects_.enemy_fires(b.kind, pos);
}

void World::fire_ring(Vec2 pos, int count, float offset, float speed, bool big) {
    const float step = 2.0f * std::numbers::pi_v<float> / static_cast<float>(count);
    for (int i = 0; i < count; ++i) {
        fire_orb(pos, from_angle(offset + step * static_cast<float>(i), speed), big);
    }
}

void World::fire_fan(Vec2 pos, int count, float spread_deg, float speed, bool big) {
    const auto target = enemy_target(pos);
    const Vec2 aim = target ? aim_direction(pos, *target) : Vec2{0.0f, 1.0f};
    const float base = heading_of(aim);
    const float centre = static_cast<float>(count - 1) * 0.5f;
    for (int i = 0; i < count; ++i) {
        fire_orb(pos, from_angle(base + (static_cast<float>(i) - centre) * spread_deg * kDegToRad, speed), big);
    }
}

void World::fire_shell(Vec2 pos, float speed) {
    const auto target = enemy_target();
    fire_orb(pos, (target ? aim_direction(pos, *target) : Vec2{0.0f, 1.0f}) * speed, true);
    bullets_.back().fuse = kShellFuse;
}

void World::burst_shells(float dt) {
    const std::size_t count = bullets_.size();  // the shots made here join after these
    for (std::size_t i = 0; i < count; ++i) {
        Bullet& b = bullets_[i];
        if (b.dead || b.from_player() || b.fuse <= 0.0f || (b.fuse -= dt) > 0.0f) {
            continue;
        }
        b.dead = true;
        const Vec2 at = b.pos;
        const float heading = heading_of(b.vel);
        explode(at, 46.0f, 8, Blast::Shell);
        fire_ring(at, kShellShots, heading, 125.0f, false);
    }
}

void World::clear_enemy_shots() {
    for (auto& b : bullets_) {
        if (!b.from_player() && !b.dead) {
            b.dead = true;
            effects_.spark({b.pos, {0.0f, -40.0f}, 0.0f, 0.4f});
        }
    }
}

// ---------------------------------------------------------------- the fight

void World::boss_says(BossCue cue) {
    if (!mission_ || game_over_timer_ > 0.0f) {
        return;
    }
    if (const Speech* line = boss_call(mission_->spec->id, cue)) {
        mission_->radio = line;
        mission_->radio_age = 0.0f;
        mission_->radio_cue = false;
        mission_->radio_seconds = MissionState::kBossRadioSeconds;
    }
}

void World::update_boss(float dt) {
    if (!boss_) {
        return;
    }
    Boss& b = *boss_;
    b.state_time += dt;
    b.hit_flash = std::max(b.hit_flash - dt, 0.0f);
    for (float& flash : b.gun_flash) {
        flash = std::max(flash - dt, 0.0f);
    }
    b.strain = std::max(b.strain - b.max_hp / b.spec().pace * dt, 0.0f);
    const Vec2 before = b.pos;
    auto set_state = [&](Boss::State s) {
        b.state = s;
        b.state_time = 0.0f;
    };
    auto start_fighting = [&] {
        set_state(Boss::State::Fighting);
        b.fight_time = 0.0f;
        b.timer_a = 0.8f;
        b.timer_b = 2.0f;
        b.step = 0;
        begin_boss_step(b);
    };
    auto hull_explosion = [&](float size) {
        const auto& c = Boss::kHitboxes[static_cast<std::size_t>(rng_.unit() * static_cast<float>(Boss::kHitboxes.size())) %
                                        Boss::kHitboxes.size()];
        // One statement each, so every compiler makes the draws in this order.
        const float dx = rng_.range(-c.radius, c.radius);
        const float dy = rng_.range(-c.radius, c.radius);
        explode(b.pos + c.offset + Vec2{dx, dy} * 0.7f, size, 6);
    };
    auto back_away = [&] {
        const Vec2 to = Vec2{kWidth * 0.5f, Boss::kReelY} - b.pos;
        b.pos += to.clamped(190.0f * dt);
    };
    switch (b.state) {
        case Boss::State::Entering:
            b.pos.y = std::min(b.pos.y + Boss::kEntrySpeed * dt, Boss::kStationY);
            if (b.pos.y >= Boss::kStationY) {
                start_fighting();
            }
            break;
        case Boss::State::Fighting:
            b.fight_time += dt;
            b.step_time += dt;
            if (game_over_timer_ <= 0.0f) {
                boss_attack(b, dt);
                update_spotlights(b, dt);
                move_boss(b, dt);
            } else {
                b.spotlights.clear();
                drift_boss(b, dt);  // the run is lost: no more moves, it only goes back to its station
            }
            break;
        case Boss::State::Reeling:
            back_away();
            if (b.state_time >= Boss::kReelSeconds) {
                set_state(Boss::State::Fighting);
                // Not before he has finished talking.
                constexpr float kQuiet = MissionState::kBossRadioSeconds - Boss::kReelSeconds + 0.1f;
                b.timer_a = std::max(b.timer_a, kQuiet);
                b.timer_b = std::max(b.timer_b, kQuiet);
                next_boss_step(b);
            }
            break;
        case Boss::State::Transition:
            back_away();
            if ((b.explosion_timer -= dt) <= 0.0f) {
                b.explosion_timer = 0.15f;
                hull_explosion(rng_.range(30.0f, 55.0f));
            }
            if (b.state_time >= Boss::kTransitionSeconds) {
                b.phase = std::min(b.phase + 1, Boss::kPhases - 1);
                start_fighting();
            }
            break;
        case Boss::State::Dying:
            b.pos.y += 18.0f * dt;  // sinks as it breaks up
            if ((b.explosion_timer -= dt) <= 0.0f) {
                b.explosion_timer = 0.1f;
                hull_explosion(rng_.range(40.0f, 80.0f));
            }
            if (b.state_time >= Boss::kDyingSeconds) {
                defeat_boss();
                return;
            }
            break;
    }
    b.vel = (b.pos - before) * (1.0f / dt);
    // It is heavy: it takes about a third of a second to lean over.
    b.lean += (std::clamp(b.vel.x / Boss::kLeanSpeed, -1.0f, 1.0f) - b.lean) * (1.0f - std::exp(-5.0f * dt));
}

void World::next_boss_step(Boss& b) {
    b.step = (b.step + 1) % b.spec().script[static_cast<std::size_t>(b.phase)].size();
    begin_boss_step(b);
}

void World::begin_boss_step(Boss& b) {
    b.step_time = 0.0f;
    b.leg = 0;
    b.spotlights.clear();
    const BossStep& step = b.current();
    const Vec2 target = enemy_target().value_or(player_start());
    switch (step.move) {
        case BossMove::Drift: break;
        case BossMove::Spotlights:
            // One more for each gun already gone.
            light_spotlights(b, step.count + (b.armoured() ? Boss::kGuns - b.guns_working() : 0));
            effects_.sound(Sound::Alert, b.pos.x);
            break;
        case BossMove::Lap:
            // Down the side the player is further from, so there is time to get out of the way.
            b.lap_side = target.x < kWidth * 0.5f ? 1.0f : -1.0f;
            effects_.sound(Sound::Alert, b.pos.x);
            break;
        case BossMove::Dive:
            b.dive_x = std::clamp(target.x, kDiveLeft, kDiveRight);
            effects_.sound(Sound::Alert, b.dive_x);
            break;
    }
}

// ---------------------------------------------------------------- moves

void World::move_boss(Boss& b, float dt) {
    const BossStep& step = b.current();
    switch (step.move) {
        case BossMove::Drift:
            drift_boss(b, dt);
            if (b.step_time >= step.seconds) {
                next_boss_step(b);
            }
            break;
        case BossMove::Spotlights:
            drift_boss(b, dt);
            if (b.spotlights.empty()) {
                next_boss_step(b);
            }
            break;
        case BossMove::Lap: lap_boss(b, dt); break;
        case BossMove::Dive: dive_boss(b, dt); break;
    }
}

void World::drift_boss(Boss& b, float dt) {
    // Each phase has its own path; the boss eases towards it so changes of move don't jump.
    // The side-to-side sweeps were tuned on a 480-wide field and widen with the field.
    constexpr float kSweep = kWidth / 480.0f;
    static_assert(kWidth * 0.5f + 125.0f * kSweep + Boss::kHalfWidth <= kWidth, "the boss would sweep off screen");
    Vec2 target;
    float speed = 120.0f;
    switch (b.phase) {
        case 0:
            target = {kWidth * 0.5f + std::sin(b.fight_time * 0.55f) * 110.0f * kSweep,
                      Boss::kStationY + std::sin(b.fight_time * 1.1f) * 8.0f};
            break;
        case 1:
            target = {kWidth * 0.5f + std::sin(b.fight_time * 0.8f) * 125.0f * kSweep,
                      Boss::kStationY + std::sin(b.fight_time * 1.4f) * 12.0f};
            speed = 160.0f;
            break;
        default: {
            // Enraged: shadows the player (or their decoy) across the screen.
            const float px = enemy_target().value_or(Vec2{kWidth * 0.5f, 0.0f}).x;
            target = {std::clamp(px, Boss::kHalfWidth + 10.0f, kWidth - Boss::kHalfWidth - 10.0f),
                      Boss::kStationY + 10.0f + std::sin(b.fight_time * 2.0f) * 14.0f};
            speed = 85.0f;
            break;
        }
    }
    b.pos += (target - b.pos).clamped(speed * dt);
}

void World::lap_boss(Boss& b, float dt) {
    if (b.leg == 0) {
        // The way round is marked first, while the boss lines up at its start.
        b.pos += (b.lap_point(Boss::kLapPoints) - b.pos).clamped(160.0f * dt);
        if (b.step_time >= Boss::kLapWarnSeconds) {
            b.leg = 1;
            b.timer_a = 0.4f;
        }
        return;
    }
    const Vec2 to = b.lap_point(b.leg) - b.pos;
    const float step = Boss::kLapSpeed * dt;
    b.pos += to.clamped(step);
    if (to.length() <= step && ++b.leg > Boss::kLapPoints) {
        next_boss_step(b);
    }
}

void World::dive_boss(Boss& b, float dt) {
    switch (b.leg) {
        case 0: {
            if (b.step_time < Boss::kDiveTrackSeconds) {
                if (const auto target = enemy_target()) {
                    b.dive_x = std::clamp(target->x, kDiveLeft, kDiveRight);
                }
            }
            // Over the column by the time it comes down it, however far that was.
            const Vec2 to = Vec2{b.dive_x, Boss::kStationY - 20.0f} - b.pos;
            const float left = Boss::kDiveWarnSeconds - b.step_time;
            b.pos += left > dt ? to * std::min(6.0f * dt, 1.0f) : to;
            if (left <= 0.0f) {
                b.leg = 1;
            }
            break;
        }
        case 1:
            b.pos.y += Boss::kDiveSpeed * dt;
            if (b.pos.y >= Boss::kDiveBottom) {
                b.pos.y = Boss::kDiveBottom;
                b.leg = 2;
                b.timer_a = 0.9f;
                fire_ring(b.pos + Boss::kEyeOffset, Boss::kDiveShots, 0.0f, 150.0f * b.shot_speed, false);
                rumble({0.7f, 0.3f, 0.25f});
            }
            break;
        default:
            b.pos.y -= Boss::kDiveClimbSpeed * dt;
            if (b.pos.y <= Boss::kStationY) {
                b.pos.y = Boss::kStationY;
                next_boss_step(b);
            }
            break;
    }
}

// ---------------------------------------------------------------- spotlights

void World::light_spotlights(Boss& b, int count) {
    // The first follows the player, the second waits to one side of them and the third above.
    const float side = rng_.unit() < 0.5f ? -1.0f : 1.0f;
    const std::array<Vec2, 3> offsets{Vec2{}, Vec2{side * 112.0f, 0.0f}, Vec2{-side * 40.0f, -112.0f}};
    for (int i = 0; i < std::min(count, static_cast<int>(offsets.size())); ++i) {
        b.spotlights.push_back({b.pos + Vec2{0.0f, 60.0f}, offsets[static_cast<std::size_t>(i)],
                                -Spotlight::kApart * static_cast<float>(i)});
    }
    // The show lights that got away join in, one after another and each straight at the ship, so there is
    // always a way out of the next one.
    const int extra = mission_ ? std::min((mission_->lights_left + 1) / 2, Spotlight::kMostExtra) : 0;
    for (int i = 0; i < extra; ++i) {
        b.spotlights.push_back({b.pos + Vec2{0.0f, 60.0f}, {}, -Spotlight::kExtraWait - Spotlight::kExtraApart * static_cast<float>(i)});
    }
}

void World::update_spotlights(Boss& b, float dt) {
    const auto target = enemy_target();
    for (Spotlight& s : b.spotlights) {
        s.age += dt;
        if (!s.lit()) {
            s.pos = b.pos + Vec2{0.0f, 60.0f};
        } else if (!s.locked() && target) {
            const Vec2 to = clamp_to(*target + s.offset, field()) - s.pos;
            s.pos += to.clamped(Spotlight::kSpeed * dt);
        }
        if (s.age >= Spotlight::kStrikeSeconds) {
            land_volley(s.pos, Spotlight::kRadius, Spotlight::kDamage);
        }
    }
    std::erase_if(b.spotlights, [](const Spotlight& s) { return s.age >= Spotlight::kStrikeSeconds; });
}

void World::land_volley(Vec2 pos, float radius, int damage) {
    explode(pos, radius * 1.9f, 16, Blast::Fire);
    rumble({0.4f, 0.2f, 0.15f});
    fire_ring(pos, Spotlight::kShots, 0.3f, 135.0f, false);
    if (!player_hittable() || !circles_overlap(pos, radius, player_.position(), player_.spec().hitbox_radius)) {
        return;
    }
    if (specials_.dome_timer > 0.0f) {
        record_block();  // the Bulwark takes it
    } else if (damage_player(damage)) {
        player_destroyed();
    }
}

// ---------------------------------------------------------------- fire

void World::boss_attack(Boss& b, float dt) {
    const BossStep& step = b.current();
    const float k = b.fire_scale;
    const float v = b.shot_speed;
    const Vec2 eye = b.pos + Boss::kEyeOffset;
    b.timer_a -= dt;
    b.timer_b -= dt;
    if ((step.move == BossMove::Lap || step.move == BossMove::Dive) && b.leg == 0) {
        return;  // the warning is quiet
    }
    if (step.move == BossMove::Dive) {
        if (b.leg == 2 && b.timer_a <= 0.0f) {  // parting shots as it climbs back
            b.timer_a = 0.9f * k;
            fire_fan(eye, 3, 14.0f, 190.0f * v, false);
        }
        return;
    }
    switch (step.fire) {
        case BossFire::None: break;
        case BossFire::Guns:
            // Aimed fans from the guns in turn; one left alone fires faster and wider.
            if (b.timer_a <= 0.0f && b.guns_working() > 0) {
                const bool alone = b.guns_working() == 1;
                b.timer_a = (alone ? 0.75f : 0.85f) * k;
                const int gun = b.gun_working(b.port_next ? 0 : 1) == b.port_next ? 0 : 1;
                fire_fan(b.gun_pos(gun), alone ? 5 : 3, 12.0f, 210.0f * v, false);
                b.port_next = !b.port_next;
            }
            if (b.timer_b <= 0.0f) {
                b.timer_b = 2.4f * k;
                b.spiral_angle += 0.5f;
                fire_ring(eye, 18, b.spiral_angle, 125.0f * v, true);
            }
            break;
        case BossFire::Spiral:
            // A double spiral in bursts, with drones launched from under the wings.
            if (std::fmod(b.step_time, 3.0f) < 2.1f && b.timer_a <= 0.0f) {
                b.timer_a = 0.09f * k;
                b.spiral_angle += 0.33f;
                fire_orb(eye, from_angle(b.spiral_angle, 155.0f * v), false);
                fire_orb(eye, from_angle(b.spiral_angle + std::numbers::pi_v<float>, 155.0f * v), false);
            }
            if (b.timer_b <= 0.0f) {
                b.timer_b = 6.0f * k;
                const auto alive = std::ranges::count_if(enemies_, [](const Enemy& e) { return !e.dead; });
                if (alive < 6) {
                    for (const auto& gun : Boss::kGunBoxes) {
                        spawn_enemy(EnemyKind::Drone, b.pos + gun.offset + Vec2{0.0f, 14.0f});
                        enemies_.back().minion = true;
                    }
                }
            }
            break;
        case BossFire::Fireworks:
            if (b.timer_a <= 0.0f) {
                b.timer_a = 0.68f * k;
                fire_shell(eye, 180.0f * v);
            }
            break;
        case BossFire::Rage:
            if (b.timer_a <= 0.0f) {
                b.timer_a = 0.95f * k;
                fire_fan(eye, 5, 11.0f, 230.0f * v, false);
            }
            if (b.timer_b <= 0.0f) {
                b.timer_b = 2.4f * k;
                b.spiral_angle += std::numbers::pi_v<float> / 20.0f;
                fire_ring(eye, 20, b.spiral_angle, 140.0f * v, true);
            }
            break;
    }
}

// ---------------------------------------------------------------- damage

bool World::boss_touches(Vec2 pos, float radius) const {
    return boss_->gun_touched(0, pos, radius) || boss_->gun_touched(1, pos, radius) || boss_->overlaps(pos, radius);
}

float World::hit_boss(Vec2 pos, float radius, float damage) {
    if (!boss_->armoured()) {
        return damage_boss(damage);
    }
    return damage_guns({boss_->gun_touched(0, pos, radius), boss_->gun_touched(1, pos, radius)}, damage);
}

float World::damage_guns(const std::array<bool, Boss::kGuns>& struck, float damage) {
    const auto count = std::ranges::count(struck, true);
    float dealt = 0.0f;
    for (int i = 0; i < Boss::kGuns; ++i) {
        if (struck[static_cast<std::size_t>(i)]) {
            dealt += damage_boss(damage / static_cast<float>(count), i);
        }
    }
    return dealt;
}

void World::bomb_boss(float damage) {
    if (boss_->armoured()) {
        damage_guns({boss_->gun_working(0), boss_->gun_working(1)}, damage);
    } else {
        damage_boss(damage);
    }
}

float World::damage_boss(float damage, int gun) {
    if (!boss_ || !boss_->vulnerable() || (gun >= 0 && !boss_->gun_working(gun))) {
        return 0.0f;
    }
    Boss& b = *boss_;
    const float in_full = std::clamp(Boss::kStrainRoom - b.strain, 0.0f, damage);
    damage = in_full + (damage - in_full) * Boss::kStrainedShare;
    // A hit can't carry past the next phase threshold, so every phase gets fought, nor past the
    // gun it lands on.
    const float floor = b.phase_floor();
    if (gun >= 0) {
        float& left = b.gun_hp[static_cast<std::size_t>(gun)];
        damage = std::min(damage, left);
        left -= damage;
        b.gun_flash[static_cast<std::size_t>(gun)] = 0.05f;
        b.hp = floor + b.gun_hp[0] + b.gun_hp[1];  // added up afresh, so rounding can't part the two
    } else {
        damage = std::min(damage, b.hp - floor);
        b.hp -= damage;
        b.hit_flash = 0.05f;
    }
    b.strain += std::min(in_full, damage);  // overkill strains nothing
    const auto change = [&](Boss::State state) {
        b.state = state;
        b.state_time = 0.0f;
        b.explosion_timer = 0.0f;
        b.spotlights.clear();
    };
    if (gun >= 0 && !b.gun_working(gun)) {
        explode(b.gun_pos(gun), 110.0f, 24);
        rumble({0.7f, 0.5f, 0.3f});
    }
    if (b.hp <= 0.0f) {
        change(Boss::State::Dying);
        clear_enemy_shots();
        if (mission_ && player_.alive()) {
            // Beating it wins the mission, so nothing may take that back while it burns.
            player_.make_invulnerable(Boss::kDyingSeconds + MissionState::kWonGrace);
        }
    } else if (gun >= 0 ? b.guns_working() == 0 : b.hp <= floor) {
        boss_says(b.phase == 0 ? BossCue::FirstPhase : BossCue::SecondPhase);
        change(Boss::State::Transition);
        clear_enemy_shots();  // a breather between phases
        if (game_over_timer_ <= 0.0f) {
            // Something to go on with: guns while they are low, or repairs.
            add_power_up(loadout_.weapon_level < kSureWeaponLevel ? PowerUpKind::Weapon : PowerUpKind::Heal,
                         {std::clamp(b.pos.x, kWidth * 0.3f, kWidth * 0.7f), kBreatherPickupY});
        }
    } else if (gun >= 0 && !b.gun_working(gun)) {
        boss_says(BossCue::FirstGun);
        change(Boss::State::Reeling);
    }
    return damage;
}

void World::defeat_boss() {
    const Boss b = *boss_;
    const float reward_y = std::min(b.pos.y, kLowestReward);
    boss_.reset();
    boss_beaten_ = true;
    beaten_at_ = ticks_;
    if (!mission_ || game_over_timer_ <= 0.0f) {
        ++bosses_defeated_;  // in a mission already lost, a stray shot's kill doesn't count
    }
    for (auto& e : enemies_) {
        if (e.minion && !e.dead) {
            e.dead = true;  // its escorts go down with it
            explode(e.pos, e.radius() * 3.0f, 8);
        }
    }
    if (game_over_timer_ <= 0.0f) {
        const auto boss_score = static_cast<std::uint64_t>(kBossScore) * static_cast<std::uint64_t>(b.loop + 1);
        score_ += boss_score;
        earn_salvage(static_cast<std::int64_t>(kBossSalvage) * (b.loop + 1));
        earn_xp(static_cast<std::int64_t>(boss_score / 10));
    }
    if (loot_ && game_over_timer_ <= 0.0f) {
        const int mf = stats_.get(PartStat::ItemFind);
        for (int i = 0; i < kBossCrates; ++i) {
            // Every boss guarantees at least one Prototype; the second crate is Tuned or better.
            const Rarity floor = i == 0 ? Rarity::Prototype : Rarity::Tuned;
            add_crate(roll_part(loot_rng_, wave_.threat + 2, kMarkLevels[2], floor, mf),
                      {b.pos.x + (static_cast<float>(i) - 0.5f) * 60.0f, reward_y});
        }
    }
    explode(b.pos, 220.0f, 40);
    rumble({1.0f, 1.0f, 0.8f});
    explode(b.pos + Vec2{-70.0f, 0.0f}, 120.0f, 16);
    explode(b.pos + Vec2{70.0f, 0.0f}, 120.0f, 16);
    clear_enemy_shots();
    // A reward: a weapon level and repairs, and on Super easy one more from the table.
    if (game_over_timer_ <= 0.0f) {
        auto at = [&](float dx, float dy) {
            return Vec2{std::clamp(b.pos.x + dx, PowerUp::kEdgeMargin, kWidth - PowerUp::kEdgeMargin), reward_y + dy};
        };
        add_power_up(PowerUpKind::Weapon, at(-50.0f, 0.0f));
        add_power_up(PowerUpKind::Heal, at(50.0f, 0.0f));
        if (challenge_ == Challenge::SuperEasy) {
            add_power_up(roll_power_up(rng_), at(0.0f, 20.0f));
        }
    }
}

}  // namespace shooter
