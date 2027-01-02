// Both Wings: Wren at her welding, the parts that drift past, the thieves and raiders who come for them and for her line.

#include <algorithm>
#include <cmath>

#include "game/story.hpp"
#include "game/world.hpp"

namespace shooter {

namespace {

/// Flies it straight to `post`. The guns of the wings aim by its `vel`.
void go_to(Enemy& e, Vec2 post, float speed, float dt) {
    const Vec2 way = post - e.pos;
    const Vec2 from = e.pos;
    e.pos = way.length() <= speed * dt ? post : e.pos + way.normalized() * (speed * dt);
    e.vel = (e.pos - from) * (1.0f / dt);
}

}  // namespace

// ---------------------------------------------------------------- the act

void World::open_yard(MissionState& m) {
    const WeldPlan& plan = *m.weld_plan();
    Yard& y = m.yard;
    Welder& w = y.wren;
    if (m.act == m.first_act) {
        w.pos = Frame::seam(plan.first);
    }
    w.seam = plan.first;
    w.welded = 0.0f;
    w.suit = Welder::kSuit;  // she has changed it
    w.parts = 0;
    y.loose.clear();
    y.carried.reset();
    y.timer = kMissionIntroSeconds + Yard::kFirstPart;
    y.hits = m.hull_hits;
    // Each wing that is on has a gun, which shoots at what comes near.
    m.station.guns.resize(2);
    for (int side = 0; side < 2; ++side) {
        Station::Gun& gun = m.station.guns[static_cast<std::size_t>(side)];
        gun.pos = Frame::kPos + Vec2{side == 0 ? Frame::kGun.x : -Frame::kGun.x, Frame::kGun.y};
        gun.mended = plan.first >= Frame::kWing * (side + 1) ? 1.0f : 0.0f;
    }
}

const Welder* World::welder() const {
    return mission_ && mission_->outcome == MissionState::Outcome::Flying && mission_->weld_plan() != nullptr ? &mission_->yard.wren : nullptr;
}

std::optional<Vec2> World::welder_target(Vec2 from) const {
    const Welder* w = welder();
    if (w == nullptr || w->hide > 0.0f) {
        return std::nullopt;  // they can't see her behind the wing
    }
    const float far = (w->pos - from).length();
    if (far > Welder::kDrawsFire || (player_.alive() && (player_.position() - from).length() <= far)) {
        return std::nullopt;
    }
    return w->pos;
}

// ---------------------------------------------------------------- Wren

void World::hurt_welder(MissionState& m) {
    Welder& w = m.yard.wren;
    if (w.hide > 0.0f || w.peek > 0.0f || m.outcome != MissionState::Outcome::Flying) {
        return;
    }
    w.hide = Welder::kHideSeconds;
    w.flash = 0.25f;
    --w.suit;
    ++w.stops;
    effects_.sound(Sound::Station, w.pos.x);
    rumble({0.3f, 0.2f, 0.15f});
    for (int i = 0; i < 7; ++i) {
        effects_.spark({w.pos, {rng_.range(-130.0f, 130.0f), rng_.range(-130.0f, 60.0f)}, 0.0f, 0.4f});
    }
    if (w.suit <= 0) {
        lose_mission(MissionState::Loss::WrenIn);
        return;
    }
    const bool missed = w.stops > MissionBonus::kStops && !m.bonus_missed;
    m.bonus_missed = m.bonus_missed || missed;
    if (w.suit == Welder::kLow && cue(Cue::SuitLow)) {
        return;  // Bear says how many are left, so that can't wait for another line
    }
    if (missed) {
        say(mishap_call(m.spec->id));
    } else {
        cue(Cue::WrenHides);
    }
}

bool World::welder_stops(Bullet& b) {
    if (b.from_player() || welder() == nullptr) {
        return false;
    }
    const Welder& w = mission_->yard.wren;
    if (!circles_overlap(b.pos, b.radius, w.pos, Welder::kRadius)) {
        return false;
    }
    // It hits the wing beside her.
    b.dead = true;
    effects_.hit(b);
    hurt_welder(*mission_);
    return true;
}

// ---------------------------------------------------------------- the parts

void World::set_adrift(MissionState& m, float dt) {
    const WeldPlan& plan = *m.weld_plan();
    Yard& y = m.yard;
    int about = static_cast<int>(y.loose.size()) + (y.carried ? 1 : 0);
    for (const Enemy& e : enemies_) {
        about += !e.dead && e.loot >= 0 ? 1 : 0;
    }
    if ((y.timer -= dt) > 0.0f || y.wren.parts + about >= plan.seams || about >= Yard::kAdrift) {
        return;
    }
    y.timer = Yard::kPartGap;
    LoosePart p;
    // The one that nobody has yet: they go by the order that she gets them in, so any of them will do for the next seam.
    std::array<bool, LoosePart::kKinds> out{};
    for (const LoosePart& o : y.loose) {
        out[static_cast<std::size_t>(o.kind)] = true;
    }
    if (y.carried) {
        out[static_cast<std::size_t>(y.carried->kind)] = true;
    }
    for (const Enemy& e : enemies_) {
        if (!e.dead && e.loot >= 0) {
            out[static_cast<std::size_t>(e.loot)] = true;
        }
    }
    for (int i = 0; i < y.wren.parts; ++i) {
        out[static_cast<std::size_t>(y.given[static_cast<std::size_t>(i)])] = true;
    }
    p.kind = static_cast<int>(std::ranges::find(out, false) - out.begin()) % LoosePart::kKinds;
    // Across the field on its way down, from the side that is further from the ship.
    const float side = player_.position().x < kWidth * 0.5f ? 1.0f : -1.0f;
    p.pos = {kWidth * 0.5f + side * rng_.range(40.0f, 230.0f), -30.0f};
    const float land = kWidth * 0.5f - side * rng_.range(20.0f, 230.0f);  // where it leaves at the bottom
    p.vel = {(land - p.pos.x) * LoosePart::kFall / (kHeight - p.pos.y), LoosePart::kFall};
    p.spin = rng_.range(30.0f, 70.0f) * side;
    y.loose.push_back(p);
}

void World::drop_part(MissionState& m, int kind, Vec2 from) {
    LoosePart p;
    p.kind = kind;
    p.pos = {std::clamp(from.x, 30.0f, kWidth - 30.0f), std::clamp(from.y, 20.0f, kHeight - 60.0f)};
    p.vel = {(kWidth * 0.5f - p.pos.x) * 0.1f, LoosePart::kFall};
    p.free = LoosePart::kFree;
    p.spin = 90.0f;
    m.yard.loose.push_back(p);
}

void World::rob_yard(Enemy& e, float dt) {
    // It goes for the closest part adrift, hooks it, and makes off with it over the top.
    e.cutting = false;
    MissionState& m = *mission_;
    if (e.loot >= 0 || e.fleeing || m.outcome != MissionState::Outcome::Flying) {
        if (e.pos.x < 0.0f || e.pos.x > kWidth) {
            e.dead = true;  // it was still on its way in, and turns back
            return;
        }
        const float way = e.pos.x < kWidth * 0.5f ? -1.0f : 1.0f;
        const Vec2 from = e.pos;
        e.pos += Vec2{way * 34.0f, -kThiefHaul} * dt;
        e.pos.x = std::clamp(e.pos.x, std::min(from.x, 26.0f), std::max(from.x, kWidth - 26.0f));
        e.vel = (e.pos - from) * (1.0f / dt);
        e.facing = turn_towards(e.facing, heading_of(e.vel), 5.0f * dt);
        e.hose = 0.0f;
        if (e.pos.y < -e.radius()) {
            e.dead = true;  // the part turns up again: there are more thieves than buyers
        }
        return;
    }
    LoosePart* prey = nullptr;
    for (LoosePart& p : m.yard.loose) {
        if (!p.gone && p.pos.y > 30.0f && p.pos.y < kHeight - 130.0f && (prey == nullptr || (p.pos - e.pos).length() < (prey->pos - e.pos).length())) {
            prey = &p;
        }
    }
    if (prey == nullptr) {
        e.hose = 0.0f;
        // It waits about, high up, and gives up in the end.
        e.dry += dt;
        const Vec2 post{kWidth * 0.5f + e.phase * 190.0f, 300.0f + 24.0f * std::sin(e.age * 1.3f)};
        go_to(e, post, kThiefSpeed * 0.7f, dt);
        e.facing = turn_towards(e.facing, Enemy::kDown, 4.0f * dt);
        e.fleeing = e.dry > kThiefPatience;
        return;
    }
    const Vec2 post{std::clamp(prey->pos.x + e.phase * 34.0f, 26.0f, kWidth - 26.0f), prey->pos.y - 34.0f};
    const Vec2 way = post - e.pos;
    go_to(e, post, kThiefSpeed, dt);
    e.facing = turn_towards(e.facing, heading_of(aim_direction(e.pos, prey->pos)), 6.0f * dt);
    e.grip = prey->pos;
    e.hose = std::clamp(e.hose + (way.length() < 14.0f ? dt : -dt) / kThiefHookSeconds, 0.0f, 1.0f);
    if (e.hose >= 1.0f) {
        e.loot = prey->kind;
        prey->gone = true;
        e.hose = 0.0f;
        effects_.sound(Sound::Alert, e.pos.x, 0.6f);
        cue(Cue::PartStolen);
    }
}

void World::cut_line(Enemy& e, float dt) {
    // One to each side of Wren, with a torch on her line.
    e.cutting = false;
    MissionState& m = *mission_;
    const Welder& w = m.yard.wren;
    if (m.outcome != MissionState::Outcome::Flying) {
        e.pos.y += kRaiderSpeed * dt;
        return;
    }
    const Vec2 post{std::clamp(w.pos.x + e.phase * 66.0f, 26.0f, kWidth - 26.0f), w.pos.y - 46.0f};
    const Vec2 way = post - e.pos;
    go_to(e, post, kRaiderSpeed, dt);
    e.facing = turn_towards(e.facing, heading_of(aim_direction(e.pos, w.pos)), 4.0f * dt);
    if (way.length() > 8.0f) {
        return;
    }
    e.cutting = m.yard.cut = true;
    e.grip = w.pos + Vec2{0.0f, 12.0f};
    e.dry += dt;
    if (e.dry >= Yard::kTorchSeconds) {
        e.dry = 0.0f;
        hurt_welder(m);
    }
    if ((e.fire_timer -= dt) <= 0.0f) {
        e.fire_timer = 0.3f;
        effects_.spark({e.grip, {rng_.range(-90.0f, 90.0f), rng_.range(-80.0f, 60.0f)}, 0.0f, 0.35f});
    }
}

// ---------------------------------------------------------------- every tick

void World::update_yard(MissionState& m, float dt) {
    const WeldPlan& plan = *m.weld_plan();
    Yard& y = m.yard;
    Welder& w = y.wren;
    update_station_guns(m, dt);
    w.hide = std::max(w.hide - dt, 0.0f);
    w.peek = w.hide > 0.0f ? Welder::kPeekSeconds : std::max(w.peek - dt, 0.0f);
    for (const Enemy& e : enemies_) {
        // What flies into her hurts her too, but raiders come to cut and thieves to steal.
        if (!e.dead && e.targetable() && e.kind != EnemyKind::Raider && e.kind != EnemyKind::Thief &&
            circles_overlap(e.pos, e.radius() * 0.7f, w.pos, Welder::kRadius * 0.6f)) {
            hurt_welder(m);
        }
    }
    if (m.outcome != MissionState::Outcome::Flying) {
        return;
    }
    if (plan.parts) {
        set_adrift(m, dt);
    }
    if (player_on_field()) {
        const float reach = player_.spec().hitbox_radius + 10.0f;
        for (LoosePart& p : y.loose) {
            if (y.carried || p.gone || p.free > 0.0f || !circles_overlap(p.pos, LoosePart::kRadius, player_.position(), reach)) {
                continue;
            }
            p.gone = true;
            y.carried = p;
            y.carried->gone = false;
            effects_.sound(Sound::Catch, p.pos.x);
            cue(Cue::PartCaught);
        }
        if (y.carried && (player_.position() - w.pos).length() < Welder::kReach && w.parts < plan.seams) {
            y.given[static_cast<std::size_t>(w.parts++)] = y.carried->kind;
            y.carried.reset();
            score_ += 200;
            effects_.sound(Sound::Dock, w.pos.x);
            rumble({0.2f, 0.4f, 0.15f});
            cue(Cue::PartGiven);
        }
    }
    std::erase_if(y.loose, [](const LoosePart& p) { return p.gone; });
    // She welds, or goes on to the next seam.
    w.working = false;
    if (y.cut || w.hide > 0.0f) {
        return;
    }
    const Vec2 way = Frame::seam(w.seam) - w.pos;
    if (way.length() > 0.01f) {
        const float step = Welder::kSpeed * dt;
        w.pos = way.length() <= step ? Frame::seam(w.seam) : w.pos + way.normalized() * step;
        return;
    }
    if (!y.supplied(plan)) {
        return;
    }
    w.working = true;
    w.welded += dt / plan.seconds;
    if (w.welded < 1.0f) {
        return;
    }
    effects_.sound(Sound::Gate, w.pos.x);
    score_ += 300;
    w.suit = std::min(w.suit + 1, Welder::kSuit);  // she sees to a patch before the next one
    for (int i = 0; i < 10; ++i) {
        effects_.spark({w.pos, {rng_.range(-120.0f, 120.0f), rng_.range(-160.0f, -30.0f)}, 0.0f, 0.5f});
    }
    w.welded = 0.0f;
    if (y.done(plan) + 1 >= plan.seams) {
        ++w.seam;
        if (w.seam == Frame::kWing) {
            cue(Cue::WingOn);
        }
        next_act();
        return;
    }
    ++w.seam;
}

void World::drift_yard(MissionState& m, float dt) {
    Yard& y = m.yard;
    y.age += dt;
    if (y.carried && m.hull_hits > y.hits) {
        drop_part(m, y.carried->kind, y.carried->pos);  // the hit has shaken it off, and the last one does too
        y.carried.reset();
    }
    y.hits = m.hull_hits;
    y.wren.flash = std::max(y.wren.flash - dt, 0.0f);
    for (LoosePart& p : y.loose) {
        p.age += dt;
        p.free = std::max(p.free - dt, 0.0f);
        p.pos += p.vel * dt;
        if (player_on_field() && m.outcome == MissionState::Outcome::Flying && !y.carried && p.free <= 0.0f) {
            float anchor = 0.0f;
            tractor(p.pos, anchor, LoosePart::kRadius, dt);
        }
        p.gone = p.gone || p.pos.y > kHeight + 30.0f;  // it comes round again
    }
    std::erase_if(y.loose, [](const LoosePart& p) { return p.gone; });
    if (y.carried) {
        LoosePart& p = *y.carried;
        p.age += dt;
        const Vec2 way = player_.position() + Vec2{0.0f, Yard::kRope} - p.pos;
        p.pos += way * std::min(7.0f * dt, 1.0f);
    }
}

}  // namespace shooter
