#include "game/world.hpp"

#include <algorithm>
#include <optional>
#include <cmath>
#include <numbers>
#include <span>
#include <utility>

#include "game/story.hpp"

namespace shooter {

namespace {

constexpr float kOffscreenMargin = 60.0f;
constexpr float kDroneWeave = 46.0f;   // drones swing this far either side of their lane
constexpr float kWeaverWeave = 110.0f;  // and weavers this far, where there is room
constexpr float kInboundStart = 140.0f;  // what comes from a side starts this far out, so the edge can warn of it
constexpr float kPointBlank = 110.0f;   // drones and extra guns hold fire this close to what they aim at
constexpr float kStrafe = 120.0f;     // fighters and wardens strafe this far either side of their spawn x

constexpr float kLastSeconds = 10.0f;  // of a race: each one is heard
constexpr float kMuzzle = 22.0f;  // the main guns fire from this far ahead of the ship's centre

bool outside_arena(Vec2 p, float margin) {
    return p.x < -margin || p.x > World::kWidth + margin || p.y < -margin || p.y > World::kHeight + margin;
}

}  // namespace

World::World(Hull hull, std::uint64_t seed, int first_wave) : World(hull, seed, first_wave, stock_outfit(hull)) {}

World::World(Hull hull, std::uint64_t seed, int first_wave, const Outfit& outfit, const SkillRanks& skills,
             std::int64_t base_xp)
    : hull_(hull),
      outfit_(outfit),
      skills_(skills),
      stats_(combined_stats(hull, outfit.parts, skills)),
      rng_(seed ^ 0x9e3779b97f4a7c15ULL),
      player_(hull, player_start(), stats_),
      background_(seed),
      loot_rng_(seed ^ 0xc2b2ae3d27d4eb4fULL),
      base_xp_(std::clamp(base_xp, std::int64_t{0}, kMaxPilotXp)),
      level_up_level_(pilot_level(base_xp_)),
      start_wave_(std::max(first_wave, 1)) {
    fit_out();
    start_wave(start_wave_);
}

void World::fit_out() {
    loadout_ = {};
    loadout_.bombs = kStartBombs + stats_.get(PartStat::Bombs);
    loadout_.shield_hits = stats_.get(PartStat::Shield);
    shield_timer_ = 0.0f;
    salvage_carry_ = 0;
    armour_carry_ = 0;
}

std::vector<Part> World::take_found() {
    std::vector<Part> out = std::move(found_);
    found_.clear();
    cargo_room_ -= static_cast<int>(out.size());
    return out;
}

void World::refit(const Outfit& outfit) { refit(outfit, skills_); }

void World::refit(const Outfit& outfit, const SkillRanks& skills) {
    const ShipStats before = stats_;
    outfit_ = outfit;
    skills_ = skills;
    stats_ = combined_stats(hull_, outfit.parts, skills_);
    player_.refit(stats_);
    const auto gained = [&](PartStat s) { return stats_.get(s) - before.get(s); };
    const int layers = gained(PartStat::Shield);
    loadout_.shield_hits =
        std::clamp(loadout_.shield_hits + layers, 0, std::max(kMaxShield, stats_.get(PartStat::Shield)));
    loadout_.bombs = std::clamp(loadout_.bombs + gained(PartStat::Bombs), 0, max_bombs());
    if (layers != 0) {
        shield_timer_ = 0.0f;  // a new emitter starts its recharge afresh
    }
}

float World::lance_charge_seconds() const {
    const int quick = hull_ == Hull::Lance ? skill(StrikerSkill::QuickCharge) : 0;
    return kLanceChargeSeconds * (1.0f - 0.12f * static_cast<float>(quick));
}

int World::max_bombs() const { return kMaxBombs + stats_.get(PartStat::Bombs); }

void World::earn_salvage(std::int64_t amount) {
    earn_salvage_hundredths(amount * 100);
}

void World::earn_salvage_hundredths(std::int64_t amount) {
    // Salvage find adds its percentage; the hundredths carry over so small kills still count.
    const std::int64_t hundredths = salvage_carry_ + amount * (100 + stats_.get(PartStat::SalvageFind)) / 100;
    salvage_carry_ = hundredths % 100;
    add_salvage(salvage_, hundredths / 100);
}

void World::earn_xp(std::int64_t amount) {
    if (amount <= 0 || game_over_timer_ > 0.0f) {
        return;
    }
    const int before = pilot_level(base_xp_ + xp_);
    xp_ = std::min(xp_ + amount, kMaxPilotXp - base_xp_);
    const int after = pilot_level(base_xp_ + xp_);
    if (loot_ && after > before) {
        level_up_level_ = after;
        level_up_timer_ = 2.6f;
        effects_.sound(Sound::LevelUp, player_.position().x);
    }
}

void World::record_block() {
    if (hull_ != Hull::Aegis) {
        return;
    }
    const int r = skill(VanguardSkill::KineticFeedback);
    if (r <= 0) {
        return;
    }
    ++specials_.blocked_shots;
    const int need = 22 - 3 * r;
    if (specials_.blocked_shots >= need) {
        specials_.blocked_shots -= need;
        loadout_.bombs = std::min(loadout_.bombs + 1, max_bombs());
    }
}

void World::spawn_echo_swarm(Vec2 from, int count) {
    if (count <= 0) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        const float spread = count == 1 ? 0.0f : (static_cast<float>(i) / static_cast<float>(count - 1) - 0.5f) * 80.0f;
        Bullet b;
        b.kind = BulletKind::Bolt;
        b.pos = from;
        b.vel = from_angle(player_.facing() + spread * kDegToRad, 520.0f);
        b.radius = 4.0f;
        b.damage = 1.8f * stats_.scale(PartStat::Damage);
        make_homing(b);
        b.charges_special = false;
        b.side = curtain_side(from);
        bullets_.push_back(b);
    }
}

void World::recharge_shield(float dt) {
    const int layers = stats_.get(PartStat::Shield);
    if (layers <= 0 || !player_.alive() || loadout_.shield_hits >= layers) {
        shield_timer_ = 0.0f;
        return;
    }
    if ((shield_timer_ += dt) >= shield_recharge_seconds(stats_)) {
        shield_timer_ = 0.0f;
        ++loadout_.shield_hits;
    }
}

void World::start_run() {
    player_ = Player(hull_, player_start(), stats_);
    player_.respawn(player_start());
    bullets_.clear();
    bullet_births_.clear();
    enemies_.clear();
    births_.clear();
    effects_.clear();
    pickup_flashes_.clear();
    rumble_.reset();
    fire_held_over_ = special_held_over_ = false;
    power_ups_.clear();
    crates_.clear();
    found_.clear();
    found_notices_.clear();
    trader_offers_.clear();
    dock_beacon_.reset();
    trader_pending_ = false;
    trader_after_boss_ = false;
    last_trader_wave_ = -10;
    bosses_defeated_ = 0;
    parts_left_behind_ = 0;
    fit_out();
    specials_ = {};
    prev_input_ = {};
    aim_mark_.reset();
    bomb_flash_ = 0.0f;
    score_ = 0;
    salvage_ = 0;
    xp_ = 0;
    level_up_timer_ = 0.0f;
    level_up_level_ = pilot_level(base_xp_);
    lives_ = kStartLives;
    run_ticks_ = 0;
    beaten_at_.reset();
    respawn_timer_ = 0.0f;
    if (mission_) {
        begin_mission(*mission_->spec);
    } else {
        start_wave(start_wave_);
    }
}

void World::begin_mission(const MissionSpec& spec) {
    prepare_mission(spec);
    start_wave(1);
}

void World::resume_mission(const MissionSpec& spec, const Checkpoint& from) {
    prepare_mission(spec);
    mission_->retried = true;
    mission_->first_act = mission_->act = from.act;
    mission_->act_wave = mission_repeats(spec) ? spec.acts[static_cast<std::size_t>(from.act)].first_wave : 1;
    // As it stood then, but never so far gone that there is no point.
    if (from.station.max_hp > 0) {
        mission_->station = from.station;
        mission_->station.hp = std::max(from.station.hp, from.station.max_hp / 2);
    } else if (from.act > 1) {  // nobody flew the acts before: as if they had gone well
        for (Station::Gun& gun : mission_->station.guns) {
            gun.mended = 1.0f;
        }
    }
    loadout_.weapon_level = std::max(loadout_.weapon_level, from.weapon_level);
    loadout_.bombs = std::min(std::max(loadout_.bombs, from.bombs), max_bombs());  // the ship may have been refitted
    while (player_.thrust_level() < std::min(from.thrust_level, Player::kMaxThrust)) {
        player_.add_thrust_level();
    }
    mission_->lights_left = from.lights_left;
    if (from.act > 0) {
        mission_->show_time = MissionState::kFlybyStart + MissionState::kFlybySeconds;  // he has already been by
    }
    if (spec.kind == MissionKind::Race) {
        mission_->clock = std::max(from.clock, Lane::kLeastClock);
        for (const LanePlan& plan : spec.lane.first(static_cast<std::size_t>(from.act))) {
            mission_->lane.behind += lane_seconds(plan);
        }
    }
    start_wave(spec.acts[static_cast<std::size_t>(from.act)].first_wave);
    if (spec.kind == MissionKind::Catch) {
        // Enough of a start that catching three of every four that are still to come is enough.
        const int least = spec.parcels_needed - mission_->parcels_left() * 3 / 4;
        mission_->caught = mission_->most_caught = std::max(from.caught, least);
        if (checkpoint_) {  // the first act has none
            checkpoint_->caught = mission_->caught;
        }
    }
}

void World::prepare_mission(const MissionSpec& spec) {
    checkpoint_.reset();
    if (spec.place.planet >= 0) {
        background_.set_place(spec.place.planet, spec.place.planet_scale, spec.place.planet_at, spec.place.sky);
    }
    MissionState m;
    m.spec = &spec;
    m.station.hp = m.station.max_hp = spec.station_hp;
    if (spec.gun_seconds > 0.0f) {
        for (const float x : Station::kGunX) {
            Station::Gun gun;
            gun.pos = {kWidth * 0.5f + x, kHeight - Station::kGunY};
            m.station.guns.push_back(gun);
        }
    }
    m.clock = spec.clock;
    mission_ = std::move(m);
}

void World::furnish_act(MissionState& m) {
    const bool taken_up_here = m.rings.empty();
    for (HoldRing& ring : m.rings) {
        if (ring.last_act < m.act && ring.leaving <= 0.0f) {
            ring.leaving = 30.0f;
        }
    }
    for (const RingPlan& plan : m.spec->rings) {
        const bool kept = taken_up_here && plan.act < m.act && plan.last_act >= m.act;  // filled before
        if (plan.act != m.act && !kept) {
            continue;
        }
        HoldRing ring;
        ring.anchor = ring.pos = plan.at;
        ring.need = plan.seconds;
        ring.last_act = plan.last_act;
        ring.towed = plan.towed;
        ring.age = plan.act < m.act || m.act == 0 ? kRingArriveSeconds : 0.0f;  // the first ones are there already
        if (kept) {
            ring.held = ring.need;
            ring.full = ring.sealed = true;
        }
        if (ring.towed) {
            ring.age = 0.0f;
            // In line, on their way in from above.
            m.hauler = Hauler{.pos = {tow_course(0.0f).x, kTowEntryY}, .heading = 180.0f};
            ring.pos = m.hauler->hook() - Vec2{0.0f, HoldRing::kTowRope};
        }
        m.rings.push_back(ring);
    }
    if (m.roll_plan() != nullptr) {
        restock_scow(m);
    }
    if (m.weld_plan() != nullptr) {
        open_yard(m);
    }
    if (m.heat() != nullptr) {
        open_heat(m);
    }
    if (m.chase_plan() != nullptr) {
        open_chase(m);
    }
    if (m.tow_plan() != nullptr) {
        open_tow(m);
    }
    if (m.convoy_plan() != nullptr) {
        open_convoy(m);
    }
    if (m.quiet_plan() != nullptr) {
        open_quiet(m);
    }
    if (m.relay_plan() != nullptr) {
        open_relay(m);
    }
    if (static_cast<std::size_t>(m.act) < m.spec->couriers.size()) {
        const CourierRun& run = m.spec->couriers[static_cast<std::size_t>(m.act)];
        m.launches = 0;
        m.courier_timer = MissionState::kFirstCourier;
        if (run.order > 0) {
            m.hauler = Hauler{.pos = {Hauler::kStart, Hauler::kHeight}, .parcels = run.order};
            m.courier_timer = MissionState::kFirstHunters;
        }
    }
}

void World::next_act() {
    MissionState& m = *mission_;
    if (static_cast<std::size_t>(m.act) + 1 >= m.spec->acts.size()) {
        win_mission();
        return;
    }
    wave_ended(false);
    for (Enemy& e : enemies_) {
        if (e.kind == EnemyKind::Thief) {
            // All the fuel that was needed is there: what a thief has no longer counts, and it leaves.
            e.stolen = 0.0f;
            e.loot = -1;
            e.fleeing = true;
        }
    }
    if (m.spec->kind == MissionKind::Race) {
        m.lane.behind += m.lane.run;
        m.lane.run = m.lane.leg_start = 0.0f;
        m.lane.leg = m.lane.row = 0;
        m.clock = std::min(m.clock + Lane::kActSeconds, Lane::kMostClock);
    }
    ++m.act;
    m.act_wave = wave_.number + 1;
    start_wave(m.act_wave);
}

void World::say(const Speech* line) {
    if (line != nullptr) {
        mission_->radio = line;
        mission_->radio_age = 0.0f;
        mission_->radio_seconds = MissionState::kRadioSeconds;
        mission_->radio_cue = false;
    }
}

void World::update_skill_effects(const PlayerInput& input, float dt) {
    level_up_timer_ = std::max(level_up_timer_ - dt, 0.0f);
    specials_.kill_surge_timer = std::max(specials_.kill_surge_timer - dt, 0.0f);
    specials_.impulse_timer = std::max(specials_.impulse_timer - dt, 0.0f);
    specials_.impulse_cooldown = std::max(specials_.impulse_cooldown - dt, 0.0f);
    specials_.tap_window = std::max(specials_.tap_window - dt, 0.0f);
    specials_.repair_dome_cooldown = std::max(specials_.repair_dome_cooldown - dt, 0.0f);
    specials_.graze_buff_timer = std::max(specials_.graze_buff_timer - dt, 0.0f);

    // Striker Impulse Tap: double-tapping a cardinal direction triggers a short impulse burst.
    if (hull_ == Hull::Lance && player_.alive() && game_over_timer_ <= 0.0f && skill(StrikerSkill::ImpulseTap) > 0) {
        int tx = 0;
        int ty = 0;
        if (input.left_pressed) { tx = -1; }
        else if (input.right_pressed) { tx = 1; }
        if (input.up_pressed) { ty = -1; }
        else if (input.down_pressed) { ty = 1; }
        if (tx == 0 && ty == 0) {  // a flick of the analog stick counts as a tap
            tx = static_cast<int>(input.flick.x);
            ty = static_cast<int>(input.flick.y);
        }
        if (tx != 0 || ty != 0) {
            if (specials_.tap_window > 0.0f && tx == specials_.tap_dir_x && ty == specials_.tap_dir_y &&
                specials_.impulse_cooldown <= 0.0f) {
                specials_.impulse_timer = 0.22f;
                specials_.impulse_cooldown = 1.5f;
                specials_.tap_window = 0.0f;
            } else {
                specials_.tap_dir_x = tx;
                specials_.tap_dir_y = ty;
                specials_.tap_window = 0.28f;
            }
        }
    }

    // Phantom Phase Mines: detonate after their brief fuse for area damage.
    for (auto& mine : specials_.phase_mines) {
        mine.timer -= dt;
        if (mine.timer <= 0.0f) {
            explode(mine.pos, mine.radius * 1.4f, 14, Blast::Plasma);
            for (auto& e : enemies_) {
                if (!e.dead && e.targetable() && circles_overlap(mine.pos, mine.radius, e.pos, e.radius())) {
                    damage_enemy(e, mine.damage);
                }
            }
            strike_props([&](Vec2 at, float r) { return circles_overlap(mine.pos, mine.radius, at, r); }, mine.damage, mine.pos);
            if (boss_ && boss_->targetable() && boss_touches(mine.pos, mine.radius)) {
                hit_boss(mine.pos, mine.radius, mine.damage);
            }
        }
    }
    std::erase_if(specials_.phase_mines, [](const PhaseMine& m) { return m.timer <= 0.0f; });

    // Phantom Holo Decoy: draws enemy aimed shots while active, then unleashes Echo Swarm on expiry.
    if (specials_.decoy) {
        specials_.decoy->timer += dt;
        if (specials_.decoy->timer >= specials_.decoy->duration) {
            const Vec2 pos = specials_.decoy->pos;
            specials_.decoy.reset();
            if (hull_ == Hull::Wisp && !ending()) {
                if (const int swarm = skill(PhantomSkill::EchoSwarm); swarm > 0) {
                    spawn_echo_swarm(pos, 2 + swarm);
                }
            }
        }
    }
}

