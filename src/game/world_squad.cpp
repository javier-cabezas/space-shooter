// Who flies beside the ship, Wren's painted targets and the lights of Kane's show.

#include <algorithm>
#include <cmath>
#include <functional>
#include <span>

#include "game/story.hpp"
#include "game/world.hpp"

namespace shooter {

namespace {

constexpr float kStickClear = 30.0f;  // the squadron keeps this far from the sides

/// Where each of them is when there is nothing to do, from the middle of the field.
constexpr std::array<float, 3> kSlots{-150.0f, 150.0f, 0.0f};

float slot_x(Wing who) { return World::kWidth * 0.5f + kSlots[static_cast<std::size_t>(who)]; }

/// The small and quick ones, which break up on Bear's shield.
bool light_enemy(const Enemy& e) { return e.minion || e.kind == EnemyKind::Drone || e.kind == EnemyKind::Dart || e.kind == EnemyKind::Mine; }

}  // namespace

bool World::cue(Cue c) {
    static_assert(static_cast<std::size_t>(Cue::MinesOpened) < decltype(MissionState::said){}.size());  // the last of them
    const auto bit = static_cast<std::size_t>(c);
    if (!mission_ || mission_->said.test(bit) || ending()) {
        return false;
    }
    mission_->said.set(bit);
    if (const Speech* line = cue_call(mission_->spec->id, c)) {
        say(line);
        mission_->radio_cue = true;
        return true;
    }
    return false;
}

bool World::aside(Cue c) { return mission_ && mission_->radio == nullptr && cue(c); }

void World::muster(MissionState& m, int wave) {
    for (const Wing who : {Wing::Tanaka, Wing::Bear, Wing::Hale}) {
        const bool due = std::ranges::any_of(
            m.spec->squad, [&](const WingPlan& p) { return p.who == who && wave >= p.first_wave && wave <= p.last_wave; });
        const auto here = std::ranges::find_if(m.squad, [who](const Wingman& w) { return w.who == who && !w.leaving; });
        if (due && here == m.squad.end()) {
            std::erase_if(m.squad, [who](const Wingman& w) { return w.who == who; });  // back before it was out of sight
            Wingman w;
            w.who = who;
            w.pos = {slot_x(who), kHeight + 70.0f};
            m.squad.push_back(w);
        } else if (!due && here != m.squad.end()) {
            here->leaving = true;
        }
    }
    if (const ActTask& task = m.task(); task.lights > 0) {
        // In pairs, one to each side, the first ones highest up.
        const int first = m.spec->acts[static_cast<std::size_t>(m.act)].first_wave;
        const int pair = wave - first;
        for (int i = 2 * pair; i < std::min(2 * pair + 2, task.lights); ++i) {
            ShowLight light;
            const bool left = i % 2 == 0;
            light.home = {left ? ShowLight::kInset : kWidth - ShowLight::kInset, 210.0f + 130.0f * static_cast<float>(pair) + (left ? 0.0f : 45.0f)};
            light.pos = light.pool = {light.home.x, -40.0f};
            light.hp = light.max_hp = ShowLight::kHp * wave_.difficulty.enemy_hp;
            m.lights.push_back(light);
        }
    }
}

void World::settle_act(MissionState& m) {
    const ActTask& task = m.task();
    if (task.contest) {
        const Wingman* tanaka = m.wingman(Wing::Tanaka);
        const bool won = tanaka == nullptr || m.own_kills > tanaka->kills;
        m.bonus_missed = m.bonus_missed || !won;
        cue(won ? Cue::CountWon : Cue::CountLost);
    }
    if (task.lights > 0) {
        m.lights_left = std::max(task.lights - m.lights_out, 0);
        m.bonus_missed = m.bonus_missed || m.lights_left > 0;
        for (ShowLight& light : m.lights) {
            light.leaving = true;
        }
        if (m.lights_left > 0) {
            cue(Cue::LightsLeft);
        }
    }
}

// ---------------------------------------------------------------- the squadron

void World::update_squad(MissionState& m, float dt) {
    const bool flying = m.outcome == MissionState::Outcome::Flying;
    const bool off_home = m.outcome == MissionState::Outcome::Won && m.won_age() >= MissionState::kBurnAt;
    for (Wingman& w : m.squad) {
        w.age += dt;
        w.flash = std::max(w.flash - dt, 0.0f);
        w.shield_flash = std::max(w.shield_flash - dt, 0.0f);
        if (w.leaving || off_home) {
            w.vel += Vec2{-w.vel.x * 2.0f, -820.0f} * dt;  // up and away
            w.pos += w.vel * dt;
            continue;
        }
        if (m.heat() != nullptr && w.who == Wing::Tanaka) {
            steer_rival(m, w, dt);
            if (flying && !ending()) {
                rival_fires(m, w, dt);
            }
            continue;
        }
        steer_wingman(m, w, dt);
        if (flying && !ending()) {
            wingman_fires(w, dt);
        }
    }
    std::erase_if(m.squad, [](const Wingman& w) { return w.pos.y < -80.0f; });
}

void World::shelter_with_bear(MissionState& m, float dt) {
    if (m.outcome != MissionState::Outcome::Flying || !m.task().escort) {
        return;
    }
    const auto bear = std::ranges::find_if(m.squad, [](const Wingman& w) { return w.who == Wing::Bear && !w.leaving; });
    if (bear == m.squad.end()) {
        return;
    }
    guard_with_shield(m, *bear, dt);
    if (bear->hull <= 0) {
        for (const Vec2 at : {Vec2{-16.0f, 4.0f}, Vec2{14.0f, -8.0f}, Vec2{0.0f, 10.0f}}) {
            explode(bear->pos + at, 90.0f, 14);
        }
        rumble({1.0f, 0.8f, 0.6f});
        m.squad.erase(bear);
        lose_mission(MissionState::Loss::BearDown);
    }
}

void World::steer_wingman(const MissionState& m, Wingman& w, float dt) {
    const WingSpec& spec = w.spec();
    const bool counted = w.who == Wing::Tanaka && m.task().contest;
    Vec2 want{slot_x(w.who), counted ? kCountHeight : spec.height};
    if (w.who == Wing::Bear && m.task().escort) {
        want = {kWidth * 0.5f + 130.0f * std::sin(w.age * 0.23f), Wingman::kEscortY};  // he goes his own way, slowly
    } else {
        // Under the lowest of what is above, the ones closer to its own side first.
        const Enemy* prey = nullptr;
        float best = 0.0f;
        for (const Enemy& e : enemies_) {
            if (e.dead || !e.targetable() || e.pos.y > w.pos.y - 60.0f) {
                continue;
            }
            const float far = std::abs(e.pos.x - w.pos.x) + 0.35f * std::abs(e.pos.x - want.x) - 0.5f * e.pos.y;
            if (prey == nullptr || far < best) {
                prey = &e;
                best = far;
            }
        }
        if (prey != nullptr) {
            want.x = prey->pos.x + prey->vel.x * 0.3f;
        }
        // Out of the way of the ship and of each other: whoever comes first in the list keeps their place.
        const auto keep_off = [&](Vec2 at) {
            if (std::abs(want.x - at.x) < Wingman::kApart && std::abs(w.pos.y - at.y) < Wingman::kApart) {
                const bool room = at.x > kStickClear + Wingman::kApart && at.x < kWidth - kStickClear - Wingman::kApart;
                const float way = room ? (w.pos.x >= at.x ? 1.0f : -1.0f) : (at.x < kWidth * 0.5f ? 1.0f : -1.0f);
                want.x = at.x + way * Wingman::kApart;
            }
        };
        for (const Wingman& other : m.squad) {
            if (&other == &w) {
                break;
            }
            keep_off(other.pos);
        }
        if (player_.alive()) {
            keep_off(player_.position());
        }
    }
    want.x = std::clamp(want.x, kStickClear, kWidth - kStickClear);
    // A smooth way there: it leans into it and slows down as it arrives.
    const Vec2 pace = ((want - w.pos) * 3.0f).clamped(spec.speed);
    w.vel += (pace - w.vel) * std::min(5.0f * dt, 1.0f);
    w.pos += w.vel * dt;
}

void World::wingman_fires(Wingman& w, float dt) {
    const WingSpec& spec = w.spec();
    const bool counted = w.who == Wing::Tanaka && mission_->task().contest;
    const float reach = std::cos((counted ? kCountReachDeg : spec.reach_deg) * kDegToRad);
    w.cooldown = std::max(w.cooldown - dt, 0.0f);
    if (w.cooldown > 0.0f || w.pos.y > kHeight) {
        return;
    }
    const float speed = spec.shot == BulletKind::Flak ? 540.0f : 720.0f;
    const Enemy* prey = nullptr;
    Vec2 aim;
    for (const Enemy& e : enemies_) {
        if (e.dead || !e.targetable() || e.pos.y > w.pos.y - 40.0f) {
            continue;
        }
        const float far = (e.pos - w.pos).length();
        const Vec2 way = aim_direction(w.pos, e.pos + e.vel * (far / speed));
        if (-way.y < reach || (prey != nullptr && far >= (prey->pos - w.pos).length())) {
            continue;
        }
        prey = &e;
        aim = way;
    }
    if (prey == nullptr) {
        return;
    }
    w.cooldown = counted ? kCountCooldown : spec.cooldown;
    squad_shot(w, aim, speed, counted ? kCountDamage : spec.damage);
}

void World::squad_shot(const Wingman& w, Vec2 aim, float speed, float damage) {
    const WingSpec& spec = w.spec();
    Bullet b;
    b.kind = spec.shot;
    b.pos = w.pos + aim * 26.0f;
    b.vel = aim * speed;
    b.radius = spec.shot == BulletKind::Flak ? 5.0f : 3.0f;
    b.damage = damage * wave_.difficulty.enemy_hp;
    b.wing = static_cast<int>(w.who);
    effects_.sound(gun_sound(b.kind), w.pos.x, 0.4f);
    b.charges_special = false;
    bullets_.push_back(b);
}

void World::guard_with_shield(MissionState& m, Wingman& bear, float dt) {
    if (bear.pos.y > kHeight) {
        return;
    }
    // It runs on company: with the ship inside it charges, and without it only wears down.
    const bool company = player_.alive() && (player_.position() - bear.pos).length() < Wingman::kShieldRadius;
    if (company) {
        bear.shield = std::min(bear.shield + Wingman::kShieldCharge * dt, Wingman::kShield);
        if (bear.shield_down && bear.shield >= Wingman::kShield * Wingman::kShieldBack) {
            bear.shield_down = false;
            bear.shield_flash = 0.3f;
        }
    }
    const auto hurt = [&](float amount, Vec2 at) {
        if (!bear.shield_down) {
            bear.shield -= amount;
            bear.shield_flash = Wingman::kFlashSeconds;
            effects_.spark({at, (at - bear.pos) * 1.2f, 0.0f, 0.25f});
            if (bear.shield <= 0.0f) {
                bear.shield = 0.0f;
                bear.shield_down = true;
                explode(bear.pos, Wingman::kShieldRadius * 1.6f, 14, Blast::Shield);
                rumble({0.4f, 0.3f, 0.2f});
                cue(Cue::ShieldDown);
            }
        } else {
            bear.hull -= static_cast<int>(std::ceil(amount));
            bear.flash = Wingman::kFlashSeconds;
            effects_.sound(Sound::Station, bear.pos.x);
        }
    };
    const auto size = [&] { return bear.shield_down ? Wingman::kRadius : Wingman::kShieldRadius; };
    for (Bullet& b : bullets_) {
        if (!b.dead && !b.from_player() && circles_overlap(b.pos, b.radius, bear.pos, size())) {
            b.dead = true;
            effects_.hit(b);
            hurt(1.0f, b.pos);
        }
    }
    Bullet ram;  // so what breaks up on him counts as his
    ram.wing = static_cast<int>(Wing::Bear);
    bear.bump = std::max(bear.bump - dt, 0.0f);
    for (Enemy& e : enemies_) {
        if (e.dead || !e.targetable() || !circles_overlap(e.pos, e.radius(), bear.pos, size())) {
            continue;
        }
        if (light_enemy(e) && !e.elite) {
            hurt(2.0f, e.pos);
            kill_enemy(e, &ram);
        } else if (bear.bump <= 0.0f) {
            bear.bump = Wingman::kBumpSeconds;
            hurt(1.0f, e.pos);
            damage_enemy(e, 5.0f * wave_.difficulty.enemy_hp, &ram);
        }
    }
    m.bonus_missed = m.bonus_missed || bear.hull <= 0;
}

// ---------------------------------------------------------------- Wren's targets

void World::throw_targets(MissionState& m) {
    const auto add = [&](Vec2 pos, Vec2 vel, float wait) {
        Target t;
        t.pos = pos;
        t.vel = vel;
        t.spin = rng_.range(-70.0f, 70.0f);
        t.wait = wait;
        t.rising = vel.y < 0.0f;
        t.face = m.targets.size() % 3 == 1;
        m.targets.push_back(t);
    };
    constexpr float kOut = 30.0f;
    switch (m.target_patterns++ % 5) {
        case 0: {  // down the screen in a row
            const float x = rng_.range(150.0f, kWidth - 150.0f);
            for (const float side : {-90.0f, 0.0f, 90.0f}) {
                add({x + side, -kOut}, {0.0f, 105.0f}, std::abs(side) * 0.004f);
            }
            break;
        }
        case 2: {  // up from below, behind the ship
            const float x = rng_.range(130.0f, 230.0f);
            for (const float at : {x, kWidth - x}) {
                add({at, kHeight + kOut}, {0.0f, -115.0f}, Target::kWarnSeconds);
            }
            break;
        }
        case 4: {  // the same, one after another on one side
            const float x = rng_.unit() < 0.5f ? 90.0f : kWidth - 90.0f;
            for (int i = 0; i < 3; ++i) {
                add({x, kHeight + kOut}, {0.0f, -130.0f}, Target::kWarnSeconds + 0.6f * static_cast<float>(i));
            }
            break;
        }
        default: {  // across, from the left and then from the right
            const bool left = m.target_patterns % 5 == 2;
            const float y = rng_.range(330.0f, 460.0f);
            for (int i = 0; i < 3; ++i) {
                add({left ? -kOut : kWidth + kOut, y}, {left ? 125.0f : -125.0f, 0.0f}, 0.65f * static_cast<float>(i));
            }
            break;
        }
    }
}

void World::update_targets(MissionState& m, float dt) {
    for (Target& t : m.targets) {
        if ((t.wait -= dt) > 0.0f) {
            continue;
        }
        t.wait = 0.0f;
        t.pos += t.vel * dt;
        t.turn = wrap(t.turn + t.spin * dt, 360.0f);
    }
    std::erase_if(m.targets, [](const Target& t) {
        constexpr float kGone = 40.0f;
        return t.hit || (t.wait <= 0.0f && ((t.vel.x > 0.0f && t.pos.x > kWidth + kGone) || (t.vel.x < 0.0f && t.pos.x < -kGone) ||
                                            (t.vel.y > 0.0f && t.pos.y > kHeight + kGone) || (t.vel.y < 0.0f && t.pos.y < -kGone)));
    });
    if (!m.targets_wanted() || ending() || (wave_.phase == WavePhase::Intro && wave_.intro == kMissionIntroSeconds)) {
        return;
    }
    if ((m.target_timer -= dt) <= 0.0f) {
        m.target_timer = Target::kEvery;
        throw_targets(m);
        // Someone is still about once the script has run out, but there is nothing to be had from them.
        if (wave_.phase == WavePhase::Clearing && m.target_patterns % 3 == 0 && std::ranges::all_of(enemies_, &Enemy::dead)) {
            const std::size_t first = enemies_.size();
            spawn_formation(Formation::DroneColumn, rng_.range(120.0f, kWidth - 120.0f));
            for (Enemy& e : std::span(enemies_).subspan(first)) {
                e.minion = true;
            }
        }
    }
}

void World::hit_target(MissionState& m, Target& t) {
    t.hit = true;
    explode(t.pos, 46.0f, 12, Blast::Shell);
    if (ending() || !m.targets_wanted()) {
        return;
    }
    score_ += 50;
    // The one with the face, once she is no longer talking about the first ones.
    if (++m.targets_hit * 2 >= m.task().targets && t.face) {
        cue(Cue::HalfTheTargets);
    }
}

// ---------------------------------------------------------------- Kane's show

void World::update_show(MissionState& m, float dt) {
    if (!m.spec->show) {
        return;
    }
    const float before = m.show_time;
    m.show_time += dt;
    if (const auto at = m.flyby(); at && std::floor(m.show_time / 0.45f) != std::floor(before / 0.45f)) {
        // Fireworks behind him as he goes by. They only look dangerous.
        explode(*at + Vec2{-120.0f, m.show_time < 3.0f ? 34.0f : -26.0f}, 52.0f, 9, Blast::Shell);
    }
    const auto prey = m.outcome == MissionState::Outcome::Flying ? enemy_target() : std::nullopt;
    const bool ship = player_hittable() && !specials_.decoy;
    for (ShowLight& light : m.lights) {
        light.age += dt;
        light.flash = std::max(light.flash - dt, 0.0f);
        if (light.leaving) {
            light.pos.y -= 260.0f * dt;
            continue;
        }
        const float late = 1.0f - std::min(light.age / ShowLight::kArriveSeconds, 1.0f);
        light.pos = {light.home.x, light.home.y - (light.home.y + 40.0f) * late * late};
        if (!light.there()) {
            light.pool = light.pos;
            continue;
        }
        light.dark = std::max(light.dark - dt, 0.0f);
        if (!light.lit()) {
            light.pool = light.pos;
            light.held = 0.0f;
            continue;
        }
        if (prey) {
            light.pool += (*prey - light.pool).clamped(ShowLight::kSpeed * dt);
        }
        const bool caught = ship && circles_overlap(light.pool, ShowLight::kPool, player_.position(), player_.spec().hitbox_radius);
        light.held = caught ? light.held + dt : std::max(light.held - 1.5f * dt, 0.0f);
        if (light.held >= ShowLight::kHoldSeconds) {
            light.held = 0.0f;
            light.dark = ShowLight::kDarkSeconds;
            land_volley(light.pool, ShowLight::kPool, 1);
        }
    }
    std::erase_if(m.lights, [](const ShowLight& light) { return light.hp <= 0.0f || light.pos.y < -60.0f; });
}

void World::damage_light(MissionState& m, ShowLight& light, float damage) {
    if (light.leaving || light.hp <= 0.0f || light.pos.y <= 0.0f) {
        return;
    }
    light.hp -= damage;
    light.flash = ShowLight::kFlashSeconds;
    if (light.hp > 0.0f) {
        return;
    }
    explode(light.pos, 90.0f, 22, Blast::Fire);
    rumble({0.4f, 0.4f, 0.2f});
    if (ending()) {
        return;
    }
    score_ += static_cast<std::uint64_t>(ShowLight::kScore);
    earn_xp(ShowLight::kScore / kScorePerXp);
    if (++m.lights_out >= m.task().lights) {
        cue(Cue::LightsOut);
    }
}

// ---------------------------------------------------------------- shots at either

bool World::props_stop(Bullet& b) {
    if (!mission_ || b.wing >= 0) {
        return false;  // the squadron leaves those to the ship
    }
    MissionState& m = *mission_;
    for (Target& t : m.targets) {
        if (t.on_screen() && circles_overlap(b.pos, b.radius, t.pos, Target::kRadius)) {
            b.dead = true;
            effects_.hit(b);
            hit_target(m, t);
            return true;
        }
    }
    for (ShowLight& light : m.lights) {
        if (!light.leaving && light.hp > 0.0f && light.pos.y > 0.0f && circles_overlap(b.pos, b.radius, light.pos, ShowLight::kRadius)) {
            b.dead = true;
            effects_.hit(b);
            if (b.charges_special) {
                add_charge(std::min(b.damage, light.hp) * kChargePerDamage);
            }
            damage_light(m, light, b.damage);
            return true;
        }
    }
    if (m.roll.scow && m.outcome == MissionState::Outcome::Flying && m.roll.scow->touches(b.pos, b.radius)) {
        b.dead = true;
        effects_.hit(b);
        shake_scow(b.damage);
        return true;
    }
    return false;
}

void World::strike_props(const std::function<bool(Vec2, float)>& struck, float damage, std::optional<Vec2> from) {
    if (!mission_) {
        return;
    }
    for (Target& t : mission_->targets) {
        if (t.on_screen() && struck(t.pos, Target::kRadius)) {
            hit_target(*mission_, t);
        }
    }
    for (ShowLight& light : mission_->lights) {
        if (light.pos.y > 0.0f && struck(light.pos, ShowLight::kRadius)) {
            damage_light(*mission_, light, damage);
        }
    }
    for (Patch& p : mission_->patches) {
        if (p.pos.y > 0.0f && struck(p.pos, Patch::kRadius)) {
            hurt_patch(p, damage);
        }
    }
    if (mission_->roll.scow && mission_->outcome == MissionState::Outcome::Flying) {
        // It is much wider than it is tall.
        const Vec2 at = mission_->roll.scow->pos;
        constexpr float kOut = Scow::kHalfWidth - Scow::kHalfHeight;
        if (struck(at, Scow::kHalfHeight) || struck(at - Vec2{kOut, 0.0f}, Scow::kHalfHeight) || struck(at + Vec2{kOut, 0.0f}, Scow::kHalfHeight)) {
            shake_scow(damage);
        }
    }
    strike_hazards(struck, damage);
    strike_relay_with(struck, damage);
    strike_toll_with(struck, damage, from.value_or(player_.position()));
}

}  // namespace shooter
