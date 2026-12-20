#include "game/demo_pilot.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace shooter {

namespace {

/// How far from a lancer's column the ship's centre must be to be safe from its beam, with room.
float beam_clearance(const Player& p) { return World::kLancerBeamHalfWidth + p.spec().hitbox_radius + 26.0f; }

/// Lancers above the ship that are aiming or firing.
bool beam_threat(const Enemy& e, Vec2 pos) {
    return e.kind == EnemyKind::Lancer && e.lance != Enemy::Lance::Tracking && e.pos.y < pos.y;
}

/// Where to go to be clear of every aiming or firing lancer above, if the ship is in a column.
std::optional<float> beam_escape(const World& world, Vec2 pos) {
    const float clear = beam_clearance(world.player());
    auto in_a_column = [&](float x) {
        return std::ranges::any_of(world.enemies(), [&](const Enemy& e) {
            return beam_threat(e, pos) && std::abs(e.pos.x - x) < clear;
        });
    };
    if (!in_a_column(pos.x)) {
        return std::nullopt;
    }
    std::optional<float> best;
    for (const auto& e : world.enemies()) {
        if (!beam_threat(e, pos)) {
            continue;
        }
        for (const float x : {e.pos.x - clear - 1.0f, e.pos.x + clear + 1.0f}) {
            if (x > 20.0f && x < World::kWidth - 20.0f && !in_a_column(x) &&
                (!best || std::abs(x - pos.x) < std::abs(*best - pos.x))) {
                best = x;
            }
        }
    }
    return best;
}

}  // namespace

PlayerInput demo_input(const World& world) {
    PlayerInput in;
    in.fire = true;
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
    for (const auto& e : world.enemies()) {
        threat = threat || (e.kind == EnemyKind::Lancer && e.lance == Enemy::Lance::Firing && e.pos.y < pos.y &&
                            std::abs(e.pos.x - pos.x) < beam_clearance(p));
    }
    in.bomb = p.hp() == 1 && world.loadout().bombs > 0 && !p.invulnerable() && threat;

    // Get out from under any lancer that is aiming or firing: its beam runs to the bottom.
    // The ship goes to the nearest spot that is clear of every such column and of the walls.
    if (const auto x = beam_escape(world, pos)) {
        in.move = {*x > pos.x ? 1.0f : -1.0f, 0.0f};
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

    // Otherwise line up under the closest enemy and hold a cruising height.
    const Enemy* target = nullptr;
    float best = 1e9f;
    for (const auto& e : world.enemies()) {
        const float d = std::abs(e.pos.x - pos.x) + std::abs(e.pos.y - pos.y) * 0.3f;
        if (e.targetable() && e.pos.y < pos.y - 40.0f && d < best) {
            best = d;
            target = &e;
        }
    }
    float want_x = target != nullptr ? target->pos.x : World::kWidth * 0.5f;
    if (const auto& boss = world.boss(); boss && boss->targetable() && target == nullptr) {
        // Stay under the boss, but off its centre line where the aimed fans are thickest.
        want_x = boss->pos.x + (pos.x < boss->pos.x ? -30.0f : 30.0f);
    }
    const float want_y = World::kHeight - 140.0f;
    in.move.x = std::clamp((want_x - pos.x) / 40.0f, -1.0f, 1.0f);
    in.move.y = std::clamp((want_y - pos.y) / 60.0f, -1.0f, 1.0f);
    return in;
}

}  // namespace shooter