void World::tick(const PlayerInput& raw_input) {
    const PlayerInput given = unheld(raw_input);
    const PlayerInput input = mission_won() ? PlayerInput{} : given;  // the ship flies off by itself
    const auto dt = static_cast<float>(kTickSeconds);
    ++ticks_;
    background_.update(dt);
    if (mission_ && (mission_->tow_plan() != nullptr || mission_->quiet_plan() != nullptr)) {
        background_.asteroids().clear();  // a rock out here is one to keep clear of, so none is only for show
    }

    if (run_finished_) {
        update_effects(dt);
        return;  // waiting for the game to leave this run
    }
    update_skill_effects(input, dt);
    if (game_over_timer_ > 0.0f) {
        game_over_timer_ -= dt;
        if (game_over_timer_ <= 0.0f) {
            game_over_timer_ = 0.0f;
            if (auto_restart_) {
                start_run();
            } else {
                run_finished_ = true;
                effects_.stop_sound(Sound::LancerAim);  // it will never fire
                return;  // nothing more happens in a finished run
            }
        } else if (player_.alive()) {
            player_.update({}, dt, play_bounds());  // a mission can be lost with the ship intact: it coasts
        }
    } else {
        ++run_ticks_;
        // Respawn first, so the respawn tick also handles this tick's input.
        if (!player_.alive() && (respawn_timer_ -= dt) <= 0.0f) {
            player_.respawn(player_start());
            loadout_.shield_hits = std::max(loadout_.shield_hits, stats_.get(PartStat::Shield));  // the emitter's layers
        }
        if (player_.alive() && mission_won()) {
            fly_home(*mission_, dt);
        } else if (player_.alive()) {
            float speed_scale = 1.0f;
            if (hull_ == Hull::Lance) {
                if (specials_.kill_surge_timer > 0.0f) {
                    speed_scale += 0.06f * static_cast<float>(skill(StrikerSkill::KillSurge));
                }
                if (specials_.impulse_timer > 0.0f) {
                    speed_scale += 0.40f + 0.18f * static_cast<float>(skill(StrikerSkill::ImpulseTap));
                }
            }
            if (mission_ && mission_->yard.carried) {
                speed_scale *= Yard::kLoaded;
            }
            if (mission_ && mission_->tow.hooked) {
                speed_scale *= hull_ == Hull::Aegis ? 1.0f : Tow::kLoaded;  // which is heavy enough not to notice him
            }
            const bool quietly = steer_quietly(input, dt);  // and without a shot
            if (!quietly) {
                player_.update(input, dt, play_bounds(), speed_scale);
            }
            loadout_.rapid_timer = std::max(loadout_.rapid_timer - dt, 0.0f);
            float fire_rate_scale = stats_.scale(PartStat::FireRate);
            if (hull_ == Hull::Wisp && specials_.graze_buff_timer > 0.0f) {
                fire_rate_scale *= 1.0f + 0.08f * static_cast<float>(skill(PhantomSkill::EdgeAdrenaline));
            }
            const float cooldown = primary_weapon(hull_).cooldown *
                                   (loadout_.rapid_timer > 0.0f ? kRapidCooldownScale : 1.0f) / (fire_rate_scale * fire_tempo());
            if (!quietly && player_.tick_weapon(input.fire || input.fire_pressed, cooldown, dt)) {
                fire_primary();
            }
            recharge_shield(dt);
            if (!quietly) {
                fire_missiles(dt);
                update_specials(input, dt);
            }
            if (!quietly && (input.bomb_pressed || (input.bomb && !prev_input_.bomb))) {
                use_bomb();
            }
        }
    }
    prev_input_ = given.without_edges();
    if (input.aim_at) {
        aim_mark_ = input.aim_at;  // the mouse's own cursor is hidden, so this shows even between ships
    } else if (player_.alive() && player_.aiming()) {
        // Always on the line of fire: near an edge it comes closer instead of sliding along it.
        const Vec2 ahead = player_.forward();
        const float room = distance_to_edge(player_.position(), ahead, field()) - kStickAimMargin;
        aim_mark_ = player_.position() + ahead * std::clamp(room, 0.0f, kStickAimDistance);
    } else {
        aim_mark_.reset();
    }

    // Special timers run down even while the ship is dead, so effects finish cleanly.
    specials_.beam_timer = std::max(specials_.beam_timer - dt, 0.0f);
    const float prev_dome = specials_.dome_timer;
    specials_.dome_timer = std::max(specials_.dome_timer - dt, 0.0f);
    if (prev_dome > 0.0f && specials_.dome_timer <= 0.0f && hull_ == Hull::Aegis && player_.alive() && !ending()) {
        if (const int nova = skill(VanguardSkill::AegisNova); nova > 0) {
            const int count = 4 + 2 * nova;
            for (int i = 0; i < count; ++i) {
                const float angle = (2.0f * std::numbers::pi_v<float> * static_cast<float>(i)) / static_cast<float>(count);
                Bullet b;
                b.kind = BulletKind::Flak;
                b.pos = player_.position();
                b.vel = {std::sin(angle) * 340.0f, -std::cos(angle) * 340.0f};
                b.radius = 5.0f;
                b.damage = 2.5f * stats_.scale(PartStat::Damage);
                b.charges_special = false;
                bullets_.push_back(b);
            }
        }
    }
    const int firing_echoes = hull_ == Hull::Wisp && !ending() ? skill(PhantomSkill::FiringEchoes) : 0;
    for (auto& a : specials_.afterimages) {
        a.age += dt;
        if (firing_echoes > 0 && !a.fired_second && a.age >= Afterimage::kLifetime * 0.4f) {
            a.fired_second = true;
            Bullet b;
            b.kind = BulletKind::Bolt;
            b.pos = a.pos + player_.forward() * 14.0f;
            b.vel = player_.forward() * 520.0f;
            b.radius = 4.0f;
            b.damage = 1.5f * (1.0f + 0.15f * static_cast<float>(firing_echoes)) * stats_.scale(PartStat::Damage);
            make_homing(b);
            b.charges_special = false;
            b.side = curtain_side(a.pos);
            bullets_.push_back(b);
        }
    }
    std::erase_if(specials_.afterimages, [](const Afterimage& a) { return a.age >= Afterimage::kLifetime; });
    bomb_flash_ = std::max(bomb_flash_ - dt, 0.0f);

    update_bullets(dt);
    update_enemies(dt);
    update_boss(dt);
    if (mission_) {
        shelter_with_bear(*mission_, dt);
    }
    resolve_collisions();
    update_power_ups(dt);
    update_crates(dt);
    update_dock_beacon(dt);
    update_mission(dt, given.fire_pressed || given.special_pressed || given.bomb_pressed || given.start_pressed || given.back_pressed);
    update_effects(dt);

    // Enemies made this tick (mines, a splitter's darts) join before the waves look at who is
    // left, so a wave can't end, or its breather start, with them still to come.
    std::erase_if(bullets_, [](const Bullet& b) { return b.dead; });
    std::erase_if(enemies_, [](const Enemy& e) { return e.dead; });
    enemies_.insert(enemies_.end(), births_.begin(), births_.end());
    births_.clear();
    if (spawning_ && game_over_timer_ <= 0.0f && !mission_won()) {
        update_waves(dt);
    }
    background_.remove_destroyed_asteroids();
    listen();
}

void World::listen() {
    const Heard before = std::exchange(heard_, {});
    const float x = player_.position().x;
    heard_.charging = specials_.lance_hold > 0.0f;
    if (heard_.charging && !before.charging) {
        effects_.sound(Sound::Charge, x, 1.0f, kLanceChargeSeconds / lance_charge_seconds());  // as long as it takes
    } else if (before.charging && !heard_.charging) {
        effects_.stop_sound(Sound::Charge);
    }
    for (const Enemy& e : enemies_) {
        const bool aims = e.lance == Enemy::Lance::Aiming;
        heard_.lancer_aims = heard_.lancer_aims || aims;
        if (aims && e.fire_timer == kLancerAimSeconds) {  // since this tick
            effects_.sound(Sound::LancerAim, e.pos.x);
        }
    }
    if (before.lancer_aims && !heard_.lancer_aims) {
        effects_.stop_sound(Sound::LancerAim);  // it fires, or was shot down first
    }
    for (const Enemy& e : enemies_) {
        if (e.inbound && e.age <= 0.0f) {  // just announced at the edge it will come in at
            effects_.sound(Sound::Alert, std::clamp(e.pos.x, 0.0f, kWidth), 0.7f);
        }
    }
    if (!mission_) {
        return;
    }
    const MissionState& m = *mission_;
    heard_.radio = m.radio;
    heard_.radio_age = m.radio_age;
    if (m.radio != nullptr && (m.radio != before.radio || m.radio_age < before.radio_age)) {
        effects_.sound(Sound::Radio, kWidth * 0.5f);
    }
    heard_.clock = m.clock;
    if (m.spec->kind == MissionKind::Race && !ending() && m.clock < kLastSeconds && std::ceil(m.clock) < std::ceil(before.clock)) {
        effects_.sound(Sound::Tick, kWidth * 0.5f);
    }
}

// ---------------------------------------------------------------- player weapon

void World::fire_primary() {
    const PrimaryWeapon& w = primary_weapon(hull_);
    int crit_chance = stats_.get(PartStat::CritChance);
    if (hull_ == Hull::Wisp && specials_.graze_buff_timer > 0.0f) {
        crit_chance = std::min(crit_chance + 6 * skill(PhantomSkill::RazorEdge), 100);
    }
    const float crit_mult = 1.5f + static_cast<float>(stats_.get(PartStat::CritDamage)) / 100.0f;
    float dmg_scale = stats_.scale(PartStat::Damage);
    if (hull_ == Hull::Lance) {
        if (const int apex = skill(StrikerSkill::ApexVelocity); apex > 0) {
            if (specials_.kill_surge_timer > 0.0f || specials_.impulse_timer > 0.0f ||
                player_.velocity().length() >= player_.max_speed() * 0.7f) {
                dmg_scale *= 1.0f + 0.06f * static_cast<float>(apex);
            }
        }
    }
    // Offsets and angles are the ship's own, for a ship pointing up; the aim turns them.
    auto emit = [&](Vec2 offset, float angle_deg, float base_damage, BulletKind kind = BulletKind::Laser,
                    float speed = 0.0f, float radius = 0.0f, bool homing = false) {
        Bullet b;
        b.kind = kind;
        b.pos = player_.mount(offset);
        b.vel = from_angle(player_.facing() + angle_deg * kDegToRad, speed > 0.0f ? speed : w.speed);
        b.radius = radius > 0.0f ? radius : w.radius;
        b.damage = base_damage * dmg_scale;
        if (crit_chance > 0 && rng_.unit() * 100.0f < static_cast<float>(crit_chance)) {
            b.crit = true;
            b.damage *= crit_mult;
        }
        if (homing) {
            make_homing(b);
        }
        b.side = curtain_side(player_.position());  // not the nose, which gets through first
        bullets_.push_back(b);
        effects_.player_fires(kind, offset, angle_deg * kDegToRad);
    };
    for (const Muzzle& m : primary_volley(hull_, loadout_.weapon_level)) {
        emit({m.offset_x, -kMuzzle}, m.angle_deg, w.damage, w.kind, w.speed, w.radius, w.homing);
    }
    effects_.sound(gun_sound(w.kind), player_.position().x);
    // Striker Triple Laser (rank 5): adds a third central laser barrel.
    if (hull_ == Hull::Lance && skill(StrikerSkill::TripleLaser) >= kMaxSkillRank) {
        emit({0.0f, -kMuzzle - 4.0f}, 0.0f, w.damage, w.kind, w.speed, w.radius, w.homing);
    }
    // Vanguard Side Cannons + Full Salvo: angled broadside flak every (6 - rank) volleys.
    if (hull_ == Hull::Aegis) {
        if (const int side_rank = skill(VanguardSkill::SideCannons); side_rank > 0) {
            ++specials_.volley_count;
            if (specials_.volley_count >= 6 - side_rank) {
                specials_.volley_count = 0;
                const int salvo = skill(VanguardSkill::FullSalvo);
                const float side_dmg = w.damage * 0.75f * (1.0f + 0.25f * static_cast<float>(salvo));
                for (const float s : {-1.0f, 1.0f}) {
                    emit({s * 22.0f, -6.0f}, s * 48.0f, side_dmg, BulletKind::Flak,
                         w.speed * 0.9f, 4.5f, false);
                    if (salvo > 0) {
                        emit({s * 22.0f, 2.0f}, s * 68.0f, side_dmg, BulletKind::Flak,
                             w.speed * 0.9f, 4.5f, false);
                    }
                }
            }
        }
    }
}

void World::make_homing(Bullet& b) const {
    b.homing = true;
    b.ahead = player_.forward();
    b.seek_cos = player_.aiming() ? kAimedSeekCos : 0.0f;
}

std::optional<Vec2> World::nearest_target(const Bullet& shot) const {
    std::optional<Vec2> best;
    float best_d2 = 0.0f;
    auto consider = [&](Vec2 p) {
        const Vec2 d = p - shot.pos;
        if (d.x * shot.ahead.x + d.y * shot.ahead.y < shot.seek_cos * d.length()) {
            return;  // only seek visible targets ahead of the bolt
        }
        const float d2 = d.x * d.x + d.y * d.y;
        if (!best || d2 < best_d2) {
            best = p;
            best_d2 = d2;
        }
    };
    for (const auto& e : enemies_) {
        if (!e.dead && e.targetable()) {
            consider(e.pos);
        }
    }
    if (mission_) {
        for (const Target& t : mission_->targets) {
            if (t.on_screen()) {
                consider(t.pos);
            }
        }
        for (const ShowLight& light : mission_->lights) {
            if (light.there()) {
                consider(light.pos);
            }
        }
        for (const LaneThing& t : mission_->lane.things) {
            if (t.counts() && !t.gone && t.open() && t.pos.y > 0.0f && t.pos.y < kHeight) {
                consider(t.pos);
            }
        }
    }
    for (const Vec2 mark : relay_marks()) {
        consider(mark);
    }
    for (const Vec2 mark : toll_marks()) {
        consider(mark);
    }
    if (boss_ && boss_->vulnerable() && boss_->targetable()) {  // don't waste shots on its armour
        if (!boss_->armoured()) {
            consider(boss_->pos + Boss::kEyeOffset);
        }
        for (int i = 0; i < Boss::kGuns; ++i) {
            if (boss_->gun_working(i)) {
                consider(boss_->gun_pos(i));
            }
        }
    }
    return best;
}

void World::update_bullets(float dt) {
    burst_shells(dt);
    for (auto& b : bullets_) {
        b.age += dt;
        if (b.homing) {
            const float kTurnRate = b.kind == BulletKind::Missile ? 4.5f : 7.0f;  // rad/s
            if (const auto target = nearest_target(b)) {
                const float speed = b.vel.length();
                const Vec2 to = *target - b.pos;
                if (to.x * to.x + to.y * to.y > 1.0f) {  // on top of the target: keep course
                    b.vel = from_angle(turn_towards(heading_of(b.vel), heading_of(to), kTurnRate * dt), speed);
                }
            }
        }
        if (b.homing && b.kind == BulletKind::Bolt &&
            std::floor(b.age / Bullet::kWakeSeconds) != std::floor((b.age - dt) / Bullet::kWakeSeconds)) {
            std::shift_right(b.wake.begin(), b.wake.end(), 1);
            b.wake.front() = b.pos;
            b.wake_points = std::min(b.wake_points + 1, static_cast<int>(b.wake.size()));
        }
        b.pos += b.vel * dt;
        if (b.kind == BulletKind::Missile) {
            effects_.missile_smoke(b, dt);
        }
        if (outside_arena(b.pos, 20.0f) || b.age > Bullet::kMaxLifetime) {
            b.dead = true;
        }
    }
}

// ---------------------------------------------------------------- enemies

Enemy World::make_enemy(EnemyKind kind, Vec2 pos, std::optional<float> weave_phase) {
    Enemy e;
    e.kind = kind;
    e.serial = ++enemies_made_;
    e.pos = pos;
    e.hp = e.spec().hp * wave_.difficulty.enemy_hp;
    e.fire_scale = wave_.difficulty.fire_interval;
    e.shot_speed = wave_.difficulty.shot_speed;
    e.anchor_x = pos.x;
    e.anchor_y = pos.y;
    e.swing = kDroneWeave;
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
            e.target_y = rng_.range(130.0f, 280.0f);  // below the HUD
            e.fire_timer = rng_.range(0.8f, 1.6f) * e.fire_scale;
            break;
        case EnemyKind::Tank:
            e.vel = {0.0f, 32.0f};
            e.fire_timer = 2.0f * e.fire_scale;
            break;
        case EnemyKind::Splitter:
            e.vel = {0.0f, 45.0f};
            break;
        case EnemyKind::Sower:
            // Crosses towards the far side from whichever side it starts on.
            e.vel = {pos.x < kWidth * 0.5f ? 75.0f : -75.0f, 0.0f};
            e.fire_timer = 0.6f * e.fire_scale;  // first mine soon after it comes on screen
            break;
        case EnemyKind::Mine:
            e.vel = {0.0f, 30.0f};
            e.hp = e.spec().hp;  // one hit always defuses it, at any wave
            break;
        case EnemyKind::Warden:
            e.vel = {0.0f, 70.0f};
            e.target_y = rng_.range(150.0f, 240.0f);
            e.shield = kWardenShieldPoints * wave_.difficulty.enemy_hp;
            e.fire_timer = 2.0f * e.fire_scale;
            break;
        case EnemyKind::Lancer:
            e.vel = {0.0f, 120.0f};
            e.target_y = rng_.range(120.0f, 190.0f);
            e.fire_timer = kLancerTrackSeconds * e.fire_scale;
            break;
        case EnemyKind::Raider:
        case EnemyKind::Thief:
            e.vel = {0.0f, kRaiderSpeed};
            e.facing = pos.x < kWidth * 0.5f ? 0.5f * std::numbers::pi_v<float> : 1.5f * std::numbers::pi_v<float>;
            e.inbound = pos.x < 0.0f || pos.x > kWidth;
            e.fire_timer = kRaiderCutSeconds;
            break;
        case EnemyKind::Breaker:
            e.vel = {0.0f, 55.0f};
            e.target_y = kBreakerLine;
            e.fire_timer = kBreakerFireSeconds;
            break;
        case EnemyKind::Captain:
            e.vel = {0.0f, 95.0f};
            e.target_y = kCaptainLine;
            e.fire_timer = kCaptainFireSeconds;
            break;
        case EnemyKind::Riveter:
            e.vel = {0.0f, kRiveterSpeed};
            e.fire_timer = rng_.range(0.25f, 0.6f) * kRiveterPatchSeconds * e.fire_scale;
            break;
        case EnemyKind::Sentry:
            e.vel = {0.0f, 95.0f};
            e.target_y = kSentryLine;
            e.fire_timer = kSentryFireSeconds * e.fire_scale;
            break;
    }
    e.max_hp = e.hp;
    e.max_shield = e.shield;
    return e;
}

void World::fit_variant(Enemy& e, EnemyVariant variant) {
    const VariantSpec* v = variant_spec(variant);
    if (v == nullptr || v->kind != e.kind) {
        return;
    }
    e.variant = variant;
    e.hp *= v->hp;
    e.max_hp *= v->hp;
    switch (variant) {
        case EnemyVariant::Gunner:
            e.fire_timer = rng_.range(0.5f, 2.2f) * e.fire_scale;  // so a group doesn't fire as one
            break;
        case EnemyVariant::Weaver:
            // As wide as the lane leaves room for, so none of the swing is lost against the edge.
            e.swing = std::clamp(std::min(e.anchor_x, kWidth - e.anchor_x) - 20.0f, kDroneWeave, kWeaverWeave);
            e.vel.y *= 1.3f;
            break;
        case EnemyVariant::Returner:
            e.passes = 1;
            break;
        case EnemyVariant::Flanker:
            if (e.vel.x == 0.0f) {  // one that didn't come in from a side heads for the nearer one
                e.vel = {e.anchor_x < kWidth * 0.5f ? -140.0f : 140.0f, 0.0f};
            }
            break;
        default:
            break;  // the rest differ in how they fight: see update_enemies and enemy_fire
    }
}

void World::make_elite(Enemy& e) {
    e.elite = true;
    e.max_hp = e.max_hp * kEliteHp + kEliteHpBonus * wave_.difficulty.enemy_hp;
    e.hp = e.max_hp;
    e.shield *= 2.0f;
    e.max_shield *= 2.0f;
    e.gun_timer = rng_.range(1.0f, 2.0f) * e.fire_scale;
    if (e.kind != EnemyKind::Lancer) {  // a pair of lancers keeps taking turns
        e.fire_scale *= kEliteFire;
    }
    if (e.kind == EnemyKind::Drone && e.vel.x == 0.0f) {
        e.vel.y *= 0.7f;  // time to deal with it
    } else if (e.kind == EnemyKind::Dart) {
        e.passes = std::max(e.passes, 3);
    }
}

void World::spawn_enemy(EnemyKind kind, Vec2 pos, std::optional<float> weave_phase) {
    enemies_.push_back(make_enemy(kind, pos, weave_phase));
}

