#include "game/demo_pilot.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <span>
#include <vector>

namespace shooter {

namespace {

/// How far from a lancer's column the ship's centre must be to be safe from its beam, with room.
float beam_clearance(const Player& p) { return World::kLancerBeamHalfWidth + p.spec().hitbox_radius + 26.0f; }

/// Lancers above the ship that are aiming or firing.
bool beam_threat(const Enemy& e, Vec2 pos) {
    return e.kind == EnemyKind::Lancer && e.lance != Enemy::Lance::Tracking && e.pos.y < pos.y;
}

/// The columns of the lancers above the ship that are aiming or firing.
std::vector<float> beam_columns(const World& world, Vec2 pos) {
    std::vector<float> columns;
    for (const auto& e : world.enemies()) {
        if (beam_threat(e, pos)) {
            columns.push_back(e.pos.x);
        }
    }
    return columns;
}

/// Whoever is robbing the mission: a raider at a ship of Dov's, or a thief with fuel or a hose out. The
/// closest one that can be shot at, or nullptr.
const Enemy* robber(const World& world, Vec2 pos) {
    const auto& m = world.mission();
    if (!m || (m->spec->kind != MissionKind::Catch && m->spec->kind != MissionKind::Hold)) {
        return nullptr;
    }
    const Enemy* best = nullptr;
    for (const Enemy& e : world.enemies()) {
        const bool raider = e.kind == EnemyKind::Raider && (!m->couriers.empty() || m->hauler);
        const bool thief = e.kind == EnemyKind::Thief && (e.hose > 0.0f || e.stolen > 0.0f);
        if ((raider || thief) && e.targetable() && (best == nullptr || (e.pos - pos).length() < (best->pos - pos).length())) {
            best = &e;
        }
    }
    return best;
}

/// Where a mission's objective wants the ship to be, if it asks for a place: under whoever is robbing it,
/// under a falling parcel, or in a ring that isn't full.
std::optional<Vec2> objective_spot(const World& world, Vec2 pos) {
    const auto& m = world.mission();
    if (!m || m->outcome != MissionState::Outcome::Flying) {
        return std::nullopt;
    }
    if (const Enemy* e = robber(world, pos)) {
        const float off = world.hull() == Hull::Aegis ? 95.0f : 170.0f;  // its flak spreads
        return Vec2{e->pos.x, std::clamp(e->pos.y + off, World::kHeight - 440.0f, World::kHeight - 60.0f)};
    }
    const Parcel* best = nullptr;
    for (const Parcel& t : m->parcels) {
        // Only what can be reached in time, the lowest first.
        const float seconds = t.fuse > 0.0f ? t.fuse : (World::kHeight - 60.0f - t.pos.y) / Parcel::kFallSpeed;
        const bool reachable = std::abs(t.pos.x - pos.x) < seconds * world.player().max_speed() * 0.7f;
        if (!t.gift && reachable && (best == nullptr || t.pos.y > best->pos.y)) {
            best = &t;
        }
    }
    if (best != nullptr) {
        return Vec2{best->pos.x, std::clamp(best->pos.y + 60.0f, World::kHeight - 320.0f, World::kHeight - 60.0f)};
    }
    const HoldRing* next = nullptr;
    for (const HoldRing& ring : m->rings) {
        // One that was full before first: it lacks the least.
        if (!ring.full && ring.leaving <= 0.0f && ring.pos.y > 0.0f && (next == nullptr || (ring.sealed && !next->sealed))) {
            next = &ring;
        }
    }
    return next != nullptr ? std::optional(next->pos) : std::nullopt;
}

/// Where a pilot who aims freely would point: at the closest enemy that can be hurt, whichever way
/// it lies, or else the boss.
std::optional<Vec2> demo_aim(const World& world, Vec2 pos) {
    if (const Enemy* e = robber(world, pos)) {
        return e->pos;
    }
    std::optional<Vec2> best;
    for (const auto& e : world.enemies()) {
        if (e.targetable() && (!best || (e.pos - pos).length() < (*best - pos).length())) {
            best = e.pos;
        }
    }
    if (const auto& boss = world.boss(); !best && boss && boss->targetable()) {
        best = boss->weak_point(pos).value_or(boss->pos + Boss::kEyeOffset);
    }
    return best;
}

/// Which way to go to get clear of what the boss has marked or is doing: a spotlight about to be
/// fired into, the column of its dive, or the hull itself coming round on a lap.
std::optional<Vec2> boss_escape(const World& world, Vec2 pos) {
    const auto& boss = world.boss();
    if (!boss || !boss->vulnerable()) {
        return std::nullopt;
    }
    const Boss& b = *boss;
    const float ship = world.player().spec().hitbox_radius;
    // Away from a wall when there is no room to go on towards it.
    const auto sideways = [&](float from_x, float room) {
        const float way = pos.x >= from_x ? 1.0f : -1.0f;
        const float to = from_x + way * room;
        return to < 24.0f || to > World::kWidth - 24.0f ? -way : way;
    };
    Vec2 push;
    for (const Spotlight& s : b.spotlights) {
        const float clear = Spotlight::kRadius + ship + 12.0f;
        const Vec2 away = pos - s.pos;
        if (s.locked() && away.length() < clear) {
            push += {sideways(s.pos.x, clear), away.y >= 0.0f ? 0.4f : -0.4f};
        }
    }
    const float hull = Boss::kHalfWidth + ship + 14.0f;
    if (b.doing(BossMove::Dive) && std::abs(pos.x - b.dive_x) < hull && pos.y > b.pos.y) {
        push += {sideways(b.dive_x, hull), 0.0f};
    }
    if (b.doing(BossMove::Lap) || (b.doing(BossMove::Dive) && b.leg == 2)) {
        const Vec2 away = pos - (b.pos + b.vel * 0.45f);
        if (away.length() < hull + 40.0f) {
            // Round the inside of the lap, where there is always room.
            const Vec2 middle = Vec2{World::kWidth * 0.5f, 500.0f} - pos;
            push += away.normalized() + middle.normalized() * 0.8f;
        }
    }
    return push.length() > 0.05f ? std::optional(push.clamped(1.0f)) : std::nullopt;
}

}  // namespace

std::optional<float> beam_escape(std::span<const float> columns, float x, float clearance) {
    auto in_a_column = [&](float at) {
        return std::ranges::any_of(columns, [&](float c) { return std::abs(c - at) < clearance; });
    };
    if (!in_a_column(x)) {
        return std::nullopt;
    }
    std::optional<float> best;
    for (const float c : columns) {
        for (const float to : {c - clearance - 1.0f, c + clearance + 1.0f}) {
            if (to > 20.0f && to < World::kWidth - 20.0f && !in_a_column(to) &&
                (!best || std::abs(to - x) < std::abs(*best - x))) {
                best = to;
            }
        }
    }
    return best;
}

PlayerInput demo_input(const World& world, DemoAim aim) {
    PlayerInput in;
    in.fire = true;
    if (aim == DemoAim::Free) {
        in.aim_at = demo_aim(world, world.player().position());
    }
    const Player& p = world.player();
    if (!p.alive()) {
        return in;
    }
    const Vec2 pos = p.position();
    // Specials: press when the meter is full. The Lance holds until its beam has charged,
    // then lets go (the release fires it). The Aegis waits for its dome to drop, or the
    // press would be refused and stay held, so no fresh press would ever follow.
    in.special = world.loadout().special_charge >= 1.0f && world.specials().lance_hold < World::kLanceChargeSeconds &&
                 world.specials().dome_timer <= 0.0f;
    // Bomb out of trouble on the last hull point (the edge only fires once per press).
    bool threat = false;
    for (const auto& b : world.bullets()) {
        threat = threat || (!b.from_player() && (b.pos - pos).length() < 90.0f);
    }
    for (const auto& e : world.enemies()) {
        threat = threat || (e.pos - pos).length() < 80.0f;
    }
    threat = threat || (world.boss() && world.boss()->state != Boss::State::Dying && world.boss()->overlaps(pos, 60.0f));
    for (const auto& e : world.enemies()) {  // in, or right beside, a firing beam
        threat = threat || (e.kind == EnemyKind::Lancer && e.lance == Enemy::Lance::Firing && e.pos.y < pos.y &&
                            std::abs(e.pos.x - pos.x) < World::kLancerBeamHalfWidth + p.spec().hitbox_radius + 6.0f);
    }
    in.bomb = p.hp() == 1 && world.loadout().bombs > 0 && !p.invulnerable() && threat;

    // Get out from under any lancer that is aiming or firing: its beam runs to the bottom.
    // The ship goes to the nearest spot that is clear of every such column and of the walls.
    if (const auto x = beam_escape(beam_columns(world, pos), pos.x, beam_clearance(p))) {
        in.move = {*x > pos.x ? 1.0f : -1.0f, 0.0f};
        return in;
    }

    if (const auto away = boss_escape(world, pos)) {
        in.move = *away;
        return in;
    }

    // Grab power-ups that are close and reachable.
    for (const auto& pu : world.power_ups()) {
        if (pu.pos.y > pos.y - 220.0f && pu.pos.y < pos.y + 10.0f) {
            in.move.x = std::clamp((pu.pos.x - pos.x) / 30.0f, -1.0f, 1.0f);
            in.move.y = std::clamp((pu.pos.y - pos.y) / 60.0f, -1.0f, 0.4f);
            return in;
        }
    }

    // Dodge: push away from enemy shots that are close and coming our way.
    Vec2 dodge;
    for (const auto& b : world.bullets()) {
        if (b.from_player()) {
            continue;
        }
        const Vec2 d = pos - b.pos;
        const float dist = d.length();
        const bool approaching = d.x * b.vel.x + d.y * b.vel.y > 0.0f;  // ignore shots already past us
        if (dist < 70.0f && approaching) {
            dodge += Vec2{d.x >= 0.0f ? 1.0f : -1.0f, 0.3f} * (1.0f - dist / 70.0f);
        }
    }
    if (dodge.length() > 0.05f) {
        in.move = dodge.clamped(1.0f);
        return in;
    }

    // Do what the mission asks for.
    if (const auto spot = objective_spot(world, pos)) {
        in.move.x = std::clamp((spot->x - pos.x) / 30.0f, -1.0f, 1.0f);
        in.move.y = std::clamp((spot->y - pos.y) / 40.0f, -1.0f, 1.0f);
        return in;
    }

    // Otherwise line up under the closest enemy and hold a cruising height.
    const Enemy* target = nullptr;
    float best = 1e9f;
    for (const auto& e : world.enemies()) {
        float d = std::abs(e.pos.x - pos.x) + std::abs(e.pos.y - pos.y) * 0.3f;
        if (world.mission() && world.mission()->spec->kind == MissionKind::Defend) {
            d += (World::kHeight - e.pos.y) * 0.8f;  // the closest to the station first
        }
        if (e.targetable() && e.pos.y < pos.y - 40.0f && d < best) {
            best = d;
            target = &e;
        }
    }
    float want_x = target != nullptr ? target->pos.x : World::kWidth * 0.5f;
    if (target != nullptr && target->kind == EnemyKind::Breaker && world.mission()) {
        // Only the station's guns get through its plates, and it follows the ship: lead it to them.
        for (const Station::Gun& gun : world.mission()->station.guns) {
            if (gun.on() && (std::abs(gun.pos.x - pos.x) < std::abs(want_x - pos.x) || want_x == target->pos.x)) {
                want_x = gun.pos.x;
            }
        }
    }
    if (const auto& boss = world.boss(); boss && boss->targetable() && target == nullptr) {
        // Stay under what can be hurt, but off its centre line where the aimed fans are thickest.
        const std::optional<Vec2> weak = boss->armoured() ? boss->weak_point(pos) : std::nullopt;
        want_x = weak ? weak->x : boss->pos.x + (pos.x < boss->pos.x ? -30.0f : 30.0f);
    }
    const float want_y = World::kHeight - 140.0f;
    in.move.x = std::clamp((want_x - pos.x) / 40.0f, -1.0f, 1.0f);
    in.move.y = std::clamp((want_y - pos.y) / 60.0f, -1.0f, 1.0f);
    return in;
}

}  // namespace shooter
