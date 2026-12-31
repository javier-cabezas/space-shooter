#include "game/demo_pilot.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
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
    if (!m || (m->spec->kind != MissionKind::Catch && m->spec->kind != MissionKind::Hold && m->weld_plan() == nullptr && m->tow_plan() == nullptr && m->convoy_plan() == nullptr)) {
        return nullptr;
    }
    const Enemy* best = nullptr;
    for (const Enemy& e : world.enemies()) {
        const bool raider = e.kind == EnemyKind::Raider && (!m->couriers.empty() || m->hauler || e.cutting);
        const bool thief = e.kind == EnemyKind::Thief && (e.hose > 0.0f || e.stolen > 0.0f || e.loot >= 0);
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
    if (const Wingman* bear = m->escorted()) {
        return Vec2{bear->pos.x + std::clamp(pos.x - bear->pos.x, -45.0f, 45.0f), bear->pos.y + 40.0f};  // inside his shield
    }
    if (const WeldPlan* plan = m->weld_plan(); plan != nullptr && plan->parts) {
        const Yard& y = m->yard;
        if (y.carried) {
            return y.wren.pos;
        }
        const LoosePart* next = nullptr;
        for (const LoosePart& p : y.loose) {
            if (p.pos.y > 180.0f && p.pos.y < World::kHeight - 60.0f && (next == nullptr || (p.pos - pos).length() < (next->pos - pos).length())) {
                next = &p;
            }
        }
        if (next != nullptr) {
            return next->pos + next->vel * 0.3f;
        }
    }
    // A bundle before its strap gives, or else the lowest recorder that can be reached.
    const Recorder* catching = nullptr;
    for (const Recorder& d : m->roll.recorders) {
        const float seconds = d.pieces > 1 ? Recorder::kStrapSeconds - d.age : (World::kHeight - 60.0f - d.pos.y) / d.fall;
        const float way = d.pieces > 1 ? (d.pos - pos).length() : std::abs(d.pos.x - pos.x);
        if (way < seconds * world.player().max_speed() * 0.8f &&
            (catching == nullptr || d.pieces > catching->pieces || (d.pieces == catching->pieces && d.pos.y > catching->pos.y))) {
            catching = &d;
        }
    }
    if (catching != nullptr) {
        const bool bundle = catching->pieces > 1;
        return Vec2{catching->pos.x, std::clamp(catching->pos.y + (bundle ? 20.0f : 60.0f), World::kHeight - (bundle ? 600.0f : 340.0f), World::kHeight - 60.0f)};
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

/// Where to be for the freighters: with them, or behind the curtain of a gate that nobody has opened yet.
std::optional<Vec2> convoy_spot(const World& world, Vec2 pos, bool ahead) {
    const Convoy* c = world.convoy();
    if (c == nullptr || world.mission()->outcome != MissionState::Outcome::Flying) {
        return std::nullopt;
    }
    const bool boarded = std::ranges::any_of(world.enemies(), [](const Enemy& e) { return e.cutting; });
    const float below = world.hull() == Hull::Aegis ? 95.0f : 140.0f;  // the guns
    if (c->gate && c->gate->shut() && c->gate->inside({0.0f, c->gate->y + below + 15.0f}) && !boarded) {
        Vec2 best{};
        float least = 1e9f;
        for (int i = 0; i < TollGate::kGuns; ++i) {
            const Vec2 at = c->gate->gun_pos(i);
            if (!c->gate->guns[static_cast<std::size_t>(i)].gone() && std::abs(at.x - pos.x) < least) {
                least = std::abs(at.x - pos.x);
                best = {at.x + (ahead ? 0.0f : 30.0f), at.y + below};
            }
        }
        return best;
    }
    if (world.hull() == Hull::Aegis && !ahead) {
        for (const Enemy& e : world.enemies()) {
            if (e.cutting) {  // up close
                return e.pos + Vec2{0.0f, 60.0f};
            }
        }
    }
    // Behind them, or for the hull whose flak spreads in front of them, where it hits more and takes what is meant for them.
    return c->middle() + Vec2{0.0f, c->near() * (world.hull() == Hull::Aegis && !ahead ? -0.85f : 0.55f)};
}

/// Flies Hale's hour: up behind him while it is dark, round the wrecks, and cold before a light comes.
PlayerInput quiet_input(const World& world, const Quiet& q) {
    PlayerInput in;
    const Vec2 pos = world.player().position();
    const Vec2 vel = world.player().velocity();
    constexpr float kRoom = 30.0f;
    const auto coming = [&](const Hulk& h, float seconds) {
        // Where it will be from the ship if neither does anything about it.
        const Vec2 off = h.pos + Vec2{0.0f, Quiet::kFlow} * seconds - (pos + vel * seconds);
        return off.length() < h.radius + kRoom;
    };
    std::vector<Hulk> solid = q.hulks;
    for (const Searcher& s : q.searchers) {
        if (!s.wall()) {
            solid.push_back({s.pos, Searcher::kBody});
        }
    }
    const bool knock = std::ranges::any_of(solid, [&](const Hulk& h) { return coming(h, 0.3f) || coming(h, 0.7f); });
    if (q.alarm > 0.0f && !knock) {
        return in;
    }
    for (float ahead = 0.0f; ahead < 0.95f && !knock; ahead += 0.15f) {
        if (q.searched(pos + vel * ahead, ahead)) {
            return in;
        }
    }
    if (knock && q.searched(pos)) {
        return in;  // better a scratch
    }
    Vec2 want{std::clamp(q.hale.x, 120.0f, 480.0f), 520.0f};
    // Away from a patrol that could hear it.
    for (const Searcher& s : q.searchers) {
        if (s.patrol() && (s.pos - pos).length() < Searcher::kHears + 70.0f) {
            want = pos + (pos - s.pos).normalized() * 120.0f;
        }
    }
    for (const Hulk& h : solid) {
        const float room = h.radius + kRoom + 14.0f;
        if (h.pos.y > pos.y - 260.0f && h.pos.y < pos.y + room && std::abs(want.x - h.pos.x) < room) {
            const bool left = h.pos.x > 600.0f - room - 20.0f || (h.pos.x > room + 20.0f && pos.x < h.pos.x);
            want.x = h.pos.x + (left ? -room : room);
        }
    }
    const Vec2 to = want - pos;
    if (to.length() < 26.0f && pos.y < 640.0f) {
        return in;
    }
    in.move = {std::clamp(to.x / 45.0f, -1.0f, 1.0f), std::clamp(to.y / 60.0f, -1.0f, 1.0f)};
    return in;
}

/// What of the relay to go for, the closest of what can be hurt, with nothing under power in the line to it.
std::optional<Vec2> relay_mark(const World& world, Vec2 pos) {
    const Relay* r = world.relay();
    if (r == nullptr) {
        return std::nullopt;
    }
    std::optional<Vec2> best;
    float least = 1e9f;
    for (const Vec2 mark : world.relay_marks()) {
        // A gun that is cold comes before the next fuse, and the locks go from one side to the other.
        const bool first = std::ranges::none_of(r->locks, &RelayLock::broken) && mark == r->lock_pos(1);
        const float cost = (mark - pos).length() + (mark.y == Relay::kFuseY || first ? 1000.0f : 0.0f);
        if (cost < least) {
            least = cost;
            best = mark;
        }
    }
    return best;
}

/// Whether a shot from `pos` that way would end in something that is under power.
bool relay_live(const World& world, Vec2 pos, Vec2 way) {
    const Relay* r = world.relay();
    const auto& m = world.mission();
    if (r == nullptr || r->dark > 0.0f || m->outcome != MissionState::Outcome::Flying) {
        return false;
    }
    const auto hits = [&](Vec2 part, float radius) {
        const Vec2 to = part - pos;
        const float along = to.x * way.x + to.y * way.y;
        return along > 0.0f && (to - way * along).length() < radius + 9.0f;
    };
    // A fuse or a lock takes the shot before it gets to what is behind it.
    const RelayStage stage = m->relay_plan()->stage;
    if (stage != RelayStage::Ring && std::ranges::any_of(world.relay_marks(), [&](Vec2 mark) { return mark.y > Relay::kFuseY - 1.0f && hits(mark, 6.0f); })) {
        return false;
    }
    switch (stage) {
        case RelayStage::Fuses:
            for (int i = 0; i < Relay::kGuns; ++i) {
                if (!r->guns[static_cast<std::size_t>(i)].gone() && r->powered(i) && hits(Relay::gun_pos(i), RelayGun::kRadius)) {
                    return true;
                }
            }
            return false;
        case RelayStage::Core: return r->open <= 0.0f && hits(Relay::kCore, Relay::kCoreRadius);
        case RelayStage::Ring: {
            // The plate that will be in the way.
            const Vec2 to = Relay::kRing - pos;
            const Vec2 at = pos + to.normalized() * (to.length() - Relay::kOuter);
            const float turn = 2.0f * std::numbers::pi_v<float>;
            const int place = static_cast<int>(wrap(heading_of(at - Relay::kRing) - r->outer, turn) / turn * Relay::kOuterPlates) % Relay::kOuterPlates;
            return ((r->live_plates() >> static_cast<unsigned>(place)) & 1U) != 0 && hits(Relay::kRing, Relay::kOuter);
        }
    }
    return false;
}

/// Where a pilot who aims freely would point: at the closest enemy that can be hurt, whichever way
/// it lies, or else the boss.
std::optional<Vec2> demo_aim(const World& world, Vec2 pos) {
    if (const Enemy* e = robber(world, pos)) {
        return e->pos;
    }
    std::optional<Vec2> best;
    if (const auto marks = world.toll_marks(); !marks.empty()) {
        best = marks.front();
        for (const Vec2 mark : marks) {
            best = (mark - pos).length() < (*best - pos).length() ? mark : *best;
        }
        float least = 180.0f;
        for (const Enemy& e : world.enemies()) {
            if (e.targetable() && (e.pos - pos).length() < least) {
                least = (e.pos - pos).length();
                best = e.pos;
            }
        }
        return best;
    }
    if (const auto mark = relay_mark(world, pos)) {
        // Only what comes close is in the way of it.
        for (const Enemy& e : world.enemies()) {
            if (e.targetable() && (e.pos - pos).length() < 240.0f && (!best || (e.pos - pos).length() < (*best - pos).length())) {
                best = e.pos;
            }
        }
        return best ? best : mark;
    }
    if (const auto& m = world.mission(); m && m->outcome == MissionState::Outcome::Flying) {
        // Kane's lights first, and Wren's targets while they are wanted.
        for (const ShowLight& light : m->lights) {
            if (light.there() && (!best || (light.pos - pos).length() < (*best - pos).length())) {
                best = light.pos;
            }
        }
        for (const LaneThing& t : m->lane.things) {
            const float far = (t.pos - pos).length();
            if (t.counts() && t.open() && t.pos.y > 0.0f && t.pos.y < pos.y && (!best || far < (*best - pos).length())) {
                // Where it will be as the shots get there.
                const float speed = primary_weapon(world.player().spec().hull).speed;
                best = t.pos + Vec2{0.0f, t.kind == LaneThing::Kind::Beacon ? m->lane.pace() * Lane::kFlow * far / speed : 0.0f};
            }
        }
        for (const Target& t : m->targets) {
            if (m->targets_wanted() && t.on_screen() && (!best || (t.pos - pos).length() < (*best - pos).length())) {
                best = t.pos;
            }
        }
        if (best) {
            return best;
        }
    }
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

/// Which way to go to get clear of the column that the captain of the raiders dives down, of a show light that
/// has the ship, or of him.
std::optional<Vec2> show_escape(const World& world, Vec2 pos) {
    const float ship = world.player().spec().hitbox_radius;
    for (const Enemy& e : world.enemies()) {
        if (e.kind == EnemyKind::Captain && e.dive != Enemy::Dive::None && std::abs(pos.x - e.anchor_x) < e.radius() + ship + 16.0f) {
            const float way = pos.x >= e.anchor_x ? 1.0f : -1.0f;
            const float to = e.anchor_x + way * 90.0f;
            return Vec2{to < 24.0f || to > World::kWidth - 24.0f ? -way : way, 0.0f};
        }
    }
    if (const auto& m = world.mission()) {
        for (const ShowLight& light : m->lights) {
            if (light.lit() && light.held > ShowLight::kHoldSeconds * 0.35f) {
                const float way = pos.x < World::kWidth * 0.5f ? 1.0f : -1.0f;
                return Vec2{way, pos.y < 640.0f ? 0.4f : -0.4f};
            }
        }
    }
    return std::nullopt;
}

/// How to fly down a lane: across to the column that has the least in it for the next moment, and a gate if
/// there is one, as high up as that allows.
std::optional<Vec2> lane_course(const World& world, Vec2 pos, bool ahead) {
    const auto& m = world.mission();
    if (!m || m->spec->kind != MissionKind::Race || m->outcome != MissionState::Outcome::Flying) {
        return std::nullopt;
    }
    const Lane& lane = m->lane;
    const float ship = world.player().spec().hitbox_radius;
    const Chase* chase = m->chase_plan() != nullptr ? &m->chase : nullptr;
    if (chase != nullptr && chase->crate) {
        return ((Vec2{World::kWidth * 0.5f, Chase::kCrateY} - pos) * (1.0f / 40.0f)).clamped(1.0f);
    }
    // What Tanaka mustn't have: the closest beacon that is still above.
    const LaneThing* beacon = nullptr;
    for (const LaneThing& t : lane.things) {
        const auto far = [&](const LaneThing& u) { return std::abs(u.pos.x - pos.x) - 0.3f * u.pos.y + (u.open() ? 0.0f : 200.0f); };
        if (t.counts() && t.pos.y > -40.0f && t.pos.y < pos.y - 60.0f && (beacon == nullptr || far(t) < far(*beacon))) {
            beacon = &t;
        }
    }
    if (m->doors() && lane.door_y(m->spec->lane[static_cast<std::size_t>(m->act)]) > -60.0f && lane.things.empty()) {
        // The doors are in sight: up through the middle.
        const float off = World::kWidth * 0.5f - pos.x;
        return Vec2{std::clamp(off / 20.0f, -1.0f, 1.0f), std::abs(off) < 25.0f ? -1.0f : 0.0f};
    }
    const Enemy* prey = nullptr;  // without a free aim it has to get under somebody to hit them
    for (const Enemy& e : world.enemies()) {
        if (chase != nullptr && ahead && e.targetable() && e.pos.y < pos.y - 40.0f && (prey == nullptr || e.pos.y > prey->pos.y)) {
            prey = &e;
        }
    }
    const float flow = Lane::kFlow * std::max(lane.speed, 0.5f);
    const float reach = world.player().max_speed();
    const auto danger = [&](float x) {
        const float way = std::abs(x - pos.x);
        float cost = way * 0.06f;
        if (beacon != nullptr) {
            cost += std::min(std::abs(x - beacon->pos.x), 200.0f) * (ahead ? 0.6f : 0.1f);  // a free aim gets it from further off
        }
        if (chase != nullptr) {
            // Under it, so that the lamp falls on it, which matters once its lights are out.
            cost += std::min(std::abs(x - chase->pos.x), 200.0f) * (chase->lights() ? 0.08f : 0.5f);
            if (prey != nullptr) {
                cost += std::min(std::abs(x - prey->pos.x), 200.0f) * 0.25f;
            }
        }
        for (const LaneThing& t : lane.things) {
            const float up = pos.y - t.pos.y;
            if (t.kind == LaneThing::Kind::Sleeper && ahead && up > 0.0f && up < Chase::kLampReach &&
                std::abs(x - t.pos.x) < up * 0.4f) {
                cost += 6.0f + 30.0f * t.age;  // let it sleep
            }
            if (t.kind == LaneThing::Kind::Watch && t.age >= 0.0f && (Vec2{x, pos.y} - t.pos).length() < Chase::kWatchReach) {
                const float off = wrap(heading_of(Vec2{x, pos.y} - t.pos) / kDegToRad - t.angle + 180.0f, 360.0f) - 180.0f;
                cost += std::abs(off) < Chase::kWatchHalfDeg + 14.0f ? 50.0f : 0.0f;
            }
            const float in = up / flow;
            if (in < -0.15f || in > 2.3f || t.kind == LaneThing::Kind::Lamp || t.kind == LaneThing::Kind::Runner) {
                continue;
            }
            const float at = t.anchor_x + std::sin(t.swing + Lane::kSwingRate * std::max(in, 0.0f)) * t.slide;
            const float off = std::abs(x - at);
            if (t.kind == LaneThing::Kind::Gate) {
                cost += t.passed || t.missed || off < LaneThing::kGateHalf - 14.0f ? 0.0f : 45.0f;
                continue;
            }
            if (&t == beacon && in > 0.7f) {
                continue;  // it won't be there by then
            }
            const float room = t.reach() + ship + 9.0f;
            // On the way there counts as well as there.
            const float passing = pos.x + std::copysign(std::min(way, reach * std::max(in, 0.0f)), x - pos.x);
            if (off < room || std::abs(passing - at) < room) {
                cost += (t.hp > 0.0f && in > 0.6f ? 25.0f : 160.0f) / (0.4f + std::max(in, 0.0f));
            }
        }
        for (const Bullet& b : world.bullets()) {
            if (b.from_player() || (b.pos - pos).length() > 260.0f) {
                continue;
            }
            for (const float t : {0.05f, 0.15f, 0.25f, 0.35f, 0.5f, 0.65f}) {
                // Where the ship is by then on its way across.
                const float then = pos.x + std::copysign(std::min(way, reach * t), x - pos.x);
                if ((b.pos + b.vel * t - Vec2{then, pos.y}).length() < ship + b.radius + 9.0f) {
                    cost += 90.0f;
                }
            }
        }
        for (const Enemy& e : world.enemies()) {
            for (const float t : {0.0f, 0.25f, 0.5f}) {
                const float then = pos.x + std::copysign(std::min(way, reach * t), x - pos.x);
                if ((e.pos + e.vel * t - Vec2{then, pos.y}).length() < e.radius() + ship + 16.0f) {
                    cost += 90.0f;
                }
            }
        }
        for (const PowerUp& p : world.power_ups()) {
            const float in = (pos.y - p.pos.y) / 200.0f;
            cost += in < 0.0f || in > 1.6f || std::abs(x - p.pos.x) < 24.0f ? 0.0f : 25.0f;
        }
        return cost;
    };
    float best_x = pos.x;
    float least = danger(pos.x);
    for (float x = 28.0f; x <= World::kWidth - 28.0f; x += 8.0f) {
        if (const float cost = danger(x); cost < least - 0.5f) {
            least = cost;
            best_x = x;
        }
    }
    // Short of time, it takes more of a risk.
    if (chase != nullptr) {
        const float want_y = std::clamp(chase->pos.y + (Chase::kNear + 105.0f), Lane::kFastY, 760.0f);
        return Vec2{std::clamp((best_x - pos.x) / 14.0f, -1.0f, 1.0f), std::clamp((want_y - pos.y) / 60.0f, -1.0f, 1.0f)};
    }
    const float want_y = least > 60.0f ? 760.0f : (m->clock < 35.0f ? 500.0f : 600.0f);
    return Vec2{std::clamp((best_x - pos.x) / 14.0f, -1.0f, 1.0f), std::clamp((want_y - pos.y) / 60.0f, -1.0f, 1.0f)};
}

/// How to fly with Bear on the line: to him when he is loose, clear of the rocks, and through a row of mines behind
/// him. Going down leaves him above the ship, so he meets it first and leaves a gap.
std::optional<Vec2> tow_course(const World& world, Vec2 pos) {
    const Tow* t = world.towed();
    if (t == nullptr) {
        return std::nullopt;
    }
    if (!t->hooked) {
        return ((t->pos + t->vel * 0.2f - pos) * (1.0f / 30.0f)).clamped(1.0f);
    }
    const float ship = world.player().spec().hitbox_radius;
    // The lowest row that is still above, and the middle of the widest way through it.
    const TowHazard* near = nullptr;
    for (const TowHazard& h : t->hazards) {
        if (h.mine && h.pos.y < pos.y + 20.0f && (near == nullptr || h.pos.y > near->pos.y)) {
            near = &h;
        }
    }
    if (near != nullptr && pos.y - near->pos.y < 330.0f) {
        float from = 0.0f;
        float widest = 0.0f;
        float middle = pos.x;
        const auto gap = [&](float to) {
            if (to - from > widest) {
                widest = to - from;
                middle = (from + to) * 0.5f;
            }
        };
        for (const TowHazard& h : t->hazards) {
            if (h.mine && h.row == near->row) {
                gap(h.pos.x);
                from = h.pos.x;
            }
        }
        gap(World::kWidth);
        if (widest > 2.0f * TowHazard::kMineApart) {
            const float off = middle - pos.x;
            return Vec2{std::clamp(off / 20.0f, -1.0f, 1.0f), std::abs(off) > 40.0f && pos.y - near->pos.y < 110.0f ? 0.8f : 0.0f};
        }
        // Not before it has to: down there it can't dodge.
        if (pos.y - near->pos.y < 130.0f) {
            return Vec2{0.0f, pos.y < World::kHeight - 40.0f ? 1.0f : 0.0f};
        }
    }
    for (const TowHazard& h : t->hazards) {
        const Vec2 off = pos - (h.pos + h.vel * 0.35f);
        if (!h.mine && off.length() < h.radius + ship + 46.0f) {
            const float way = off.x >= 0.0f ? 1.0f : -1.0f;
            const float to = pos.x + way * 70.0f;
            return Vec2{to < 20.0f || to > World::kWidth - 20.0f ? -way : way, 0.2f};
        }
    }
    return std::nullopt;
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
    if (const Quiet* q = world.quiet()) {
        return quiet_input(world, *q);
    }
    // Specials: press when the meter is full. The Lance holds until its beam has charged,
    // then lets go (the release fires it). The Aegis waits for its dome to drop, or the
    // press would be refused and stay held, so no fresh press would ever follow.
    in.special = world.loadout().special_charge >= 1.0f && world.specials().lance_hold < World::kLanceChargeSeconds &&
                 world.specials().dome_timer <= 0.0f;
    if (const auto& m = world.mission(); m && m->chase_plan() != nullptr) {
        // Quietly: only at what is close and in front, and never past the ship it follows.
        const Enemy* close = nullptr;
        for (const Enemy& e : world.enemies()) {
            const float far = (e.pos - pos).length();
            if (e.targetable() && far < 420.0f && (aim == DemoAim::Free || (e.pos.y < pos.y && std::abs(e.pos.x - pos.x) < e.radius() + 26.0f)) &&
                (close == nullptr || far < (close->pos - pos).length())) {
                close = &e;
            }
        }
        in.fire = close != nullptr;
        if (close != nullptr) {
            const Vec2 shot = (close->pos - pos).normalized();
            const Vec2 ship = m->chase.pos - pos;
            const float along = ship.x * shot.x + ship.y * shot.y;
            in.fire = along < 0.0f || (ship - shot * along).length() > Chase::kShotNear + 18.0f;
        }
        in.special = in.special && world.enemies().size() > 4;
        if (aim == DemoAim::Free) {
            in.aim_at = close != nullptr ? close->pos : m->chase.pos;
        }
    }
    if (world.relay() != nullptr && relay_live(world, pos, aim == DemoAim::Free && in.aim_at ? (*in.aim_at - pos).normalized() : Vec2{0.0f, -1.0f})) {
        in.fire = false;
    }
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

    if (const auto away = show_escape(world, pos)) {
        in.move = *away;
        return in;
    }

    if (const auto course = lane_course(world, pos, aim != DemoAim::Free)) {
        in.move = *course;
        return in;
    }

    if (const Relay* r = world.relay()) {
        for (const PowerSurge& s : r->waves) {
            if (s.y < pos.y + 20.0f && std::abs(s.gap_x - pos.x) > 14.0f) {
                in.move = {std::clamp((s.gap_x - pos.x) / 20.0f, -1.0f, 1.0f), 0.0f};
                return in;
            }
        }
    }

    if (const auto course = tow_course(world, pos)) {
        in.move = *course;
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
    if (const Relay* r = world.relay(); r != nullptr && r->dark <= 0.0f && world.mission()->relay_plan() != nullptr &&
                                        world.mission()->relay_plan()->stage == RelayStage::Ring && (pos - Relay::kRing).length() < Relay::kOuter + 40.0f) {
        dodge += (pos - Relay::kRing).normalized() * 2.0f;  // away from its plates first of all
    }
    if (dodge.length() > 0.05f) {
        in.move = dodge.clamped(1.0f);
        return in;
    }

    if (const auto spot = convoy_spot(world, pos, aim != DemoAim::Free)) {
        Vec2 to = *spot;
        for (const Enemy& e : world.enemies()) {
            // Aside for what is about to fly into it. With guns that only point ahead it needs that place to shoot from.
            const Vec2 d = pos - e.pos;
            const float least = e.radius() + p.spec().hitbox_radius + 34.0f;
            if (aim == DemoAim::Free && !e.dead && e.targetable() && d.length() < least) {
                in.move = d.normalized();
                return in;
            }
        }
        if (aim != DemoAim::Free) {
            // It has to line up, as long as they don't stop for that.
            const Convoy& c = *world.convoy();
            const Enemy* prey = nullptr;
            for (const Enemy& e : world.enemies()) {
                if (e.targetable() && e.pos.y < pos.y - 40.0f && std::abs(e.pos.x - c.middle().x) < c.near() * 0.75f &&
                    (prey == nullptr || (e.cutting != prey->cutting ? e.cutting : std::abs(e.pos.x - pos.x) < std::abs(prey->pos.x - pos.x)))) {
                    prey = &e;
                }
            }
            if (prey != nullptr && world.toll_marks().empty()) {
                to.x = prey->pos.x;
            }
        }
        in.move.x = std::clamp((to.x - pos.x) / 30.0f, -1.0f, 1.0f);
        in.move.y = std::clamp((to.y - pos.y) / 40.0f, -1.0f, 1.0f);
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
    if (const auto& m = world.mission(); m && aim != DemoAim::Free) {
        // Without a free aim, line up under a target or a light instead.
        const auto line_up = [&](Vec2 at) {
            if (at.y < pos.y - 40.0f) {
                want_x = at.x;
            }
        };
        for (const Target& t : m->targets) {
            if (m->targets_wanted() && t.on_screen()) {
                line_up(t.pos);
            }
        }
        for (const ShowLight& light : m->lights) {
            if (light.there()) {
                line_up(light.pos);
            }
        }
    }
    if (const auto mark = relay_mark(world, pos); mark && aim != DemoAim::Free) {
        want_x = mark->x;
    }
    // With room to go down for a row of mines, or close enough that flak hits something as small as a lock.
    float want_y = world.towed() != nullptr ? 600.0f : relay_mark(world, pos) && world.hull() == Hull::Aegis ? 500.0f : World::kHeight - 140.0f;
    if (const Welder* wren = world.welder()) {
        // Closer to them than she is, but to one side, so that what misses the ship misses her too. Without a free
        // aim it has to line up, and only keeps from right in front of her.
        const float gap = aim == DemoAim::Free ? 130.0f : 48.0f;
        float side = aim == DemoAim::Free ? pos.x - wren->pos.x : want_x - wren->pos.x;
        if (std::abs(side) < 20.0f) {
            side = World::kWidth * 0.5f - wren->pos.x + 1.0f;
        }
        want_y = wren->pos.y - 120.0f;
        want_x = side < 0.0f ? std::min(want_x, wren->pos.x - gap) : std::max(want_x, wren->pos.x + gap);
        want_x = std::clamp(want_x, 40.0f, World::kWidth - 40.0f);
    }
    in.move.x = std::clamp((want_x - pos.x) / 40.0f, -1.0f, 1.0f);
    in.move.y = std::clamp((want_y - pos.y) / 60.0f, -1.0f, 1.0f);
    return in;
}

}  // namespace shooter