bool World::shield_covers(const Enemy& warden, Vec2 pos) {
    if (warden.kind != EnemyKind::Warden || warden.dead || warden.shield <= 0.0f || !warden.targetable()) {
        return false;
    }
    const Vec2 d = pos - warden.pos;
    const float dist = d.length();
    if (dist > kWardenShieldRadius || dist <= 0.0f) {
        return false;
    }
    // Inside the arc in front of it: within the half angle of the way it faces.
    static const float kCos = std::cos(kWardenShieldHalfAngleDeg * kDegToRad);
    const Vec2 ahead = warden.forward();
    return (d.x * ahead.x + d.y * ahead.y) / dist >= kCos;
}

bool World::player_hittable() const {
    return player_.alive() && !player_.invulnerable() && game_over_timer_ <= 0.0f && !relay_out() && !hale_stopped();
}

float World::random_weave_phase() {
    // 0 or pi: sin(phase) == 0, so the weave stays centred on the spawn x (within the
    // +-amplitude the spawn ranges allow for) while the first swing goes left or right at random.
    return rng_.unit() < 0.5f ? 0.0f : std::numbers::pi_v<float>;
}

std::optional<Vec2> World::enemy_target(std::optional<Vec2> from) const {
    if (specials_.decoy) {
        return specials_.decoy->pos;
    }
    if (relay_out()) {
        return from ? stray_target(*from) : std::nullopt;  // each other, and never the ship
    }
    if (const Wingman* bear = from && mission_ ? mission_->escorted() : nullptr;
        bear != nullptr && bear->pos.y < kHeight &&
        (!player_.alive() || (bear->pos - *from).length() < (player_.position() - *from).length())) {
        return bear->pos;
    }
    if (const Tow* tow = from ? towed() : nullptr;
        tow != nullptr && (!player_.alive() || (tow->pos - *from).length() < (player_.position() - *from).length())) {
        return tow->pos;
    }
    if (const auto freighter = from ? freighter_target(*from) : std::nullopt) {
        return freighter;
    }
    if (const auto wren = from ? welder_target(*from) : std::nullopt) {
        return wren;
    }
    if (const auto recorder = from ? recorder_target(*from) : std::nullopt) {
        return recorder;
    }
    return player_.alive() ? std::optional(player_.position()) : std::nullopt;
}

void World::enemy_fire(Enemy& e) {
    const auto target = enemy_target(e.pos);
    const Vec2 aim = target ? aim_direction(e.pos, *target) : Vec2{0.0f, 1.0f};
    if (e.kind == EnemyKind::Fighter || e.kind == EnemyKind::Warden) {
        Bullet b;
        b.kind = BulletKind::EnemyOrb;
        b.pos = e.pos + e.forward() * 18.0f;
        b.vel = aim * (210.0f * e.shot_speed);
        b.radius = 5.0f;
        bullets_.push_back(b);
        effects_.enemy_fires(b.kind, b.pos);
    } else if (e.kind == EnemyKind::Drone) {
        fire_orb(e.pos + e.forward() * 14.0f, aim * (170.0f * e.shot_speed), false);
    } else if (e.kind == EnemyKind::Tank && e.variant == EnemyVariant::Siege && e.volley++ % 2 == 1) {
        fire_ring(e.pos, kSiegeShells, rng_.range(0.0f, 0.5f), 115.0f * e.shot_speed, true);
    } else if (e.kind == EnemyKind::Tank) {
        const float base = std::atan2(aim.x, -aim.y);
        for (int i = -2; i <= 2; ++i) {
            Bullet b;
            b.kind = BulletKind::EnemyOrbBig;
            b.pos = e.pos + Vec2{0.0f, 26.0f};
            b.vel = from_angle(base + static_cast<float>(i) * 14.0f * kDegToRad, 150.0f * e.shot_speed);
            b.radius = 7.0f;
            bullets_.push_back(b);
            effects_.enemy_fires(b.kind, b.pos);
        }
    } else if (e.kind == EnemyKind::Breaker) {
        if (e.volley++ % 2 == 0) {  // three heavy shells for the station, then a fan for the ship
            const Vec2 kitchen{kWidth * 0.5f, kHeight - Station::kHeight};
            for (const float side : {-30.0f, 0.0f, 30.0f}) {
                const Vec2 muzzle = e.pos + Vec2{side, 34.0f};
                fire_orb(muzzle, aim_direction(muzzle, kitchen + Vec2{side * 3.0f, 0.0f}) * (165.0f * e.shot_speed), true);
            }
        } else {
            fire_fan(e.pos + Vec2{0.0f, 34.0f}, 3, 16.0f, 200.0f * e.shot_speed, false);
        }
    }
}

void World::update_guns(Enemy& e, float dt) {
    if (e.pos.y <= 0.0f || e.pos.y >= kHeight || e.pos.x <= 0.0f || e.pos.x >= kWidth ||
        (e.age >= kClearTimeout && !e.stays())) {
        return;
    }
    const auto target = enemy_target(e.pos);
    const bool room = !target || (*target - e.pos).length() > kPointBlank;
    if (e.elite && (e.gun_timer -= dt) <= 0.0f && room) {
        fire_fan(e.pos + e.forward() * e.radius(), 3, 16.0f, 180.0f * e.shot_speed, false);
        e.gun_timer = kEliteFireSeconds * e.fire_scale;
    }
    float interval = 0.0f;  // between shots, before the wave's fire scale
    switch (e.kind) {
        case EnemyKind::Fighter: interval = e.variant == EnemyVariant::Flanker ? kFlankerFireSeconds : 1.6f; break;
        case EnemyKind::Tank: interval = 2.4f; break;
        case EnemyKind::Breaker: interval = kBreakerFireSeconds; break;
        case EnemyKind::Warden: interval = kWardenFireSeconds; break;
        case EnemyKind::Drone:
            if (e.variant != EnemyVariant::Gunner || !room) {
                return;
            }
            interval = kGunnerFireSeconds;
            break;
        default: return;  // their timer is for something else
    }
    if ((e.fire_timer -= dt) > 0.0f) {
        return;
    }
    enemy_fire(e);
    e.fire_timer = interval * e.fire_scale;
    if (e.variant == EnemyVariant::Burst) {
        e.volley = e.volley > 0 ? e.volley - 1 : kBurstShots - 1;
        e.fire_timer = e.volley > 0 ? kBurstGapSeconds : kBurstFireSeconds * e.fire_scale;
    }
}

void World::update_dart(Enemy& e, float dt) {
    // The dive countdown only runs once the dart is visible, or its warning is, so it never dives
    // in unseen.
    if (e.fire_timer > 0.0f && (e.pos.y > 0.0f || e.inbound) && (e.fire_timer -= dt) <= 0.0f) {
        const Vec2 target = enemy_target(e.pos).value_or(e.rising ? Vec2{kWidth * 0.5f, kHeight * 0.5f} : Vec2{e.pos.x, kHeight});
        e.vel = aim_direction(e.pos, target) * 290.0f;
        if (!e.rising && e.vel.y < 80.0f) {
            e.vel.y = 80.0f;  // from above it always keeps diving downward
        }
    }
    e.pos += e.vel * dt;
    if (e.fire_timer > 0.0f && !e.inbound) {
        // One thrown from a splitter by the side waits on the screen for its dive.
        e.pos.x = std::clamp(e.pos.x, e.radius(), kWidth - e.radius());
    }
    if (e.vel.length() > 100.0f) {
        e.facing = turn_towards(e.facing, heading_of(e.vel), 9.0f * dt);
    }
    constexpr float kOut = 30.0f;  // this far off the screen it turns round, or is gone
    const bool below = e.pos.y > kHeight + kOut;
    const bool beside = (e.pos.x < -kOut && e.vel.x < 0.0f) || (e.pos.x > kWidth + kOut && e.vel.x > 0.0f);
    const bool above = e.pos.y < -kOut && e.vel.y < 0.0f;
    if (e.passes <= 0 || !(below || beside || above)) {
        return;
    }
    --e.passes;
    if (above) {
        e.rising = false;
        e.pos = {std::clamp(e.pos.x, 40.0f, kWidth - 40.0f), -kOut};
        e.vel = {0.0f, 60.0f};
        e.facing = Enemy::kDown;
        e.fire_timer = 0.6f;
        return;
    }
    e.rising = e.inbound = true;
    e.vel = {};
    e.fire_timer = kAmbushWarnSeconds;
    if (below && !(mission_ && mission_->spec->kind == MissionKind::Defend)) {
        e.pos = {std::clamp(e.pos.x, 40.0f, kWidth - 40.0f), kHeight + kOut};
        e.facing = 0.0f;
    } else {  // from the side, which also keeps it off a station along the bottom
        const bool left = e.pos.x < kWidth * 0.5f;
        e.pos = {left ? -kOut : kWidth + kOut, std::clamp(e.pos.y, 200.0f, kHeight - 170.0f)};
        e.facing = heading_of({left ? 1.0f : -1.0f, 0.0f});
    }
    effects_.sound(Sound::Alert, std::clamp(e.pos.x, 0.0f, kWidth), 0.7f);
}

void World::update_fighter(Enemy& e, float dt) {
    if (e.variant == EnemyVariant::Flanker) {
        const bool left = e.anchor_x < kWidth * 0.5f;
        if (e.age >= kFlankerStaySeconds) {
            e.vel.x = left ? -170.0f : 170.0f;  // leaves the way it came
            e.pos.x += e.vel.x * dt;
            e.facing = turn_towards(e.facing, heading_of(e.vel), 4.0f * dt);
            return;
        }
        const Vec2 target = enemy_target(e.pos).value_or(Vec2{kWidth * 0.5f, e.pos.y});
        const float hold_x = left ? kFlankerInset : kWidth - kFlankerInset;
        const float hold_y = std::clamp(target.y, 180.0f, kHeight - 170.0f);
        e.pos.x += std::clamp(hold_x - e.pos.x, -std::abs(e.vel.x) * dt, std::abs(e.vel.x) * dt);
        e.pos.y += std::clamp(hold_y - e.pos.y, -60.0f * dt, 60.0f * dt);
        e.facing = turn_towards(e.facing, heading_of(aim_direction(e.pos, target)), 3.0f * dt);
        return;
    }
    if (e.age < 9.0f) {
        // Drop in to the patrol line, then strafe side to side.
        if (e.pos.y < e.target_y) {
            e.pos.y = std::min(e.pos.y + e.vel.y * dt, e.target_y);
        }
        e.pos.x = std::clamp(e.anchor_x + (std::sin(e.age * 0.9f + e.phase) - std::sin(e.phase)) * kStrafe, 30.0f,
                             kWidth - 30.0f);
    } else {
        e.pos.y += 170.0f * dt;  // leave downward
    }
}

void World::update_raider(Enemy& e, float dt) {
    if (e.inbound && e.age < kRaiderWarnSeconds) {
        return;
    }
    if (mission_ && mission_->spec->kind == MissionKind::Catch) {
        hunt_courier(e, dt);
        return;
    }
    if (mission_ && mission_->weld_plan() != nullptr) {
        cut_line(e, dt);
        return;
    }
    if (mission_ && mission_->tow_plan() != nullptr) {
        saw_line(e, dt);
        return;
    }
    if (mission_ && mission_->convoy_plan() != nullptr) {
        board_freighter(e, dt);
        return;
    }
    // Whoever is being mended is what it comes for, and after that the nearest gun that works.
    Station::Gun* gun = nullptr;
    if (mission_ && mission_->outcome == MissionState::Outcome::Flying) {
        for (Station::Gun& g : mission_->station.guns) {
            if (!g.on()) {
                gun = &g;
                break;
            }
            if (gun == nullptr || std::abs(g.pos.x - e.pos.x) < std::abs(gun->pos.x - e.pos.x)) {
                gun = &g;
            }
        }
    }
    e.cutting = false;
    if (gun == nullptr) {
        e.pos.y += kRaiderSpeed * dt;  // nothing here for it: it leaves downward
        return;
    }
    // One of a pair to each side of the gun, so both can be seen and shot at.
    const Vec2 post = gun->pos + Vec2{e.phase < 0.0f ? -24.0f : 24.0f, -kRaiderHeight};
    const Vec2 way = post - e.pos;
    const float step = kRaiderSpeed * dt;
    e.pos = way.length() <= step ? post : e.pos + way.normalized() * step;
    e.facing = turn_towards(e.facing, heading_of(aim_direction(e.pos, gun->pos)), 4.0f * dt);
    if (way.length() > 6.0f) {
        return;
    }
    e.cutting = gun->held = true;
    e.grip = gun->pos;
    if ((e.fire_timer -= dt) <= 0.0f) {
        e.fire_timer = kRaiderCutSeconds;
        hurt_station(mission_->station, 1);
        if (!gun->on()) {
            gun->mended = std::max(gun->mended - kRaiderSetback, 0.0f);
        }
        effects_.spark({gun->pos, {rng_.range(-90.0f, 90.0f), rng_.range(-120.0f, -40.0f)}, 0.0f, 0.35f});
    }
}

void World::hunt_courier(Enemy& e, float dt) {
    MissionState& m = *mission_;
    e.cutting = false;
    // The nearest driver, or else the hauler. One that has made it across is left alone.
    const auto across = [](Vec2 pos, float direction) { return direction > 0.0f ? pos.x >= kWidth : pos.x <= 0.0f; };
    Courier* prey = nullptr;
    for (Courier& r : m.couriers) {
        if (r.hp > 0 && !across(r.pos, r.direction) && (prey == nullptr || (r.pos - e.pos).length() < (prey->pos - e.pos).length())) {
            prey = &r;
        }
    }
    const bool hauler = prey == nullptr && m.hauler && m.hauler->hp > 0 && !across(m.hauler->pos, 1.0f);
    if (prey == nullptr && !hauler) {
        e.pos.y += kRaiderSpeed * dt;  // nobody left to rob
        e.facing = turn_towards(e.facing, Enemy::kDown, 4.0f * dt);
        return;
    }
    // Under its belly, side by side with the others, and always where the ship can get at them.
    const Vec2 at = hauler ? m.hauler->pos : prey->pos;
    Vec2 post = at + (hauler ? Vec2{e.phase * 62.0f, 92.0f} : Vec2{e.phase * 30.0f, 66.0f});
    post.x = std::clamp(post.x, 26.0f, kWidth - 26.0f);
    const Vec2 way = post - e.pos;
    const float step = kRaiderSpeed * dt;
    e.pos = way.length() <= step ? post : e.pos + way.normalized() * step;
    e.grip = at + (hauler ? Vec2{e.phase * 52.0f, 22.0f} : Vec2{e.phase * 14.0f, 8.0f});
    e.facing = turn_towards(e.facing, heading_of(aim_direction(e.pos, e.grip)), 6.0f * dt);
    const bool in_view = at.x > 0.0f && at.x < kWidth;
    if (way.length() > 6.0f || !in_view || m.outcome != MissionState::Outcome::Flying) {
        return;
    }
    e.cutting = true;
    if ((e.fire_timer -= dt) > 0.0f) {
        return;
    }
    e.fire_timer = kRaiderCutSeconds;
    effects_.spark({e.grip, {rng_.range(-90.0f, 90.0f), rng_.range(20.0f, 120.0f)}, 0.0f, 0.35f});
    if (hauler) {
        --m.hauler->hp;
        m.hauler->flash = Hauler::kFlashSeconds;
    } else {
        prey->flash = Courier::kFlashSeconds;
        if (--prey->hp <= 0) {
            lose_courier(m, *prey);
        }
    }
}

void World::update_thief(Enemy& e, float dt) {
    if (e.inbound && e.age < kRaiderWarnSeconds) {
        return;
    }
    if (mission_ && mission_->weld_plan() != nullptr) {
        rob_yard(e, dt);
        return;
    }
    e.cutting = false;
    HoldRing* ring = nullptr;
    if (mission_ && !e.fleeing) {
        // One that was full before any other, but never a dry one while there is fuel elsewhere, and the
        // nearest of those. One it is hooked to stays the nearest.
        const Vec2 from = e.hose > 0.0f ? e.grip : e.pos;
        float best = 0.0f;
        for (HoldRing& r : mission_->rings) {
            const float far = (r.pos - from).length() + (r.held <= 0.0f ? 2000.0f : (r.sealed ? -1000.0f : 0.0f));
            if (r.leaving <= 0.0f && r.pos.y > 0.0f && (ring == nullptr || far < best)) {
                ring = &r;
                best = far;
            }
        }
        if (ring != nullptr && e.hose > 0.0f && (ring->pos - e.grip).length() > HoldRing::kRadius * 1.5f) {
            e.hose = 0.0f;  // off to another one
        }
        e.dry = ring != nullptr && ring->held <= 0.0f ? e.dry + dt : 0.0f;
        if (e.dry > 0.0f && (e.stolen >= kThiefEnough || e.dry > kThiefPatience)) {
            ring = nullptr;  // nothing left anywhere: what it has will do
            e.fleeing = true;
        }
    }
    if (ring == nullptr) {
        // Off to the nearest side with what it has.
        const float way = e.pos.x < kWidth * 0.5f ? -1.0f : 1.0f;
        e.vel = {way * kThiefFlee, -30.0f};
        e.pos += e.vel * dt;
        e.facing = turn_towards(e.facing, heading_of(e.vel), 5.0f * dt);
        e.hose = 0.0f;
        if (e.pos.x < -e.radius() || e.pos.x > kWidth + e.radius()) {
            e.dead = true;
            if (e.stolen > 0.0f && mission_ && mission_->outcome == MissionState::Outcome::Flying) {
                if (!mission_->bonus_missed) {
                    say(mishap_call(mission_->spec->id));
                }
                mission_->bonus_missed = true;
            }
        }
        return;
    }
    Vec2 post = ring->pos + Vec2{e.phase * 0.78f, -0.63f} * kThiefReach;
    post.x = std::clamp(post.x, 26.0f, kWidth - 26.0f);
    const Vec2 way = post - e.pos;
    const float step = kThiefSpeed * dt;
    e.pos = way.length() <= step ? post : e.pos + way.normalized() * step;
    const Vec2 in = aim_direction(e.pos, ring->pos);
    e.facing = turn_towards(e.facing, heading_of(in), 5.0f * dt);
    e.grip = ring->pos - in * HoldRing::kRadius;
    const bool near = way.length() < 12.0f;
    // At a dry ring it waits for whoever fills it.
    e.hose = std::clamp(e.hose + (near && ring->held > 0.0f ? dt : -dt) / kThiefHoseSeconds, 0.0f, 1.0f);
    if (e.hose < 1.0f || mission_->outcome != MissionState::Outcome::Flying) {
        return;
    }
    const float sip = std::min({kThiefDrain * dt, ring->held, kThiefTank - e.stolen});
    if (sip > 0.0f) {
        e.cutting = ring->hosed = true;
        ring->held -= sip;
        ring->full = false;
        e.stolen += sip;
    }
    e.fleeing = e.stolen >= kThiefTank - 0.001f;
}

void World::update_breaker(Enemy& e, float dt) {
    e.pos.y = std::min(e.pos.y + e.vel.y * dt, e.target_y);
    if (e.pos.y > 60.0f) {
        // It hunts the ship, so the ship can lead it.
        const float want = std::clamp(enemy_target().value_or(e.pos).x, 60.0f, kWidth - 60.0f);
        e.pos.x += std::clamp(want - e.pos.x, -kBreakerDrift * dt, kBreakerDrift * dt);
    }
}

void World::update_captain(Enemy& e, float dt) {
    using Dive = Enemy::Dive;
    const auto target = enemy_target(e.pos);
    const auto slide = [&](float want, float speed) { e.pos.x += std::clamp(want - e.pos.x, -speed * dt, speed * dt); };
    constexpr float kEdge = 60.0f;
    e.fire_timer -= dt;
    switch (e.dive) {
        case Dive::None:
            if (e.pos.y < e.target_y) {
                e.pos.y = std::min(e.pos.y + e.vel.y * dt, e.target_y);
                e.age = 0.0f;  // its sway starts from the middle
                return;
            }
            slide(kWidth * 0.5f + kCaptainSway * std::sin(e.age * 0.75f), 150.0f);
            if (e.fire_timer > 0.0f) {
                return;
            }
            if (target && (*target - e.pos).length() < kPointBlank) {
                e.volley = 4;  // too close to shoot at: right on top of him is where he dives
            }
            e.fire_timer = kCaptainFireSeconds * e.fire_scale;
            switch (e.volley++ % 5) {
                case 2: fire_ring(e.pos, 16, rng_.range(0.0f, 0.39f), 125.0f * e.shot_speed, true); break;
                case 4:
                    e.dive = Dive::Warning;
                    e.fire_timer = kCaptainWarnSeconds;
                    e.anchor_x = e.pos.x;
                    effects_.sound(Sound::Alert, e.pos.x);
                    break;
                default: fire_fan(e.pos + Vec2{0.0f, 30.0f}, 5, 13.0f, 205.0f * e.shot_speed, e.volley % 5 == 4); break;
            }
            return;
        case Dive::Warning:
            if (target && e.fire_timer > kCaptainWarnSeconds - kCaptainTrackSeconds) {
                e.anchor_x = std::clamp(target->x, kEdge, kWidth - kEdge);
            }
            // Over the column by the time it comes down it.
            e.pos.x = e.fire_timer > dt ? e.pos.x + (e.anchor_x - e.pos.x) * std::min(7.0f * dt, 1.0f) : e.anchor_x;
            if (e.fire_timer <= 0.0f) {
                e.pos.x = e.anchor_x;
                e.dive = Dive::Down;
            }
            return;
        case Dive::Down:
            e.pos.y += kCaptainDiveSpeed * dt;
            if (e.pos.y >= kCaptainBottom) {
                e.dive = Dive::Up;
                fire_ring(e.pos, 12, 0.0f, 140.0f * e.shot_speed, false);
                rumble({0.5f, 0.3f, 0.2f});
            }
            return;
        case Dive::Up:
            e.pos.y -= kCaptainClimbSpeed * dt;
            if (e.pos.y <= e.target_y) {
                e.pos.y = e.target_y;
                e.dive = Dive::None;
                e.fire_timer = 0.9f;
            }
            return;
    }
}

void World::update_lancer(Enemy& e, float dt) {
    using Lance = Enemy::Lance;
    if (e.age >= kLancerLeaveSeconds) {
        e.lance = Lance::Tracking;  // no more shots: it leaves downward
        e.pos.y += 170.0f * dt;
        return;
    }
    if (e.pos.y < e.target_y) {
        e.pos.y = std::min(e.pos.y + e.vel.y * dt, e.target_y);
        return;  // nothing happens until it is parked
    }
    // Sideways towards `want`, never far from where it came in.
    const auto drift = [&](float want, float speed) {
        const float lo = std::max(e.anchor_x - kLancerRange, 30.0f);
        const float hi = std::min(e.anchor_x + kLancerRange, kWidth - 30.0f);
        e.pos.x = std::clamp(e.pos.x + std::clamp(want - e.pos.x, -speed * dt, speed * dt), lo, hi);
    };
    e.fire_timer -= dt;
    switch (e.lance) {
        case Lance::Tracking: {
            drift(enemy_target().value_or(Vec2{e.anchor_x, 0.0f}).x, kLancerTrackSpeed);
            if (e.fire_timer <= 0.0f) {
                e.lance = Lance::Aiming;
                e.fire_timer = kLancerAimSeconds;  // the warning never gets shorter
            }
            break;
        }
        case Lance::Aiming:
            if (e.fire_timer <= 0.0f) {
                e.lance = Lance::Firing;
                e.fire_timer = lancer_beam_seconds(e);
                effects_.sound(Sound::LancerBeam, e.pos.x, 1.0f, e.variant == EnemyVariant::Sweeper ? 0.7f : 1.0f);
            }
            break;
        case Lance::Firing: {
            if (e.variant == EnemyVariant::Sweeper) {
                drift(enemy_target().value_or(e.pos).x, kSweepSpeed);
            }
            const Vec2 p = player_.position();
            if (player_hittable() && p.y > e.pos.y + kLancerMuzzle && p.y < lancer_beam_end(e) &&
                std::abs(p.x - e.pos.x) < kLancerBeamHalfWidth + player_.spec().hitbox_radius) {
                if (damage_player(1)) {
                    player_destroyed();
                }
            }
            if (e.fire_timer <= 0.0f) {
                e.lance = Lance::Tracking;
                e.fire_timer = kLancerTrackSeconds * e.fire_scale;
            }
            break;
        }
    }
}

float World::lancer_beam_end(const Enemy& e) const {
    const Vec2 p = player_.position();
    const float dx = std::abs(p.x - e.pos.x);
    if (specials_.dome_timer > 0.0f && player_.alive() && dx < kDomeRadius + kLancerBeamHalfWidth &&
        p.y > e.pos.y) {
        const float in = std::min(dx, kDomeRadius);
        // The dome soaks it up; never above the muzzle, even with the dome right under it.
        return std::max(p.y - std::sqrt(kDomeRadius * kDomeRadius - in * in), e.pos.y + kLancerMuzzle);
    }
    return kHeight;
}

void World::burst_mine(Enemy& e) {
    e.dead = true;  // no score: it went off
    explode(e.pos, 26.0f, 6, Blast::Fire);
    // Any turn of the ring, up to the gap between two shots.
    const float offset = rng_.range(0.0f, 2.0f * std::numbers::pi_v<float> / static_cast<float>(kMineShots));
    fire_ring(e.pos, kMineShots, offset, 120.0f * e.shot_speed, false);
}

void World::update_enemies(float dt) {
    if (mission_) {
        for (Station::Gun& gun : mission_->station.guns) {
            gun.held = false;  // the raiders say so again every tick
        }
        for (HoldRing& ring : mission_->rings) {
            ring.hosed = false;  // and so do the thieves
        }
        mission_->yard.cut = false;
    }
    std::optional<Formation> help;  // for the captain, once everyone has moved
    for (auto& e : enemies_) {
        if (e.dead) {
            continue;  // already destroyed this tick (a bomb or the Rail Lance): it can't act
        }
        const std::size_t shots = bullets_.size();
        acting_ = e.serial;
        e.age += dt;
        e.hit_flash = std::max(e.hit_flash - dt, 0.0f);
        switch (e.kind) {
            case EnemyKind::Drone: {
                // Offset by sin(phase) so the weave starts exactly at the spawn point.
                const float weave = (std::sin(e.age * 2.2f + e.phase) - std::sin(e.phase)) * e.swing;
                if (e.vel.x != 0.0f) {  // crossing from one side to the other
                    e.pos.x += e.vel.x * dt;
                    e.pos.y = e.anchor_y + weave * 0.6f;
                } else {
                    e.pos.y += e.vel.y * dt;
                    e.pos.x = std::clamp(e.anchor_x + weave, 20.0f, kWidth - 20.0f);
                }
                break;
            }
            case EnemyKind::Dart:
                update_dart(e, dt);
                break;
            case EnemyKind::Fighter:
                update_fighter(e, dt);
                break;
            case EnemyKind::Tank:
            case EnemyKind::Splitter:
                e.pos.y += e.vel.y * dt;
                break;
            case EnemyKind::Sower:
                e.pos.x += e.vel.x * dt;
                e.pos.y = e.anchor_y + (std::sin(e.age * 1.7f + e.phase) - std::sin(e.phase)) * 10.0f;
                // Mines only while it is fully on screen, so none drop where they can't be seen.
                if (e.pos.x > e.radius() && e.pos.x < kWidth - e.radius() && e.age < kClearTimeout &&
                    (e.fire_timer -= dt) <= 0.0f) {
                    e.fire_timer = kSowerMineInterval * e.fire_scale;
                    births_.push_back(make_enemy(EnemyKind::Mine, e.pos + Vec2{0.0f, 14.0f}));
                    births_.back().variant = e.variant;  // a seeker's mines seek
                }
                break;
            case EnemyKind::Mine:
                e.pos.y += e.vel.y * dt;
                if (e.variant == EnemyVariant::Seeker) {
                    const float step = kSeekerMineSpeed * dt;
                    e.pos.x += std::clamp(enemy_target().value_or(e.pos).x - e.pos.x, -step, step);
                }
                if (e.age >= kMineFuseSeconds) {
                    burst_mine(e);
                }
                break;
            case EnemyKind::Warden:
                e.shield_flash = std::max(e.shield_flash - dt, 0.0f);
                if (e.variant == EnemyVariant::Turret && e.pos.y > 0.0f) {
                    if (const auto target = enemy_target()) {
                        e.facing = turn_towards(e.facing, heading_of(aim_direction(e.pos, *target)), kTurretTurnRate * dt);
                    }
                }
                if (e.age < kWardenLeaveSeconds) {
                    // Drops in to its station, then strafes like a fighter (in step with any escort).
                    if (e.pos.y < e.target_y) {
                        e.pos.y = std::min(e.pos.y + e.vel.y * dt, e.target_y);
                    }
                    e.pos.x = std::clamp(
                        e.anchor_x + (std::sin(e.age * 0.9f + e.phase) - std::sin(e.phase)) * kStrafe, 30.0f,
                        kWidth - 30.0f);
                } else {
                    e.pos.y += 120.0f * dt;  // leave downward
                }
                break;
            case EnemyKind::Lancer:
                update_lancer(e, dt);
                break;
            case EnemyKind::Raider:
                update_raider(e, dt);
                break;
            case EnemyKind::Breaker:
                update_breaker(e, dt);
                break;
            case EnemyKind::Thief:
                update_thief(e, dt);
                break;
            case EnemyKind::Captain:
                update_captain(e, dt);
                // Help comes at two thirds and at one third.
                if (e.calls < 2 && e.hp_fraction() < (e.calls == 0 ? 2.0f : 1.0f) / 3.0f) {
                    help = e.calls++ == 0 ? Formation::DartAmbush : Formation::FighterFlank;
                }
                break;
            case EnemyKind::Riveter:
                update_riveter(e, dt);
                break;
            case EnemyKind::Sentry:
                update_sentry(e, dt);
                if (e.calls == 1) {  // it is alone, and the repair machines come
                    e.calls = 2;
                    help = Formation::RiveterCrew;
                    cue(Cue::OneSentry);
                }
                break;
        }
        update_guns(e, dt);
        for (Bullet& b : std::span(bullets_).subspan(shots)) {
            b.shooter = e.serial;
        }
        if (e.inbound && e.pos.x > 0.0f && e.pos.x < kWidth && e.pos.y < kHeight) {
            e.inbound = false;
        }
        constexpr float kGone = kOffscreenMargin * 2.0f;
        if (e.pos.y > kHeight + kOffscreenMargin || (e.pos.y < -kOffscreenMargin && e.vel.y < 0.0f) ||
            (e.pos.x < -kGone && e.vel.x <= 0.0f) || (e.pos.x > kWidth + kGone && e.vel.x >= 0.0f)) {
            e.dead = true;  // escaped: no score
        }
    }
    acting_ = 0;
    if (help && !ending()) {
        spawn_formation(*help, kWidth * 0.5f);
    }
}

// ---------------------------------------------------------------- collisions

void World::kill_enemy(Enemy& e, const Bullet* shot) {
    e.dead = true;
    explode(e.pos, e.radius() * 3.0f, e.elite || e.kind == EnemyKind::Captain || e.kind == EnemyKind::Sentry ? 36 : e.kind == EnemyKind::Tank ? 24 : 12);
    if (e.minion) {
        return;  // the boss's escorts can't be farmed for score or power-ups
    }
    if (mission_ && mission_->task().contest && e.kind != EnemyKind::Mine && !ending()) {
        if (shot == nullptr || shot->wing < 0) {
            ++mission_->own_kills;
        } else if (const auto by = std::ranges::find(mission_->squad, static_cast<Wing>(shot->wing), &Wingman::who);
                   by != mission_->squad.end() && ++by->kills == 10 && by->who == Wing::Tanaka) {
            cue(Cue::TanakaCounts);
        }
    }
    if (mission_ && !ending()) {
        charge_up(e);
    }
    if (e.kind == EnemyKind::Splitter) {
        // It breaks in two: a dart flies out to each side and dives soon after.
        for (const float side : {-1.0f, 1.0f}) {
            Enemy dart = make_enemy(EnemyKind::Dart, e.pos + Vec2{side * 16.0f, 0.0f});
            dart.vel = {side * 110.0f, 40.0f};
            dart.fire_timer = 0.45f;
            births_.push_back(dart);
            if (e.variant == EnemyVariant::Cluster) {  // and two more behind them, that dive a little later
                dart.pos.y -= 14.0f;
                // Up and out, or on into the screen if it broke up right at the top.
                dart.vel = {side * 150.0f, e.pos.y > 80.0f ? -30.0f : 30.0f};
                dart.fire_timer = 0.9f;
                births_.push_back(dart);
            }
        }
    }
    if (e.loot >= 0 && mission_ && !ending()) {
        drop_part(*mission_, e.loot, e.pos);
        e.loot = -1;
    }
    if (e.stolen > 0.0f && mission_ && !ending()) {
        // Its tank goes back to the rings that were full before, or to any if none was, and to the one that is
        // short of the least first, so that as few as possible still need the ship. What is over is lost, or
        // thieves would be a way to fill a new ring from an old one.
        const auto here = [](const HoldRing& r) { return r.leaving <= 0.0f; };
        const bool any_sealed = std::ranges::any_of(mission_->rings, [&](const HoldRing& r) { return here(r) && r.sealed; });
        float left = e.stolen + 0.05f;  // no drop is missing in the end
        while (left > 0.0f) {
            HoldRing* back = nullptr;
            const auto room = [](const HoldRing& r) { return r.need - r.held; };
            for (HoldRing& r : mission_->rings) {
                if (here(r) && r.sealed == any_sealed && room(r) > 0.0f && (back == nullptr || room(r) < room(*back))) {
                    back = &r;
                }
            }
            if (back == nullptr) {
                break;
            }
            const float short_of = room(*back);
            back->held = left >= short_of ? back->need : back->held + left;
            left -= short_of;
            const Vec2 home = (back->pos - e.pos) * 2.0f;
            for (int i = 0; i < 12; ++i) {
                effects_.spark({e.pos, home + Vec2{rng_.range(-40.0f, 40.0f), rng_.range(-40.0f, 40.0f)}, 0.0f, 0.5f});
            }
        }
    }
    if (e.elite && !ending() && mission_ && mission_->spec->kind == MissionKind::Race) {
        win_time(e.pos, Lane::kEliteSeconds);
    }
    if (!ending()) {  // shots still in flight once it is decided don't score
        score_ += static_cast<std::uint64_t>(e.score());
        earn_salvage_hundredths(static_cast<std::int64_t>(e.score()) * 100 / kScorePerSalvage);
        earn_xp(std::max<int>(1, e.score() / kScorePerXp));
        if (hull_ == Hull::Lance && skill(StrikerSkill::KillSurge) > 0 && (shot == nullptr || shot->wing < 0)) {
            specials_.kill_surge_timer = 2.5f;
        }
    }
    // An elite's chances don't depend on the difficulty or on what kind it is.
    maybe_drop(e.pos, e.elite ? kElitePowerUpChance / drop_scale(challenge_) : drop_chance(e.kind));
    maybe_drop_part(e.pos, e.elite ? kEliteCrateChance : part_drop_chance(e.kind));
}

void World::damage_enemy(Enemy& e, float damage, const Bullet* shot) {
    if (e.dead) {
        return;
    }
    e.hp -= e.kind == EnemyKind::Breaker && (shot == nullptr || !shot->station) ? damage * kBreakerArmour : damage;
    e.hit_flash = 0.06f;
    if (e.hp <= 0.0f) {
        kill_enemy(e, shot);
    }
}

void World::destroy_asteroid(BackgroundSim::Asteroid& a) {
    a.hp = 0.0f;
    if (!ending()) {
        score_ += 50;
    }
    explode(a.pos, a.radius() * 2.5f, 10, Blast::Rock);
    maybe_drop(a.pos, kAsteroidDropChance);
}

void World::hold_buttons(const PlayerInput& held) {
    fire_held_over_ = held.fire;
    special_held_over_ = held.special;
    specials_.lance_hold = 0.0f;
    if (std::exchange(heard_.charging, false)) {
        effects_.stop_sound(Sound::Charge);  // here, so that a new charge on the very next tick is heard
    }
    prev_input_ = held.without_edges();
    prev_input_.fire = false;  // masked from the run's point of view, so never seen as held
    prev_input_.special = false;
}

PlayerInput World::unheld(const PlayerInput& input) {
    PlayerInput in = input;
    if (in.aim_at) {
        in.aim_at = clamp_to(*in.aim_at, field());  // a pointer in the bars beside the field aims at its edge
    }
    // A release, or a fresh press latched since the last tick, ends a hold.
    if (fire_held_over_) {
        if (!input.fire || input.fire_pressed) {
            fire_held_over_ = false;
        } else {
            in.fire = false;
        }
    }
    if (special_held_over_) {
        if (!input.special || input.special_pressed) {
            special_held_over_ = false;
            if (!input.special_pressed || input.special) {
                in.special_released = false;  // letting go of the held-over button is no release
            }
        } else {
            in.special = false;
            in.special_released = false;
        }
    }
    return in;
}

void World::rumble(Rumble r) {
    if (!rumble_ || r.low + r.high > rumble_->low + rumble_->high) {
        rumble_ = r;  // keep the strongest of the effects in one frame
    }
}

std::optional<World::Rumble> World::take_rumble() {
    return std::exchange(rumble_, std::nullopt);
}

bool World::damage_player(int damage) {
    if (!player_.alive() || player_.invulnerable()) {
        return false;
    }
    const int dodge = stats_.get(PartStat::Dodge);
    if (dodge > 0 && rng_.unit() * 100.0f < static_cast<float>(dodge)) {
        player_.make_invulnerable(0.25f);
        for (int i = 0; i < 4; ++i) {
            effects_.spark({player_.position(), {rng_.range(-120.0f, 120.0f), rng_.range(-120.0f, 120.0f)}, 0.0f, 0.25f});
        }
        return false;
    }
    if (loadout_.shield_hits > 0) {
        rumble({0.1f, 0.4f, 0.1f});
        --loadout_.shield_hits;
        shield_timer_ = 0.0f;  // a hit restarts the emitter's recharge
        player_.make_invulnerable(0.5f);  // a short grace so one burst can't strip the whole shield
        explode(player_.position(), 30.0f, 6, Blast::Shield);
        record_block();
        return false;
    }
    const int dr = stats_.get(PartStat::DamageReduction);
    if (dr > 0 && damage > 0) {
        armour_carry_ += dr * damage;
        while (armour_carry_ >= 100 && damage > 0) {
            armour_carry_ -= 100;
            --damage;
        }
        if (damage <= 0) {
            rumble({0.15f, 0.35f, 0.1f});
            player_.make_invulnerable(0.35f);
            explode(player_.position(), 24.0f, 5, Blast::Fire);
            return false;
        }
    }
    rumble({0.45f, 0.6f, 0.18f});
    const int hull = player_.hp();
    const bool died = player_.take_hit(damage);
    effects_.sound(Sound::HullHit, player_.position().x);
    if (mission_ && player_.hp() < hull) {
        ++mission_->hull_hits;
        jolt();
    }
    if (!died && hull_ == Hull::Aegis) {
        if (const int unb = skill(VanguardSkill::Unbreakable); unb > 0) {
            player_.make_invulnerable(Player::kHitInvulnerability + 0.25f * static_cast<float>(unb));
            for (auto& b : bullets_) {
                if (!b.from_player() && !b.dead && circles_overlap(b.pos, b.radius, player_.position(), 90.0f)) {
                    b.dead = true;
                    effects_.spark({b.pos, {0.0f, -40.0f}, 0.0f, 0.3f});
                }
            }
        }
    }
    return died;
}

void World::player_destroyed() {
    explode(player_.position(), 90.0f, 30);
    rumble({1.0f, 0.8f, 0.5f});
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
        if (mission_) {
            lose_mission(MissionState::Loss::ShipLost);
        } else {
            effects_.sound(Sound::Lost, kWidth * 0.5f);
        }
    } else {
        respawn_timer_ = kRespawnDelay;
    }
}

void World::resolve_collisions() {
    auto& asteroids = background_.asteroids();
    const float player_r = player_.spec().hitbox_radius;
    // player_hittable() is checked again for every shot: the first hit this tick makes the player
    // invulnerable (or dead), and later shots must then pass through rather than be consumed.

    for (auto& b : bullets_) {
        if (b.dead || lane_stops(b) || patch_stops(b) || recorder_stops(b) || welder_stops(b) || tow_stops(b) || relay_stops(b) || convoy_stops(b) || stray_stops(b)) {
            continue;
        }
        if (b.from_player()) {
            for (auto& w : enemies_) {
                if (shield_covers(w, b.pos)) {
                    b.dead = true;  // the shield takes it, for the warden and anything behind it
                    w.shield = std::max(w.shield - b.damage, 0.0f);
                    w.shield_flash = kWardenShieldFlashSeconds;
                    effects_.hit(b);
                    effects_.spark({b.pos, {rng_.range(-50.0f, 50.0f), 50.0f}, 0.0f, 0.2f});
                    if (w.shield <= 0.0f) {
                        explode(w.pos + w.forward() * 30.0f, 50.0f, 10, Blast::Shield);  // the shield breaks
                    }
                    break;
                }
            }
            if (b.dead) {
                continue;
            }
            for (auto& e : enemies_) {
                if (!e.dead && e.targetable() && circles_overlap(b.pos, b.radius, e.pos, e.radius())) {
                    b.dead = true;
                    effects_.hit(b, b.crit ? 1.6f : 1.0f);
                    if (b.charges_special) {
                        // Only damage actually dealt counts: overkill on a 1-hp drone doesn't.
                        const float through = e.kind == EnemyKind::Breaker ? kBreakerArmour : 1.0f;
                        add_charge(std::min(b.damage * through, e.hp) * kChargePerDamage);
                    }
                    if (e.kind == EnemyKind::Breaker && !b.station) {
                        // It glances off.
                        effects_.spark({b.pos, {(b.pos.x - e.pos.x) * 4.0f, 130.0f}, 0.0f, 0.25f});
                    }
                    const Vec2 hit_pos = e.pos;
                    damage_enemy(e, b.damage, &b);
                    if (e.dead && hull_ == Hull::Lance && b.charges_special) {
                        if (const int shrap = skill(StrikerSkill::ShrapnelKill); shrap > 0) {
                            const float dmg = (0.6f + 0.3f * static_cast<float>(shrap)) * stats_.scale(PartStat::Damage);
                            for (const float angle : {-35.0f, 35.0f}) {
                                Bullet sb;
                                sb.kind = BulletKind::Bolt;
                                sb.pos = hit_pos;
                                sb.vel = from_angle(player_.facing() + angle * kDegToRad, 520.0f);
                                sb.radius = 4.0f;
                                sb.damage = dmg;
                                make_homing(sb);
                                sb.charges_special = false;
                                sb.side = b.side;
                                bullet_births_.push_back(sb);
                            }
                        }
                    }
                    if (b.crit) {
                        for (int s = 0; s < 3; ++s) {
                            effects_.spark(
                                {b.pos, {rng_.range(-110.0f, 110.0f), rng_.range(-110.0f, 110.0f)}, 0.0f, 0.25f});
                        }
                    }
                    break;
                }
            }
            if (b.dead) {
                continue;
            }
            if (mission_ && mission_->outcome == MissionState::Outcome::Flying) {
                const auto gift = std::ranges::find_if(mission_->parcels, [&](const Parcel& t) {
                    return t.gift && !t.taken && t.pos.y > 0.0f && circles_overlap(b.pos, b.radius, t.pos, Parcel::kRadius);
                });
                if (gift != mission_->parcels.end()) {
                    b.dead = true;
                    set_off(*gift);
                    continue;
                }
            }
            if (props_stop(b)) {
                continue;
            }
            if (boss_ && boss_->targetable() && boss_touches(b.pos, b.radius)) {
                b.dead = true;
                effects_.hit(b, b.crit ? 1.6f : 1.0f);
                if (const float dealt = hit_boss(b.pos, b.radius, b.damage); dealt > 0.0f) {
                    if (b.charges_special) {
                        add_charge(dealt * kChargePerDamage);
                    }
                    if (b.crit) {
                        for (int s = 0; s < 3; ++s) {
                            effects_.spark(
                                {b.pos, {rng_.range(-110.0f, 110.0f), rng_.range(-110.0f, 110.0f)}, 0.0f, 0.25f});
                        }
                    }
                } else {
                    effects_.spark({b.pos, {rng_.range(-60.0f, 60.0f), 60.0f}, 0.0f, 0.25f});  // armour deflects it
                }
                continue;
            }
            for (auto& a : asteroids) {
                if (a.hp > 0.0f && circles_overlap(b.pos, b.radius, a.pos, a.radius())) {
                    b.dead = true;
                    effects_.hit(b);
                    a.hp -= b.damage;
                    if (a.hp <= 0.0f) {
                        destroy_asteroid(a);
                    }
                    break;
                }
            }
        } else {
            if (rival_stops(b)) {
                continue;
            }
            const Vec2 p = player_.position();
            // Bulwark: enemy shots meeting the dome, from any side, come back as flak.
            if (specials_.dome_timer > 0.0f && player_.alive() &&
                circles_overlap(b.pos, b.radius, p, specials_.dome_radius)) {
                const int counter = hull_ == Hull::Aegis ? skill(VanguardSkill::CounterFlak) : 0;
                effects_.hit(b);
                b.kind = BulletKind::Flak;
                // Sent the way the ship points, keeping half of its drift to either side.
                const Vec2 own = rotated(b.vel, -player_.facing());
                b.vel = rotated({own.x * 0.5f, -(std::abs(own.y) + 220.0f)}, player_.facing());
                b.damage = 2.0f * (1.0f + 0.25f * static_cast<float>(counter));
                b.radius = 5.0f;
                b.homing = false;
                b.age = 0.0f;
                b.charges_special = false;
                b.fuse = 0.0f;
                b.rival = 0;
                record_block();
                continue;
            }
            const int extra_graze = stats_.get(PartStat::GrazeRadius);
            if (player_hittable() && circles_overlap(b.pos, b.radius, p, player_r)) {
                b.dead = true;
                effects_.hit(b);
                if (damage_player(1)) {
                    player_destroyed();
                }
            } else if ((hull_ == Hull::Wisp || extra_graze > 0) && !b.grazed && player_hittable() &&
                       circles_overlap(b.pos, b.radius, p, player_r + kGrazeDistance + static_cast<float>(extra_graze))) {
                // Only a real near miss counts: not shots passing through while invulnerable.
                b.grazed = true;  // a near miss charges the special meter
                const int siphon = hull_ == Hull::Wisp ? skill(PhantomSkill::SiphonCharge) : 0;
                add_charge(kGrazeCharge * (1.0f + 0.20f * static_cast<float>(siphon)));
                if (hull_ == Hull::Wisp) {
                    if (skill(PhantomSkill::EdgeAdrenaline) > 0 || skill(PhantomSkill::RazorEdge) > 0) {
                        specials_.graze_buff_timer = 2.5f;
                    }
                    if (const int gs = skill(PhantomSkill::GrazeSalvage); gs > 0) {
                        ++specials_.graze_salvage_counter;
                        if (specials_.graze_salvage_counter >= 8 - gs) {
                            specials_.graze_salvage_counter = 0;
                            earn_salvage(1);
                            earn_xp(5);
                        }
                    }
                    if (const int tg = skill(PhantomSkill::TempestGraze); tg > 0) {
                        ++specials_.graze_bolt_counter;
                        if (specials_.graze_bolt_counter >= 6 - tg) {
                            specials_.graze_bolt_counter = 0;
                            Bullet gb;
                            gb.kind = BulletKind::Bolt;
                            gb.pos = p + player_.forward() * 14.0f;
                            gb.vel = player_.forward() * 520.0f;
                            gb.radius = 4.0f;
                            gb.damage = (1.5f + 0.5f * static_cast<float>(tg)) * stats_.scale(PartStat::Damage);
                            make_homing(gb);
                            gb.charges_special = false;
                            bullet_births_.push_back(gb);
                        }
                    }
                }
            }
        }
    }
    if (!bullet_births_.empty()) {
        bullets_.insert(bullets_.end(), bullet_births_.begin(), bullet_births_.end());
        bullet_births_.clear();
    }

    if (!player_hittable()) {
        return;  // no ramming while invulnerable: otherwise a fresh respawn could plough through a wave
    }
    // Ramming: the enemy takes heavy damage, the player two hull points (reduced by Ramming Prow).
    for (auto& e : enemies_) {
        if (!e.dead && circles_overlap(e.pos, e.radius(), player_.position(), player_r)) {
            const int prow = hull_ == Hull::Aegis ? skill(VanguardSkill::RammingProw) : 0;
            damage_enemy(e, 10.0f + 6.0f * static_cast<float>(prow));
            if (damage_player(prow >= 3 ? 1 : 2)) {
                player_destroyed();
            }
            return;
        }
    }
    // Flying into the boss hurts only the ship.
    if (boss_ && boss_->state != Boss::State::Dying && boss_->overlaps(player_.position(), player_r)) {
        if (damage_player(2)) {
            player_destroyed();
        }
        return;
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
        const float before = loadout_.special_charge;
        loadout_.special_charge = std::min(before + amount * stats_.scale(PartStat::SpecialCharge), 1.0f);
        if (before < 1.0f && loadout_.special_charge >= 1.0f) {
            effects_.sound(Sound::Ready, player_.position().x);
        }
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
    loadout_.missile_cooldown = kMissileInterval / fire_tempo();
    effects_.sound(Sound::Missile, player_.position().x);
    for (const float side : {-1.0f, 1.0f}) {
        Bullet m;
        m.kind = BulletKind::Missile;
        m.pos = player_.mount({side * 18.0f, -4.0f});
        m.vel = rotated({side * 70.0f, -300.0f}, player_.facing());
        m.radius = 4.0f;
        m.damage = 3.0f;
        make_homing(m);
        bullets_.push_back(m);
        effects_.player_fires(m.kind, {side * 18.0f, -4.0f}, 0.0f);
    }
}

void World::update_specials(const PlayerInput& input, float dt) {
    const bool full = loadout_.special_charge >= 1.0f;
    const bool pressed = input.special_pressed || (input.special && !prev_input_.special);
    const bool released = input.special_released || (!input.special && prev_input_.special);
    switch (hull_) {
        case Hull::Lance: {
            const float need = lance_charge_seconds();
            // Hold to charge, release to fire. Letting go early cancels.
            if (released && specials_.lance_hold >= need) {
                fire_rail_lance();
            }
            if (input.special && full && !released) {
                specials_.lance_hold += dt;
            } else {
                specials_.lance_hold = 0.0f;
            }
            break;
        }
        case Hull::Aegis:
            if (pressed && full && specials_.dome_timer <= 0.0f) {  // no wasting a running dome
                loadout_.special_charge = 0.0f;
                effects_.sound(Sound::Dome, player_.position().x);
                specials_.dome_timer = kDomeSeconds + 0.4f * static_cast<float>(skill(VanguardSkill::DomeExtender));
                specials_.dome_radius = kDomeRadius + 8.0f * static_cast<float>(skill(VanguardSkill::WideDome));
                if (const int rep = skill(VanguardSkill::RepairDome);
                    rep > 0 && specials_.repair_dome_cooldown <= 0.0f && player_.hp() < player_.max_hp()) {
                    player_.heal(1);
                    specials_.repair_dome_cooldown = static_cast<float>(26 - 4 * rep);
                }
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
    const int overcharge = hull_ == Hull::Lance ? skill(StrikerSkill::Overcharge) : 0;
    const int wide = hull_ == Hull::Lance ? skill(StrikerSkill::WideBeam) : 0;
    const int breaker = hull_ == Hull::Lance ? skill(StrikerSkill::ShieldBreaker) : 0;
    const int twin = hull_ == Hull::Lance ? skill(StrikerSkill::TwinLance) : 0;

    loadout_.special_charge = 0.08f * static_cast<float>(overcharge);
    const Vec2 p = player_.position();
    const float half_w = kBeamHalfWidth + 4.0f * static_cast<float>(wide);
    const float main_dmg = kBeamDamage * (1.0f + 0.20f * static_cast<float>(breaker));
    specials_.beam_timer = kBeamSeconds;
    effects_.sound(Sound::Beam, p.x);
    specials_.beam_from = p;
    specials_.beam_facing = player_.facing();
    specials_.beam_half_width = half_w;
    specials_.twin_beam = twin > 0;

    // Strikes a lane straight ahead of the ship, `side` to the right of its nose.
    auto strike_lane = [&](float side, float lane_hw, float dmg) {
        auto in_lane = [&](Vec2 at, float radius) {
            const Vec2 own = rotated(at - p, -player_.facing());
            return own.y < 0.0f && std::abs(own.x - side) < lane_hw + radius * 0.6f;
        };
        for (auto& e : enemies_) {
            if (!e.dead && e.targetable() && in_lane(e.pos, e.radius())) {
                if (breaker > 0 && e.kind == EnemyKind::Warden && e.shield > 0.0f) {
                    e.shield = 0.0f;
                    explode(e.pos + e.forward() * 30.0f, 50.0f, 10, Blast::Shield);
                }
                effects_.hit(BulletKind::Laser, e.pos, player_.facing(), 2.2f);
                damage_enemy(e, dmg);
            }
        }
        if (boss_ && boss_->targetable()) {
            const auto struck = [&](const Boss::Circle& c) { return in_lane(boss_->pos + c.offset, c.radius); };
            if (!boss_->armoured()) {
                if (const auto at = std::ranges::find_if(Boss::kHitboxes, struck); at != Boss::kHitboxes.end()) {
                    effects_.hit(BulletKind::Laser, boss_->pos + at->offset, player_.facing(), 2.6f);
                    damage_boss(dmg);
                }
            } else {
                std::array<bool, Boss::kGuns> guns{};
                for (int i = 0; i < Boss::kGuns; ++i) {
                    const auto gun = static_cast<std::size_t>(i);
                    guns[gun] = boss_->gun_working(i) && struck(Boss::kGunBoxes[gun]);
                    if (guns[gun]) {
                        effects_.hit(BulletKind::Laser, boss_->gun_pos(i), player_.facing(), 2.2f);
                    }
                }
                damage_guns(guns, dmg);
            }
        }
        for (auto& a : background_.asteroids()) {
            if (a.hp > 0.0f && a.pos.y > 0.0f && a.pos.y < kHeight && a.pos.x > -a.radius() &&
                a.pos.x < kWidth + a.radius() && in_lane(a.pos, a.radius())) {
                destroy_asteroid(a);
            }
        }
        if (mission_) {
            for (LaneThing& t : mission_->lane.things) {
                if (t.pos.y > 0.0f && t.pos.y < kHeight &&
                    in_lane(t.pos, t.reach())) {
                    damage_lane_thing(t, dmg);
                }
            }
        }
        strike_props(in_lane, dmg);
    };

    hear(player_.position(), 2.0f * Chase::kShotHeard, 1.0f);  // the whole yard does
    strike_lane(0.0f, half_w, main_dmg);
    if (twin > 0) {
        const float flank_dmg = main_dmg * (0.25f + 0.15f * static_cast<float>(twin));
        strike_lane(-kTwinBeamOffset, half_w * 0.65f, flank_dmg);
        strike_lane(kTwinBeamOffset, half_w * 0.65f, flank_dmg);
    }
}

void World::phase_drift(Vec2 move) {
    const int long_blink = hull_ == Hull::Wisp ? skill(PhantomSkill::LongBlink) : 0;
    const int ghost = hull_ == Hull::Wisp ? skill(PhantomSkill::GhostFrame) : 0;
    const int extra_echo = hull_ == Hull::Wisp ? skill(PhantomSkill::ExtraEchoes) : 0;
    const int mine_rank = hull_ == Hull::Wisp ? skill(PhantomSkill::PhaseMine) : 0;
    const int decoy_rank = hull_ == Hull::Wisp ? skill(PhantomSkill::HoloDecoy) : 0;
    const int swarm_rank = hull_ == Hull::Wisp ? skill(PhantomSkill::EchoSwarm) : 0;
    const int refund = hull_ == Hull::Wisp ? skill(PhantomSkill::BlinkRefund) : 0;

    const Vec2 dir = move.length() > 0.2f ? move.normalized() : player_.forward();
    const Vec2 from = player_.position();
    const float dist = kDashDistance + 16.0f * static_cast<float>(long_blink);
    const Vec2 to = clamp_to(from + dir * dist, play_bounds());
    const int echoes = 3 + (extra_echo + 1) / 2;
    const float bolt_dmg = 1.5f * (1.0f + 0.10f * static_cast<float>(extra_echo));
    for (int i = 1; i <= echoes; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(echoes + 1);
        const Vec2 at{lerp(from.x, to.x, t), lerp(from.y, to.y, t)};
        specials_.afterimages.push_back({at, 0.0f, false, player_.facing()});
        for (const float angle : {-20.0f, 0.0f, 20.0f}) {
            Bullet b;
            b.kind = BulletKind::Bolt;
            b.pos = at + player_.forward() * 16.0f;
            b.vel = from_angle(player_.facing() + angle * kDegToRad, 520.0f);
            b.radius = 4.0f;
            b.damage = bolt_dmg;
            make_homing(b);
            b.charges_special = false;
            b.side = curtain_side(at);
            bullets_.push_back(b);
        }
    }
    if (mine_rank > 0) {
        specials_.phase_mines.push_back({from, 0.6f, 4.0f + 2.0f * static_cast<float>(mine_rank),
                                         55.0f + 8.0f * static_cast<float>(mine_rank)});
    }
    if (swarm_rank > 0) {
        spawn_echo_swarm(from, 2 + swarm_rank);
        if (specials_.decoy) {  // the new decoy ends the old one early, which still looses its swarm
            spawn_echo_swarm(specials_.decoy->pos, 2 + swarm_rank);
        }
    }
    if (decoy_rank > 0) {
        specials_.decoy = HoloDecoy{from, 0.0f, 1.5f + 0.5f * static_cast<float>(decoy_rank), player_.facing()};
    }
    if (refund > 0) {
        loadout_.special_charge = 0.10f * static_cast<float>(refund);
    }
    player_.teleport(to, play_bounds());
    effects_.sound(Sound::Dash, to.x);
    player_.make_invulnerable(kDashSeconds + 0.10f * static_cast<float>(ghost));  // untouchable mid-dash
}

void World::use_bomb() {
    if (loadout_.bombs <= 0) {
        return;
    }
    --loadout_.bombs;
    bomb_flash_ = kBombFlashSeconds;
    rumble({0.8f, 0.3f, 0.35f});
    player_.make_invulnerable(1.0f);
    clear_enemy_shots();
    effects_.explode(player_.position(), 2.0f * kHeight, Blast::Bomb);
    const int ord = hull_ == Hull::Aegis ? skill(VanguardSkill::OrdnanceBay) : 0;
    const float dmg = kBombDamage * (1.0f + 0.10f * static_cast<float>(ord));
    for (auto& e : enemies_) {
        if (e.targetable() && e.pos.y < kHeight) {
            damage_enemy(e, dmg);
        }
    }
    if (boss_ && boss_->targetable()) {
        bomb_boss(dmg);
    }
    for (auto& a : background_.asteroids()) {
        if (a.hp > 0.0f && a.pos.y > 0.0f && a.pos.y < kHeight) {
            destroy_asteroid(a);
        }
    }
    if (mission_) {
        for (LaneThing& t : mission_->lane.things) {
            if (t.pos.y > 0.0f && t.pos.y < kHeight) {
                damage_lane_thing(t, dmg);
            }
        }
    }
    if (mission_) {
        for (Patch& p : mission_->patches) {
            hurt_patch(p, p.hp);
        }
    }
    strike_props([](Vec2, float) { return true; }, dmg);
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
    if (!ending() && rng_.unit() < chance * drop_scale(challenge_)) {
        const float x = std::clamp(pos.x, PowerUp::kEdgeMargin, kWidth - PowerUp::kEdgeMargin);
        add_power_up(roll_power_up(rng_), {x, pos.y});
    }
}

void World::tractor(Vec2& pos, float& anchor_x, float radius, float dt) const {
    // A tractor module draws in what falls within its range.
    const auto range = static_cast<float>(stats_.get(PartStat::PickupRange));
    if (range <= 0.0f) {
        return;
    }
    const Vec2 to = player_.position() - pos;
    const float distance = to.length();
    if (distance > 0.0f && distance < player_.spec().hitbox_radius + 6.0f + radius + range) {
        const Vec2 step = to * (std::min(kTractorSpeed * dt, distance) / distance);
        anchor_x += step.x;
        pos.x += step.x;
        pos.y += step.y;
    }
}

void World::add_crate(const Part& part, Vec2 pos) {
    Crate c;
    c.part = part;
    c.pos = {std::clamp(pos.x, PowerUp::kEdgeMargin, kWidth - PowerUp::kEdgeMargin), pos.y};
    c.anchor_x = c.pos.x;
    crates_.push_back(std::move(c));
}

void World::drift_in_power_up() {
    // Two statements, so every compiler makes the draws in this order.
    PowerUpKind kind = roll_power_up(rng_);
    const float x = rng_.range(kWidth * 0.3f, kWidth * 0.7f);
    if (challenge_ == Challenge::Normal && loadout_.weapon_level < kSureWeaponLevel) {
        kind = PowerUpKind::Weapon;  // with few drops, the guns can't be left to luck
    }
    add_power_up(kind, {x, kBreatherPickupY});
}

void World::maybe_drop_part(Vec2 pos, float chance) {
    const float effective = std::clamp(chance * stats_.scale(PartStat::ItemFind), 0.0f, 1.0f);
    if (loot_ && !ending() && loot_rng_.unit() < effective) {
        add_crate(roll_part(loot_rng_, wave_.threat, 1, Rarity::Scrap, stats_.get(PartStat::ItemFind)), pos);
    }
}

void World::update_crates(float dt) {
    const bool can_collect = player_.alive() && !ending();  // the score stands once a mission is won
    for (auto& c : crates_) {
        c.age += dt;
        c.pos.y += Crate::kFallSpeed * dt;
        c.pos.x = c.anchor_x + std::sin(c.age * 1.7f) * Crate::kSway;
        // A full hold lets crates pass by: the pilot chooses what to carry.
        if (!can_collect || c.taken || cargo_full()) {
            continue;
        }
        tractor(c.pos, c.anchor_x, Crate::kRadius, dt);
        if (circles_overlap(c.pos, Crate::kRadius, player_.position(), player_.spec().hitbox_radius + 6.0f)) {
            c.taken = true;
            effects_.sound(Sound::Crate, c.pos.x);
            found_.push_back(c.part);
            found_notices_.push_back({c.part});
        }
    }
    std::erase_if(crates_, [](const Crate& c) { return c.taken || c.pos.y > kHeight + 30.0f; });
    for (auto& n : found_notices_) {
        n.age += dt;
    }
    std::erase_if(found_notices_, [](const FoundNotice& n) { return n.age >= FoundNotice::kSeconds; });
}

void World::update_dock_beacon(float dt) {
    if (!dock_beacon_) {
        return;
    }
    dock_beacon_->age += dt;
    dock_beacon_->pos.y += DockBeacon::kDriftSpeed * dt;
    // Never tractored in: the pilot chooses to fly into the docking pad or steer past it.
    if (player_.alive() && game_over_timer_ <= 0.0f && dock_beacon_->age >= DockBeacon::kDockDelay &&
        circles_overlap(dock_beacon_->pos, DockBeacon::kRadius, player_.position(),
                        player_.spec().hitbox_radius + 8.0f)) {
        trader_after_boss_ = dock_beacon_->after_boss;
        dock_beacon_.reset();
        trader_pending_ = true;
        return;
    }
    if (dock_beacon_->pos.y > kHeight + 48.0f) {
        dock_beacon_.reset();
        trader_offers_.clear();
        trader_after_boss_ = false;
    }
}

void World::wave_ended(bool boss_beaten) {
    if (hull_ == Hull::Aegis && player_.alive() && game_over_timer_ <= 0.0f) {
        if (const int rep = skill(VanguardSkill::FieldRepair); rep > 0) {
            ++specials_.wave_repair_counter;
            if (specials_.wave_repair_counter >= 6 - rep) {
                specials_.wave_repair_counter = 0;
                player_.heal(1);
            }
        }
    }
    if (mission_) {
        return;  // traders only call on the endless run
    }
    // A pilot waiting to respawn still gets the docking beacon; one with no lives left doesn't.
    if (!loot_ || game_over_timer_ > 0.0f || lives_ <= 0) {
        return;
    }
    if (!boss_beaten) {
        if (dock_beacon_.has_value() || wave_.number - last_trader_wave_ < kTraderCooldownWaves) {
            return;
        }
        if (loot_rng_.unit() >= kTraderChance) {
            return;
        }
    }
    trader_offers_.clear();
    const int min_level = boss_beaten ? kMarkLevels[2] : 1;
    const Rarity min_rarity = boss_beaten ? Rarity::Tuned : Rarity::Standard;
    const int mf = stats_.get(PartStat::ItemFind);
    for (int i = 0; i < kTraderOffers; ++i) {
        // A trader's stock runs a little ahead of what the wave drops.
        trader_offers_.push_back(roll_part(loot_rng_, wave_.number + 3, min_level, min_rarity, mf));
    }
    last_trader_wave_ = wave_.number;
    trader_after_boss_ = boss_beaten;
    // Spawn on the opposite horizontal lane so the player never docks by accident.
    const float x = player_.position().x > kWidth * 0.5f ? kWidth * 0.24f : kWidth * 0.76f;
    dock_beacon_ = DockBeacon{{x, 24.0f}, 0.0f, boss_beaten};
}

bool World::take_trader() {
    const bool pending = trader_pending_;
    trader_pending_ = false;
    if (pending) {
        beaten_at_.reset();  // the fanfare isn't for after the stop
    }
    return pending;
}

std::optional<Part> World::buy_offer(std::size_t index, std::int64_t& wallet) {
    if (index >= trader_offers_.size() || cargo_full()) {
        return std::nullopt;
    }
    const std::int64_t price = part_value(trader_offers_[index]);
    const std::int64_t from_run = std::min(price, std::max<std::int64_t>(salvage_, 0));
    const std::int64_t from_bank = price - from_run;
    if (from_bank > wallet) {  // from_bank is never negative, so a negative wallet can't pay either
        return std::nullopt;
    }
    salvage_ -= from_run;
    if (from_bank > 0) {
        add_salvage(wallet, -from_bank);
    }
    // The part goes straight to the buyer, so it is saved with what it cost; it takes its room
    // in the hold all the same.
    --cargo_room_;
    Part bought = std::move(trader_offers_[index]);
    trader_offers_.erase(trader_offers_.begin() + static_cast<std::ptrdiff_t>(index));
    return bought;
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
            loadout_.shield_hits = std::max(kMaxShield, stats_.get(PartStat::Shield));
            break;
        case PowerUpKind::Missile:
            loadout_.missile_timer = kMissileSeconds;
            break;
        case PowerUpKind::Bomb:
            loadout_.bombs = std::min(loadout_.bombs + 1, max_bombs());
            break;
        case PowerUpKind::Life:
            lives_ = std::min(lives_ + 1, kMaxLives);
            break;
    }
}

void World::update_power_ups(float dt) {
    const bool can_collect = player_.alive() && !ending();  // the score stands once a mission is won
    for (auto& p : power_ups_) {
        p.age += dt;
        p.pos.y += PowerUp::kFallSpeed * dt;
        p.pos.x = p.anchor_x + std::sin(p.age * 2.0f) * PowerUp::kSway;
        const float reach = player_.spec().hitbox_radius + 6.0f;
        if (can_collect && !p.taken) {
            tractor(p.pos, p.anchor_x, PowerUp::kRadius, dt);
        }
        if (can_collect && !p.taken && circles_overlap(p.pos, PowerUp::kRadius, player_.position(), reach)) {
            p.taken = true;
            effects_.sound(Sound::PowerUp, p.pos.x);
            score_ += 50;
            pickup_flashes_.push_back({p.pos, p.kind, 0.0f});
            apply_power_up(p.kind);
        }
    }
    std::erase_if(power_ups_, [](const PowerUp& p) { return p.taken || p.pos.y > kHeight + 30.0f; });
}

// ---------------------------------------------------------------- effects

void World::explode(Vec2 pos, float size, int sparks, Blast kind) {
    effects_.explode(pos, size, kind);
    for (int i = 0; i < sparks; ++i) {
        const float angle = rng_.range(0.0f, 2.0f * std::numbers::pi_v<float>);
        const float speed = rng_.range(60.0f, 260.0f);
        effects_.spark({pos, from_angle(angle, speed), 0.0f, rng_.range(0.3f, 0.7f), spark_hue(kind)});
    }
}

void World::update_effects(float dt) {
    effects_.update(dt);
    for (auto& f : pickup_flashes_) {
        f.age += dt;
    }
    std::erase_if(pickup_flashes_, [](const PickupFlash& f) { return f.age >= PickupFlash::kLifetime; });
}

// ---------------------------------------------------------------- waves

void World::start_wave(int n) {
    boss_.reset();
    boss_beaten_ = false;
    wave_.boss_defeated = false;
    wave_.number = std::max(n, 1);
    int script_wave = 0;  // which of the script's it is, from 1, or 0 if it has been flown before
    if (mission_) {
        const auto script = mission_->spec->waves;
        const auto acts = mission_->spec->acts;
        int first = 0;
        auto count = static_cast<int>(script.size());
        if (const auto act = static_cast<std::size_t>(mission_->act); mission_repeats(*mission_->spec) && act < acts.size()) {
            first = acts[act].first_wave - 1;
            count = (act + 1 < acts.size() ? acts[act + 1].first_wave - 1 : count) - first;
        }
        const int turn = std::max(wave_.number - mission_->act_wave, 0);
        const MissionWave& scripted = script[static_cast<std::size_t>(first + turn % count)];
        // Each time a repeating script starts over it is a little harder, up to a point.
        wave_.threat = scripted.threat + std::min(turn / count, kMaxRepeatThreat);
        wave_.plan = {wave_.number, scripted.boss, {scripted.groups.begin(), scripted.groups.end()}};
        script_wave = turn < count ? first + turn + 1 : 0;
        const Speech* call = radio_call(mission_->spec->id, script_wave);
        const bool answering = mission_->radio != nullptr && mission_->radio_cue;
        mission_->radio_next = answering ? call : nullptr;
        if (!answering) {
            if (wave_.plan.boss || mission_->radio != mishap_call(mission_->spec->id)) {
                mission_->radio = nullptr;  // only answers and what was said about a mishap are heard out
            }
            say(call);
        }
    } else {
        wave_.threat = wave_.number;
        wave_.plan = make_wave(wave_.number, rng_);
    }
    fit_out_wave(wave_.plan, wave_.threat, rng_);
    wave_.difficulty = difficulty(wave_.threat);
    if (mission_) {
        wave_.difficulty.fire_interval /= mission_->spec->tempo;
    }
    wave_.next_group = 0;
    wave_.calm = false;
    wave_.breather_done = false;
    wave_.phase = wave_.plan.boss ? WavePhase::BossWarning : WavePhase::Intro;
    if (wave_.plan.boss) {
        effects_.sound(Sound::Warning, kWidth * 0.5f);
    }
    const int act = mission_ ? act_starting(*mission_->spec, script_wave) : -1;
    if (act > 0 && act != mission_->act) {
        settle_act(*mission_);
    }
    wave_.act_start = act > 0;
    wave_.intro = act >= 0 || (mission_ && wave_.number == 1) ? kMissionIntroSeconds : kWaveIntroSeconds;
    wave_.banner = wave_.plan.boss ? 0.0f : wave_.intro;
    const bool under_way = brisk() && wave_.intro == kWaveIntroSeconds;
    wave_.timer = wave_.plan.boss ? kBossWarningSeconds : under_way ? kMissionWaveSeconds : wave_.intro;
    if (act > 0) {
        mission_->act = act;
        checkpoint_ = Checkpoint{act, loadout_.weapon_level, loadout_.bombs, player_.thrust_level(), mission_->station, mission_->caught,
                                 std::max(mission_->clock, Lane::kLeastClock), mission_->lights_left};
        if (mission_->quiet_plan() == nullptr) {
            drift_in_power_up();
        }
    }
    if (act >= 0) {
        furnish_act(*mission_);
    }
    if (script_wave > 0) {
        muster(*mission_, script_wave);
    }
}

void World::next_wave() {
    if (mission_ && !mission_repeats(*mission_->spec) &&
        wave_.number >= static_cast<int>(mission_->spec->waves.size())) {
        win_mission();
        return;
    }
    start_wave(wave_.number + 1);
}

void World::update_waves(float dt) {
    WaveState& w = wave_;
    if ((mission_ && mission_->chase.parting > 0.0f) || relay_out()) {
        return;  // the yard is still while the ship ahead puts its crate down, and nobody calls Kane's machines without the relay
    }
    if (mission_ && mission_->quiet_plan() != nullptr && w.phase != WavePhase::Intro) {
        return;  // nobody comes to fight
    }
    w.timer -= dt;
    w.banner = std::max(w.banner - dt, 0.0f);
    const auto left = std::ranges::count_if(enemies_, [](const Enemy& e) { return !e.dead; });
    switch (w.phase) {
        case WavePhase::Intro:
            if (w.timer <= 0.0f) {
                w.phase = WavePhase::Spawning;
                // A script may hold its first formation back; the endless run never does.
                w.timer = w.plan.groups.empty() ? 0.0f : w.plan.groups.front().delay;
            }
            break;
        case WavePhase::Spawning: {
            const auto& groups = w.plan.groups;
            // The last formation has to have come in whole first: a small one is "few" from the start.
            const auto arrived = [](const Enemy& e) {
                return e.dead || (e.targetable() && (!e.stays() || e.pos.y >= e.target_y));
            };
            if (brisk() && !(mission_ && mission_->chase_plan() != nullptr) && w.next_group > 0 && left <= kFewEnemies && std::ranges::all_of(enemies_, arrived)) {
                w.timer = std::min(w.timer, kFewWait);
            }
            while (w.timer <= 0.0f && w.next_group < groups.size()) {
                if (groups[w.next_group].breather && !w.breather_done) {
                    w.phase = WavePhase::Breather;
                    w.timer = kBreatherWait;
                    w.calm = false;
                    return;
                }
                const WaveGroup& g = groups[w.next_group];
                spawn_formation(g.formation, g.x, g.variant, g.elite);
                if (g.formation == Formation::CaptainDrop) {
                    cue(Cue::Captain);
                } else if (g.formation == Formation::SentryPair) {
                    cue(Cue::Sentries);
                }
                ++w.next_group;
                if (w.next_group < groups.size()) {
                    w.timer += groups[w.next_group].delay;
                }
            }
            if (w.next_group >= groups.size()) {
                w.phase = WavePhase::Clearing;
                w.timer = kClearTimeout;
            }
            break;
        }
        case WavePhase::Breather:
            if (!w.calm) {
                if (left == 0 || w.timer <= 0.0f) {
                    // A guaranteed pickup drifts in while the second half lines up.
                    w.calm = true;
                    w.timer = brisk() ? kMissionBreatherSeconds : kBreatherSeconds;
                    drift_in_power_up();
                }
            } else if (w.timer <= 0.0f) {
                w.breather_done = true;
                w.phase = WavePhase::Spawning;
                w.timer = 0.0f;
            }
            break;
        case WavePhase::Clearing: {
            // A breaker or a captain holds the wave up until it is beaten, and so do targets still to be hit at the end of an act.
            const bool held_up = std::ranges::any_of(enemies_, [](const Enemy& e) { return !e.dead && e.stays(); });
            if (mission_ && mission_->targets_wanted() && mission_->ends_act(w.number)) {
                break;
            }
            if (left == 0 || (w.timer <= 0.0f && !held_up)) {
                wave_ended(false);
                next_wave();
                // Some scripts have no breathers. On Normal, where kills drop little, a pickup
                // comes with every other wave of those instead.
                if (challenge_ == Challenge::Normal && mission_ && !mission_won() && !w.plan.boss &&
                    w.number % 2 == 0 && std::ranges::none_of(w.plan.groups, &WaveGroup::breather)) {
                    drift_in_power_up();
                }
            }
            break;
        }
        case WavePhase::BossWarning:
            if (w.timer <= 0.0f) {
                spawn_boss();  // moves the wave on to WavePhase::Boss
            }
            break;
        case WavePhase::Boss:
            w.timer = 0.0f;
            if (!boss_) {
                const bool beaten = boss_beaten_;
                wave_ended(beaten);
                next_wave();
                w.boss_defeated = beaten;
            }
            break;
    }
}

void World::spawn_formation(Formation formation, float x, EnemyVariant variant, bool elite) {
    const std::size_t first = enemies_.size();
    lay_out(formation, x);
    const std::span<Enemy> group = std::span(enemies_).subspan(first);
    if (const VariantSpec* v = variant_spec(variant)) {
        // Every other drone gets a gun; any other variant goes to all of its kind.
        int seen = 0;
        for (Enemy& e : group) {
            if (e.kind == v->kind && e.variant == EnemyVariant::Standard && (variant != EnemyVariant::Gunner || seen++ % 2 == 0)) {
                fit_variant(e, variant);
            }
        }
    }
    if (formation == Formation::LancerPair) {
        // Now that it is known how long their beams burn: they take turns at every difficulty.
        group.back().fire_timer += 0.5f * lancer_cycle(group.back());
    }
    if (elite && !group.empty()) {
        // The toughest of them leads, and of equals the one nearest the middle.
        const auto leads = [x](const Enemy& a, const Enemy& b) {
            return a.spec().hp != b.spec().hp ? a.spec().hp > b.spec().hp : std::abs(a.pos.x - x) < std::abs(b.pos.x - x);
        };
        make_elite(*std::ranges::min_element(group, leads));
    }
}

void World::lay_out(Formation formation, float x) {
    switch (formation) {
        case Formation::DroneColumn: {
            const float phase = random_weave_phase();  // shared, so the column weaves in step
            for (int i = 0; i < 6; ++i) {
                spawn_enemy(EnemyKind::Drone, {x, -30.0f - 44.0f * static_cast<float>(i)}, phase);
            }
            break;
        }
        case Formation::DroneVee: {
            const float phase = random_weave_phase();
            for (int i = -4; i <= 4; ++i) {
                const auto k = static_cast<float>(i);
                spawn_enemy(EnemyKind::Drone, {x + 32.0f * k, -30.0f - 30.0f * std::abs(k)}, phase);
            }
            break;
        }
        case Formation::DroneWall: {
            const float phase = random_weave_phase();
            for (int i = -3; i <= 3; ++i) {
                spawn_enemy(EnemyKind::Drone, {x + 48.0f * static_cast<float>(i), -30.0f}, phase);
            }
            for (int i = -3; i <= 2; ++i) {  // the second row covers the gaps in the first
                spawn_enemy(EnemyKind::Drone, {x + 48.0f * static_cast<float>(i) + 24.0f, -86.0f}, phase);
            }
            break;
        }
        case Formation::DartPair:
            spawn_enemy(EnemyKind::Dart, {x - 22.0f, -30.0f});
            spawn_enemy(EnemyKind::Dart, {x + 22.0f, -60.0f});
            break;
        case Formation::DartSweep: {
            // Staggered upward, so they enter and dive one after another across the screen.
            const bool left_first = rng_.unit() < 0.5f;
            for (int i = 0; i < 8; ++i) {
                const float k = static_cast<float>(left_first ? i : 7 - i) - 3.5f;
                spawn_enemy(EnemyKind::Dart, {x + 56.0f * k, -30.0f - 45.0f * static_cast<float>(i)});
            }
            break;
        }
        case Formation::FighterPair: {
            const float phase = random_weave_phase();
            spawn_enemy(EnemyKind::Fighter, {x - 50.0f, -30.0f}, phase);
            spawn_enemy(EnemyKind::Fighter, {x + 50.0f, -80.0f}, phase);
            break;
        }
        case Formation::FighterTrio: {
            const float phase = random_weave_phase();
            spawn_enemy(EnemyKind::Fighter, {x - 90.0f, -30.0f}, phase);
            spawn_enemy(EnemyKind::Fighter, {x, -75.0f}, phase);
            spawn_enemy(EnemyKind::Fighter, {x + 90.0f, -30.0f}, phase);
            break;
        }
        case Formation::TankEscort: {
            spawn_enemy(EnemyKind::Tank, {x, -50.0f});
            const float phase = random_weave_phase();
            for (const float side : {-70.0f, 70.0f}) {
                spawn_enemy(EnemyKind::Drone, {x + side, -30.0f}, phase);
                spawn_enemy(EnemyKind::Drone, {x + side, -74.0f}, phase);
                spawn_enemy(EnemyKind::Drone, {x + side, -118.0f}, phase);
            }
            break;
        }
        case Formation::TankPair:
            spawn_enemy(EnemyKind::Tank, {x - 90.0f, -50.0f});
            spawn_enemy(EnemyKind::Tank, {x + 90.0f, -110.0f});
            break;
        case Formation::SplitterDrop:
            spawn_enemy(EnemyKind::Splitter, {x - 50.0f, -40.0f});
            spawn_enemy(EnemyKind::Splitter, {x + 50.0f, -90.0f});
            break;
        case Formation::SowerRun: {
            // One from each side, at different heights; they ignore x and cross the whole field.
            const bool left_high = rng_.unit() < 0.5f;
            spawn_enemy(EnemyKind::Sower, {-30.0f, left_high ? 150.0f : 250.0f});
            spawn_enemy(EnemyKind::Sower, {kWidth + 30.0f, left_high ? 250.0f : 150.0f});
            break;
        }
        case Formation::WardenScreen: {
            // A warden with two fighters tucked in behind its shield. They share its descent and
            // its strafe, so they stay covered until the fighters peel off.
            const float phase = random_weave_phase();
            spawn_enemy(EnemyKind::Warden, {x, -40.0f}, phase);
            const float station = rng_.range(200.0f, 250.0f);
            enemies_.back().target_y = station;
            for (const float side : {-kWardenEscortOffset, kWardenEscortOffset}) {
                spawn_enemy(EnemyKind::Fighter, {x + side, -40.0f - kWardenEscortGap}, phase);
                Enemy& f = enemies_.back();
                f.vel.y = 70.0f;  // the warden's pace
                f.target_y = station - kWardenEscortGap;
            }
            break;
        }
        case Formation::LancerPair: {
            // They park on one line, so they start their cycles together. spawn_formation then has
            // the second run half a cycle behind.
            const float station = rng_.range(120.0f, 190.0f);
            spawn_enemy(EnemyKind::Lancer, {x - 110.0f, -40.0f});
            enemies_.back().target_y = station;
            spawn_enemy(EnemyKind::Lancer, {x + 110.0f, -40.0f});
            enemies_.back().target_y = station;
            break;
        }
        case Formation::DroneSwarm: {
            const float phase = random_weave_phase();
            for (int i = 0; i < 5; ++i) {
                for (const float side : {-72.0f, 0.0f, 72.0f}) {
                    // The middle column swings against the other two.
                    const float own = side == 0.0f ? std::numbers::pi_v<float> - phase : phase;
                    spawn_enemy(EnemyKind::Drone, {x + side, -30.0f - 44.0f * static_cast<float>(i)}, own);
                }
            }
            break;
        }
        case Formation::DroneCross: {
            // At different heights, so the two lines pass each other. They ignore x.
            const float left_y = rng_.unit() < 0.5f ? 230.0f : 380.0f;
            for (const float side : {-1.0f, 1.0f}) {
                const float phase = random_weave_phase();
                for (int i = 0; i < 5; ++i) {
                    const float out = kInboundStart + 48.0f * static_cast<float>(i);
                    spawn_enemy(EnemyKind::Drone,
                                {side < 0.0f ? -out : kWidth + out, side < 0.0f ? left_y : 610.0f - left_y}, phase);
                    Enemy& e = enemies_.back();
                    e.vel = {-side * 100.0f, 0.0f};
                    e.facing = heading_of(e.vel);
                    e.inbound = i == 0;  // one warning for the line
                }
            }
            break;
        }
        case Formation::DartAmbush:
            // Two from each side, low down: behind a ship that is anywhere but at the bottom.
            for (const float side : {-1.0f, 1.0f}) {
                for (int i = 0; i < 2; ++i) {
                    const auto k = static_cast<float>(i);
                    spawn_enemy(EnemyKind::Dart, {side < 0.0f ? -30.0f : kWidth + 30.0f, kHeight - 170.0f - 90.0f * k});
                    Enemy& e = enemies_.back();
                    e.vel = {};
                    e.facing = heading_of({-side, 0.0f});
                    e.fire_timer = kAmbushWarnSeconds + 0.6f * k;
                    e.rising = e.inbound = true;
                }
            }
            break;
        case Formation::FighterFlank:
            for (const float side : {-1.0f, 1.0f}) {
                spawn_enemy(EnemyKind::Fighter, {side < 0.0f ? -kInboundStart : kWidth + kInboundStart, kHeight * 0.4f});
                Enemy& e = enemies_.back();
                e.vel = {-side * 140.0f, 0.0f};
                e.facing = heading_of(e.vel);
                e.inbound = true;
                fit_variant(e, EnemyVariant::Flanker);
            }
            break;
        case Formation::RaidPair:
            for (const float side : {-1.0f, 1.0f}) {  // which is also the side of the gun it works from
                const bool left = x < kWidth * 0.5f;
                const float far = 30.0f + (left ? 1.0f - side : 1.0f + side) * 22.0f;  // one behind the other
                spawn_enemy(EnemyKind::Raider, {left ? -far : kWidth + far, kRaiderEntryY + side * 26.0f}, side);
            }
            break;
        case Formation::BreakerDrop: spawn_enemy(EnemyKind::Breaker, {x, -60.0f}); break;
        case Formation::CaptainDrop: spawn_enemy(EnemyKind::Captain, {x, -60.0f}); break;
        case Formation::RiveterCrew:
            for (const float side : {-1.0f, 0.0f, 1.0f}) {  // which is also where round the ship it wants to be
                const bool above = side == 0.0f;
                spawn_enemy(EnemyKind::Riveter, {above ? x : x + side * (kWidth * 0.5f + 60.0f), above ? -40.0f : 260.0f}, side);
                enemies_.back().vel = {-side * kRiveterSpeed, above ? kRiveterSpeed : 0.0f};
                enemies_.back().inbound = !above;
            }
            break;
        case Formation::SentryPair:
            for (const float side : {-1.0f, 1.0f}) {
                spawn_enemy(EnemyKind::Sentry, {x + side * 165.0f, -60.0f}, side);
            }
            enemies_.back().fire_timer *= 1.5f;  // they take turns to fire
            break;
        case Formation::ThiefPair:
            for (const float side : {-1.0f, 1.0f}) {  // which is also the side of the ring it works from
                const bool left = x < kWidth * 0.5f;
                const float far = 30.0f + (left ? 1.0f - side : 1.0f + side) * 24.0f;
                spawn_enemy(EnemyKind::Thief, {left ? -far : kWidth + far, kThiefEntryY + side * 26.0f}, side);
            }
            break;
        case Formation::StrikeGroup: {
            const float phase = random_weave_phase();
            for (int i = -2; i <= 2; ++i) {
                const auto k = static_cast<float>(i);
                spawn_enemy(EnemyKind::Drone, {x + 32.0f * k, -30.0f - 30.0f * std::abs(k)}, phase);
            }
            spawn_enemy(EnemyKind::Tank, {x, -160.0f});
            for (const float side : {-110.0f, 110.0f}) {
                spawn_enemy(EnemyKind::Fighter, {x + side, -120.0f}, phase);
            }
            break;
        }
    }
}

// ---------------------------------------------------------------- missions

void World::update_mission(float dt, bool skip) {
    if (!mission_ || run_finished_) {
        return;
    }
    MissionState& m = *mission_;
    // What is in the air keeps moving after the mission is decided.
    m.station.flash = std::max(m.station.flash - dt, 0.0f);
    m.radio_age += dt;
    if (m.radio_age >= m.radio_seconds) {
        m.radio = nullptr;
        say(std::exchange(m.radio_next, nullptr));
    }
    drift_traffic(m, dt);
    update_squad(m, dt);
    update_targets(m, dt);
    update_show(m, dt);
    update_overdrive(m, dt);
    update_patches(m, dt);
    if (m.roll_plan() != nullptr) {
        drift_recorders(m, dt);
    }
    if (m.weld_plan() != nullptr) {
        drift_yard(m, dt);
    }
    if (m.tow_plan() != nullptr) {
        drift_tow(m, dt);
    }
    if (m.convoy_plan() != nullptr) {
        fly_freighters(m, dt);
    }
    if (m.quiet_plan() != nullptr) {
        update_quiet(m, skip, dt);
    }
    if (m.spec->kind == MissionKind::Hold) {
        drift_rings(m, dt);
    } else if (m.spec->kind == MissionKind::Race) {
        update_lane(m, dt);
    }
    if (game_over_timer_ > 0.0f) {
        return;
    }
    if (m.outcome == MissionState::Outcome::Won) {
        player_.make_invulnerable(MissionState::kWonGrace);
        m.won_timer -= dt;
        if (skip && m.won_age() >= MissionState::kSkipAfter) {
            m.won_timer = 0.0f;
        }
        if (m.won_timer <= 0.0f) {
            if (auto_restart_) {
                start_run();
            } else {
                run_finished_ = true;
            }
        }
        return;
    }
    switch (m.spec->kind) {
        case MissionKind::Waves:
        case MissionKind::Boss: break;  // the end of the script wins these
        case MissionKind::Defend:
            if (m.weld_plan() != nullptr) {
                update_yard(m, dt);
            } else {
                update_station(m, dt);
            }
            break;
        case MissionKind::Hold: update_rings(m, dt); break;
        case MissionKind::Catch:
            if (m.roll_plan() != nullptr) {
                update_roll_call(m, dt);
            } else {
                update_parcels(m, dt);
            }
            break;
        case MissionKind::Quiet: break;  // update_quiet does
        case MissionKind::Race: break;  // update_lane does it all
        case MissionKind::Tow: update_tow(m, dt); break;
        case MissionKind::Escort: update_convoy(m, dt); break;
        case MissionKind::Crack: update_relay(m, dt); break;
    }
}

void World::hurt_station(Station& s, int damage) {
    s.hp = std::max(s.hp - damage, 0);
    s.flash = Station::kFlashSeconds;
    effects_.sound(Sound::Station, kWidth * 0.5f);
}

const Enemy* World::gun_target(const Station::Gun& gun) const {
    const Enemy* best = nullptr;
    float best_rank = 0.0f;
    for (const Enemy& e : enemies_) {
        if (e.dead || !e.targetable() || e.kind == EnemyKind::Raider) {
            continue;  // raiders keep under its barrels: those are the ship's to deal with
        }
        const Vec2 to = e.pos - gun.pos;
        const bool breaker = e.kind == EnemyKind::Breaker;
        const bool in_reach = breaker ? std::abs(to.x) < Station::Gun::kBreakerLane
                                      : to.length() < Station::Gun::kReach && to.y < 0.0f &&
                                            std::abs(to.x) < -to.y * std::tan(Station::Gun::kArcDeg * kDegToRad);
        if (!in_reach) {
            continue;
        }
        // A breaker first, since little else can stop it, then whatever is closest.
        const float rank = (breaker ? 10'000.0f : 5'000.0f) - to.length();
        if (best == nullptr || rank > best_rank) {
            best = &e;
            best_rank = rank;
        }
    }
    return best;
}

void World::update_station_guns(MissionState& m, float dt) {
    Station& s = m.station;
    bool at_work = m.act > 0 && m.spec->gun_seconds > 0.0f;  // she starts on the first one with the second act
    for (std::size_t i = 0; i < s.guns.size(); ++i) {
        Station::Gun& gun = s.guns[i];
        gun.flash = std::max(gun.flash - dt, 0.0f);
        if (!gun.on()) {
            if (at_work && !gun.held) {
                gun.mended = std::min(gun.mended + dt / m.spec->gun_seconds, 1.0f);
                if (gun.on()) {
                    gun.flash = 0.6f;
                    effects_.sound(Sound::Gate, gun.pos.x);
                    s.hp = std::min(s.hp + Station::Gun::kRepair, s.max_hp);
                    rumble({0.2f, 0.5f, 0.2f});
                    for (int k = 0; k < 10; ++k) {
                        effects_.spark({gun.pos, {rng_.range(-120.0f, 120.0f), rng_.range(-160.0f, -30.0f)}, 0.0f, 0.5f});
                    }
                    say(gun_call(m.spec->id, static_cast<int>(i)));
                }
            }
            at_work = false;  // one at a time
            continue;
        }
        const Enemy* target = gun_target(gun);
        const Vec2 aim = target != nullptr ? (target->pos + target->vel * 0.25f - gun.pos).normalized() : Vec2{0.0f, -1.0f};
        gun.facing = turn_towards(gun.facing, heading_of(aim), Station::Gun::kTurnRate * dt);
        gun.cooldown = std::max(gun.cooldown - dt, 0.0f);
        const Vec2 ahead{std::sin(gun.facing), -std::cos(gun.facing)};
        if (target == nullptr || gun.held || gun.cooldown > 0.0f || ahead.x * aim.x + ahead.y * aim.y < 0.99f) {
            continue;
        }
        gun.cooldown = Station::Gun::kFireSeconds;
        gun.flash = 0.1f;
        effects_.sound(Sound::Flak, gun.pos.x, 0.4f, 0.85f);
        for (const float side : {-5.0f, 5.0f}) {
            Bullet b;
            b.kind = BulletKind::Flak;
            b.pos = gun.pos + ahead * 24.0f + Vec2{-ahead.y, ahead.x} * side;
            b.vel = ahead * Station::Gun::kShotSpeed;
            b.radius = 5.0f;
            b.damage = Station::Gun::kDamage * wave_.difficulty.enemy_hp;
            b.station = true;
            b.charges_special = false;
            bullets_.push_back(b);
        }
    }
}

void World::update_station(MissionState& m, float dt) {
    Station& s = m.station;
    const auto hurt = [&](int damage) { hurt_station(s, damage); };
    update_station_guns(m, dt);
    for (auto& b : bullets_) {
        if (!b.dead && !b.from_player() && Station::touches(b.pos, b.radius)) {
            b.dead = true;
            effects_.hit(b);
            effects_.spark({b.pos, {rng_.range(-60.0f, 60.0f), -60.0f}, 0.0f, 0.3f});
            hurt(1);
        }
    }
    for (auto& e : enemies_) {
        if (!e.dead && Station::touches(e.pos, e.radius())) {
            e.dead = true;  // it crashes into the station: no score, no drops
            explode(e.pos, e.radius() * 3.0f, 12);
            // The bigger it is, the worse: 1 for a mine or dart, 5 for a tank, 3 for the rest.
            hurt(1 + static_cast<int>(e.radius()) / 16 * 2);
        }
    }
    if (s.hp <= 0) {
        for (const float x : {-110.0f, -40.0f, 35.0f, 115.0f}) {
            explode({kWidth * 0.5f + x, kHeight - 24.0f}, 130.0f, 14);
        }
        rumble({1.0f, 0.8f, 0.6f});
        lose_mission(MissionState::Loss::StationLost);
    }
    m.bonus_missed =
        m.bonus_missed || static_cast<float>(s.hp) < static_cast<float>(s.max_hp) * MissionBonus::kStationLeft;
}

Vec2 World::tow_course(float turn) {
    // Round the whole field, a little higher and lower each time.
    constexpr float kWide = 214.0f;
    const float tall = 190.0f + 15.0f * std::sin(0.37f * turn);
    return {kWidth * 0.5f - kWide * std::cos(turn), kTowMiddle + tall * std::sin(turn)};
}

void World::tow(MissionState& m, HoldRing& ring, float dt) {
    // The hauler drives, and the ring goes where the rope pulls it: never the other way round.
    ring.age += dt;
    Hauler& h = *m.hauler;
    const Vec2 before = h.pos;
    float way = Hauler::kTowSpeed * dt;
    if (h.turn == 0.0f) {  // down the left side to where its round begins
        const float straight = std::min(way, kTowMiddle - h.pos.y);
        h.pos.y += straight;
        way -= straight;
    }
    if (way > 0.0f) {
        constexpr float kStep = 0.01f;
        h.turn += kStep * way / (tow_course(h.turn + kStep) - tow_course(h.turn)).length();
        h.pos = tow_course(h.turn);
    }
    if (dt > 0.0f) {
        h.heading = heading_of(h.pos - before) / kDegToRad;
    }
    const Vec2 pull = h.hook() - ring.pos;
    if (const float length = pull.length(); length > HoldRing::kTowRope) {
        ring.pos += pull * ((length - HoldRing::kTowRope) / length);
    }
}

void World::drift_rings(MissionState& m, float dt) {
    float side = 1.0f;
    for (HoldRing& ring : m.rings) {
        if (ring.leaving > 0.0f) {
            // Dropping out of the bottom, for whoever fetches them.
            ring.leaving += 160.0f * dt;
            ring.pos.y += ring.leaving * dt;
        } else if (ring.towed) {
            tow(m, ring, dt);
        } else {
            ring.age += dt;
            const float late = 1.0f - std::min(ring.age / kRingArriveSeconds, 1.0f);
            ring.pos.x = ring.anchor.x + std::sin((ring.age - kRingArriveSeconds) * 0.35f) * HoldRing::kSway * side;
            ring.pos.y = ring.anchor.y - (ring.anchor.y + 110.0f) * late * late;
        }
        side = -side;  // they drift apart and together
    }
    std::erase_if(m.rings, [](const HoldRing& ring) { return ring.pos.y > kHeight + 110.0f; });
}

void World::update_rings(MissionState& m, float dt) {
    bool done = !m.rings.empty();
    for (HoldRing& ring : m.rings) {
        const bool here = ring.leaving <= 0.0f && player_.alive() && (player_.position() - ring.pos).length() < HoldRing::kRadius;
        ring.occupied = here && ring.held < ring.need;
        if (ring.leaving > 0.0f || ring.full) {
            continue;
        }
        ring.turned = wrap(ring.turned + (ring.occupied ? HoldRing::kPumpTurn : HoldRing::kIdleTurn) * dt, 360.0f);
        if (ring.occupied) {
            ring.held += dt;
        } else if (!ring.sealed && ring.held < ring.need) {
            ring.held = std::max(ring.held - HoldRing::kDrainRate * dt, 0.0f);
        }
        if (ring.held >= ring.need) {
            ring.held = ring.need;
            ring.full = true;
            ring.occupied = false;
            explode(ring.pos, ring.sealed ? 70.0f : 120.0f, 16, Blast::Refuel);
            if (!ring.sealed) {
                rumble({0.3f, 0.5f, 0.2f});
            }
            ring.sealed = true;
        }
        done = done && ring.full;
    }
    if (done) {
        next_act();
    }
}

void World::drift_traffic(MissionState& m, float dt) {
    for (Courier& r : m.couriers) {
        r.pos.x += r.direction * Courier::kSpeed * dt;
        r.flash = std::max(r.flash - dt, 0.0f);
    }
    std::erase_if(m.couriers, [](const Courier& r) { return r.hp <= 0 || r.pos.x < -60.0f || r.pos.x > kWidth + 60.0f; });
    if (m.hauler && m.spec->kind == MissionKind::Catch) {
        m.hauler->pos.x += Hauler::kSpeed * dt;
        m.hauler->pos.y = Hauler::kHeight + std::sin(run_time() * 0.6f) * 8.0f;
        m.hauler->flash = std::max(m.hauler->flash - dt, 0.0f);
    }
    for (Parcel& t : m.parcels) {
        t.age += dt;
        t.pos.y += (t.fuse > 0.0f ? Parcel::kBurnFall : Parcel::kFallSpeed) * dt;
        t.anchor_x = std::clamp(t.anchor_x + t.drift * dt, 30.0f, kWidth - 30.0f);
        t.pos.x = t.anchor_x + std::sin(t.age * 2.1f) * Parcel::kSway;
        if (t.fuse > 0.0f && (t.fuse -= dt) <= 0.0f) {
            t.taken = true;  // burnt up
            explode(t.pos, 26.0f, 5, Blast::Fire);
        }
    }
    std::erase_if(m.parcels, [](const Parcel& t) { return t.taken || t.pos.y > kHeight + 20.0f; });
}

void World::send_hunters(int count, bool from_left) {
    for (int i = 0; i < count; ++i) {
        // Every other one comes from ahead of what they are after.
        const bool left = (i % 2 == 0) == from_left;
        const auto k = static_cast<float>(i);
        const float place = count > 1 ? (2.0f * k / static_cast<float>(count - 1) - 1.0f) * (count > 2 ? 1.3f : 1.0f) : 0.0f;
        spawn_enemy(EnemyKind::Raider, {left ? -30.0f - 14.0f * k : kWidth + 30.0f + 14.0f * k, 250.0f + 34.0f * k}, place);
    }
}

void World::launch_couriers(MissionState& m, const CourierRun& run) {
    const bool first_of_all = m.act == 0 && m.launches == 0;
    ++m.launches;
    m.courier_timer += run.gap;
    // Each draw is its own statement, so every compiler makes them in this order.
    const float way = rng_.unit() < 0.5f ? 1.0f : -1.0f;
    for (int i = 0; i < run.abreast; ++i) {
        Courier r;
        r.direction = i % 2 == 0 ? way : -way;
        r.pos.x = r.direction > 0.0f ? -40.0f : kWidth + 40.0f;
        const float high = rng_.range(200.0f, 225.0f);  // below the radio
        r.pos.y = high + 80.0f * static_cast<float>(i);
        r.gift_at = std::min(static_cast<int>(rng_.unit() * static_cast<float>(Courier::kThrows)), Courier::kThrows - 1);
        m.couriers.push_back(r);
    }
    if (!first_of_all) {
        send_hunters(run.hunters + (m.launches * 2 > run.launches ? 1 : 0), way > 0.0f);
    }
}

void World::lose_courier(MissionState& m, Courier& r) {
    r.hp = 0;
    explode(r.pos, 100.0f, 24);
    rumble({0.6f, 0.5f, 0.3f});
    if (!m.bonus_missed) {
        say(mishap_call(m.spec->id));
    }
    m.bonus_missed = true;
    // All that was still aboard comes down at once, on fire.
    for (; r.thrown < Courier::kThrows; ++r.thrown) {
        if (r.thrown == r.gift_at) {
            continue;
        }
        Parcel parcel;
        parcel.pos = r.pos;
        parcel.anchor_x = r.pos.x;
        parcel.drift = rng_.range(-75.0f, 75.0f);
        parcel.fuse = Parcel::kBurnSeconds;
        m.parcels.push_back(parcel);
    }
}

void World::throw_from_hauler(MissionState& m) {
    Hauler& h = *m.hauler;
    const int order = m.spec->couriers[static_cast<std::size_t>(m.act)].order;
    const int all = order * Hauler::kGiftEvery / (Hauler::kGiftEvery - 1);
    const float next = 40.0f + (kWidth - 80.0f) * static_cast<float>(h.thrown) / static_cast<float>(std::max(all - 1, 1));
    if (h.parcels <= 0 || h.pos.x < next) {
        return;
    }
    Parcel parcel;
    parcel.gift = h.thrown % Hauler::kGiftEvery == Hauler::kGiftEvery / 2;
    parcel.pos = h.pos + Vec2{rng_.range(-50.0f, 50.0f), 30.0f};
    parcel.anchor_x = parcel.pos.x;
    // Tossed far enough to be chased.
    const float land = std::clamp(h.pos.x + rng_.range(-230.0f, 230.0f), 50.0f, kWidth - 50.0f);
    parcel.drift = (land - parcel.pos.x) / 5.5f;
    m.parcels.push_back(parcel);
    ++h.thrown;
    h.parcels -= parcel.gift ? 0 : 1;
}

void World::set_off(Parcel& gift) {
    gift.taken = true;
    explode(gift.pos, Parcel::kBlastRadius * 1.5f, 18, Blast::Fire);
    rumble({0.3f, 0.3f, 0.12f});
    for (Enemy& e : enemies_) {
        if (!e.dead && e.targetable() && circles_overlap(gift.pos, Parcel::kBlastRadius, e.pos, e.radius())) {
            damage_enemy(e, Parcel::kBlastDamage * wave_.difficulty.enemy_hp);
        }
    }
    for (Parcel& t : mission_->parcels) {  // one sets off the next
        if (t.gift && !t.taken && circles_overlap(gift.pos, Parcel::kBlastRadius, t.pos, Parcel::kRadius)) {
            set_off(t);
        }
    }
}

void World::update_parcels(MissionState& m, float dt) {
    const CourierRun& run = m.spec->couriers[static_cast<std::size_t>(m.act)];
    m.courier_timer -= dt;
    if (m.hauler) {
        Hauler& h = *m.hauler;
        if (h.hp <= 0) {
            for (const Vec2 at : {Vec2{-55.0f, 0.0f}, Vec2{0.0f, 10.0f}, Vec2{55.0f, -5.0f}}) {
                explode(h.pos + at, 130.0f, 18);
            }
            rumble({1.0f, 0.8f, 0.6f});
            m.hauler.reset();
            lose_mission(MissionState::Loss::OrderLost);
            return;
        }
        throw_from_hauler(m);
        if (m.courier_timer <= 0.0f && h.pos.x < kWidth - 90.0f) {
            m.courier_timer += MissionState::kHunterGap;
            ++m.launches;
            send_hunters(std::min(2 + m.launches / 4, 4), m.launches % 2 == 0);
        }
    } else if (m.launches < run.launches && m.courier_timer <= 0.0f) {
        launch_couriers(m, run);
    }
    for (Courier& r : m.couriers) {
        // Its throws are spread evenly across the field, clear of the edges.
        const float flown = r.direction > 0.0f ? r.pos.x : kWidth - r.pos.x;
        const float next = 60.0f + (kWidth - 120.0f) * static_cast<float>(r.thrown) / static_cast<float>(Courier::kThrows - 1);
        if (r.hp > 0 && r.thrown < Courier::kThrows && flown >= next) {
            Parcel parcel;
            parcel.pos = r.pos + Vec2{0.0f, 18.0f};
            parcel.anchor_x = parcel.pos.x;
            parcel.gift = r.thrown == r.gift_at;
            m.parcels.push_back(parcel);
            ++r.thrown;
        }
    }
    for (Parcel& t : m.parcels) {
        if (!player_.alive() || t.taken) {
            continue;
        }
        if (!t.gift) {
            tractor(t.pos, t.anchor_x, Parcel::kRadius, dt);
        }
        if (!circles_overlap(t.pos, Parcel::kRadius, player_.position(), player_.spec().hitbox_radius + 8.0f)) {
            continue;
        }
        t.taken = true;
        if (t.gift) {
            m.caught = std::max(m.caught - 1, 0);  // it burns one you had
            explode(t.pos, 40.0f, 10, Blast::Fire);
            rumble({0.4f, 0.4f, 0.15f});
        } else {
            effects_.sound(Sound::Catch, t.pos.x);
            if (++m.caught > m.most_caught) {
                m.most_caught = m.caught;
                score_ += 50;
                earn_salvage(1);
            }
            effects_.spark({t.pos, {-40.0f, -70.0f}, 0.0f, 0.35f});
            effects_.spark({t.pos, {40.0f, -70.0f}, 0.0f, 0.35f});
        }
    }
    std::erase_if(m.parcels, [](const Parcel& t) { return t.taken; });
    const bool last_run = static_cast<std::size_t>(m.act) + 1 >= m.spec->couriers.size();
    if (m.caught >= m.spec->parcels_needed && !m.order_pending()) {
        win_mission();
    } else if (m.caught + m.parcels_left() < m.spec->parcels_needed) {
        lose_mission(MissionState::Loss::OutOfParcels);
    } else if (!last_run && !m.hauler && m.launches >= run.launches && m.couriers.empty()) {
        next_act();  // the last of what they threw is still falling
    }
}

float World::beaten_age() const { return static_cast<float>(ticks_ - beaten_at_.value_or(ticks_)) * static_cast<float>(kTickSeconds); }

bool World::fanfare() const { return beaten_at_ && beaten_age() < kFanfareSeconds; }

Music World::music() const {
    if (mission_won()) {
        return beaten_age() < kJingleSeconds ? Music::None : Music::Victory;
    }
    if (game_over()) {
        const bool rings = !run_finished_ && kGameOverDelay - game_over_timer_ < kJingleSeconds;
        return rings ? Music::None : Music::Defeat;
    }
    if (boss_) {
        return Music::Boss;
    }
    if (wave_.phase == WavePhase::BossWarning) {
        return Music::BossWarning;
    }
    if (fanfare()) {
        return beaten_age() < kJingleSeconds ? Music::None : Music::Victory;
    }
    if (const Quiet* q = quiet()) {
        return q->stopped > 0.0f ? Music::None : Music::Hangar;  // no drums out there, and nothing at all over his calls
    }
    return Music::Flight;
}

void World::win_mission() {
    MissionState& m = *mission_;
    if (m.outcome != MissionState::Outcome::Flying) {
        return;
    }
    m.outcome = MissionState::Outcome::Won;
    effects_.sound(Sound::Won, kWidth * 0.5f);
    if (!fanfare()) {
        beaten_at_ = ticks_;
    }
    m.radio = m.radio_next = nullptr;
    m.won_timer = MissionState::kWonSeconds;
    m.seconds = static_cast<int>(run_time());
    m.hull_left = player_.hp();
    specials_.lance_hold = 0.0f;  // a shot being charged is let go
    player_.make_invulnerable(MissionState::kWonGrace);  // renewed each tick: nothing can go wrong now
    // Whatever is left of the script goes with it, for no score.
    clear_enemy_shots();
    for (auto* list : {&enemies_, &births_}) {
        for (Enemy& e : *list) {
            if (!e.dead) {
                e.dead = true;
                explode(e.pos, e.radius() * 3.0f, 8);
            }
        }
    }
    std::erase_if(bullets_, [](const Bullet& b) { return b.dead; });
    std::erase_if(enemies_, [](const Enemy& e) { return e.dead; });
    births_.clear();
    m.parcels.clear();
    m.targets.clear();
    m.lights.clear();
    m.patches.clear();
    m.roll.recorders.clear();
    m.yard.loose.clear();
    m.yard.carried.reset();
    m.tow.hazards.clear();
    m.bonus_missed = m.bonus_missed || m.overdrive.surges < m.spec->overdrive.surges;
    earn_xp(m.spec->xp);
    earn_salvage(m.spec->salvage);
    if (!m.spec->bonus.text.empty() && !m.bonus_missed && !m.retried) {
        m.bonus_won = true;
        earn_salvage(m.spec->bonus.salvage);
    }
    if (!loot_) {
        return;
    }
    // The mission's own reward and the crates still falling come aboard, the best first in case
    // the hold fills up.
    std::vector<Part> haul{roll_part(loot_rng_, wave_.threat + 2, 1, Rarity::Tuned, stats_.get(PartStat::ItemFind))};
    for (const Crate& c : crates_) {
        if (!c.taken) {
            haul.push_back(c.part);
        }
    }
    crates_.clear();
    std::ranges::stable_sort(haul, [](const Part& a, const Part& b) {
        return a.rarity != b.rarity ? a.rarity > b.rarity : a.level > b.level;
    });
    for (const Part& part : haul) {
        if (cargo_full()) {
            ++parts_left_behind_;
        } else {
            found_.push_back(part);
            found_notices_.push_back({part});
        }
    }
}

void World::fly_home(const MissionState& m, float dt) {
    const float age = m.won_age();
    if (age >= MissionState::kBurnAt) {
        player_.fly_off(dt);
        return;
    }
    // From wherever it was, it comes to where the whole of it is seen leaving, and drops back a little
    // just before it goes.
    constexpr float kMargin = 110.0f;
    const Vec2 at = player_.position();
    if (m.spec->kind == MissionKind::Race && m.spec->heats.empty() && m.spec->chases.empty()) {
        player_.coast_to({at.x, std::min(at.y, 130.0f)}, 0.0f, dt);  // through the doors already, and never back
        return;
    }
    Vec2 hold{std::clamp(at.x, kMargin, kWidth - kMargin), std::clamp(at.y, kHeight * 0.6f, kHeight * 0.8f)};
    if (age > MissionState::kBurnAt - 0.4f) {
        hold.y = at.y + 45.0f;
    }
    // Left, right and left again.
    constexpr float kWaggles = 1.5f;
    const float t = (age - MissionState::kWaggleAt) / (MissionState::kBurnAt - 0.2f - MissionState::kWaggleAt);
    const float roll = t > 0.0f && t < 1.0f ? -std::sin(t * kWaggles * 2.0f * std::numbers::pi_v<float>) : 0.0f;
    player_.coast_to(hold, roll, dt);
}

void World::lose_mission(MissionState::Loss loss) {
    if (mission_->outcome != MissionState::Outcome::Flying) {
        return;
    }
    mission_->outcome = MissionState::Outcome::Lost;
    effects_.sound(Sound::Lost, kWidth * 0.5f);
    mission_->radio = mission_->radio_next = nullptr;
    mission_->loss = loss;
    mission_->relay.waves.clear();  // or it would hang there
    specials_.lance_hold = 0.0f;  // a shot being charged is let go
    mission_->seconds = static_cast<int>(run_time());
    game_over_timer_ = kGameOverDelay;
}

}  // namespace shooter
