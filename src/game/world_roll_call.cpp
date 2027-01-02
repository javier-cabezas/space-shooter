// Roll Call: Kane's scow, the flight recorders and mines that it throws, and what has been found of nine squadrons.

#include <algorithm>
#include <cmath>

#include "game/story.hpp"
#include "game/world.hpp"

namespace shooter {

// ---------------------------------------------------------------- how it stands

float Recorder::strain() const {
    if (pieces <= 1) {
        return 0.0f;
    }
    const float t = std::clamp(age / kStrapSeconds, 0.0f, 1.0f);
    return (3.0f + 24.0f * t * t) * std::sin(age * (3.0f + 1.5f * t));
}

bool Scow::touches(Vec2 at, float radius) const {
    return std::abs(at.x - pos.x) < kHalfWidth + radius && std::abs(at.y - pos.y) < kHalfHeight + radius;
}

int RollCall::falling(int squadron) const {
    int n = 0;
    for (const Recorder& d : recorders) {
        n += !d.gone && d.kind != RecorderKind::Kane && d.squadron == squadron ? d.pieces : 0;
    }
    return n;
}

int RollCall::spare(const RollPlan& plan) const {
    int left = scow ? scow->load : 0;
    for (int s = plan.first; s < plan.first + plan.squadrons; ++s) {
        left -= wanted(s);  // what is in the air may still be caught
    }
    return left;
}

bool RollCall::complete(const RollPlan& plan) const {
    for (int s = plan.first; s < plan.first + plan.squadrons; ++s) {
        if (!done(s)) {
            return false;
        }
    }
    return last || !plan.last;
}

// ---------------------------------------------------------------- the scow

void World::restock_scow(MissionState& m) {
    RollCall& t = m.roll;
    const RollPlan& plan = *m.roll_plan();
    for (int s = 0; s < RollCall::kSquadrons; ++s) {
        // From a later act, all of those before it have been found.
        t.found[static_cast<std::size_t>(s)] = s < plan.first ? RollCall::kPieces : 0;
    }
    if (!t.scow) {
        t.scow = Scow{.pos = {kWidth * 0.5f, Scow::kStart}};
    }
    t.scow->load = plan.load;
    t.scow->throws = 0;
    t.scow->timer = Scow::kFirstThrow + (t.scow->there() ? kMissionIntroSeconds - 1.0f : 0.0f);
    t.scow->shaken = 0.0f;
    t.scow->since = t.scow->there() ? -kMissionIntroSeconds : 0.0f;  // nothing is shaken out while the act is announced
}

void World::shake_scow(float damage) {
    Scow& scow = *mission_->roll.scow;
    scow.flash = Scow::kFlashSeconds;
    if (scow.age < Scow::kFirstThrow || scow.since < 0.0f) {
        return;  // on its way in, and while an act is announced, it holds together
    }
    scow.shaken += damage;
    if (scow.shaken < Scow::kShake * wave_.difficulty.enemy_hp || scow.since < Scow::kLeastGap * mission_->roll_plan()->gap) {
        return;
    }
    scow.shaken = 0.0f;
    scow.timer = 0.0f;
    cue(Cue::ScowShaken);
}

void World::throw_recorder(MissionState& m, const RollPlan& plan) {
    RollCall& t = m.roll;
    Scow& scow = *t.scow;
    const Vec2 from = scow.pos + Vec2{rng_.range(-34.0f, 34.0f), 30.0f};
    const float land = std::clamp(scow.pos.x + rng_.range(-210.0f, 210.0f), 60.0f, kWidth - 60.0f);
    if (plan.mines > 0 && scow.throws % plan.mines == plan.mines - 1) {
        ++scow.throws;
        scow.timer = plan.gap * 0.6f;
        scow.since = 0.0f;
        Parcel mine;
        mine.gift = true;
        mine.pos = from;
        mine.anchor_x = from.x;
        mine.drift = (land - from.x) / 6.0f;
        m.parcels.push_back(mine);
        return;
    }
    // Whose, by how many of them are missing.
    int all = 0;
    for (int s = plan.first; s < plan.first + plan.squadrons; ++s) {
        all += std::max(t.wanted(s), 0);
    }
    Recorder d;
    d.pos = from;
    d.anchor_x = from.x;
    d.spin = rng_.range(70.0f, 150.0f);
    d.spin = rng_.unit() < 0.5f ? -d.spin : d.spin;  // a line of its own: the order of the draws has to be the same everywhere
    if (all > 0) {  // there is that much aboard, or the mission is lost
        int pick = std::min(static_cast<int>(rng_.unit() * static_cast<float>(all)), all - 1);
        d.squadron = plan.first;
        while (pick >= std::max(t.wanted(d.squadron), 0)) {
            pick -= std::max(t.wanted(d.squadron), 0);
            ++d.squadron;
        }
        d.pieces = std::min(plan.bundle, t.wanted(d.squadron));
        d.kind = static_cast<RecorderKind>(scow.throws % 3);
        const bool ninth = d.squadron == RollCall::kSquadrons - 1;
        d.patched = ninth;
        d.fall = d.pieces > 1 ? Recorder::kBundleFall : ninth ? Recorder::kNinthFall : Recorder::kFall;
        scow.load -= d.pieces;
    } else if (plan.last && !t.last && t.squadrons_found() == RollCall::kSquadrons &&
               std::ranges::none_of(t.recorders, [](const Recorder& o) { return o.kind == RecorderKind::Kane; })) {
        d.kind = RecorderKind::Kane;
        d.squadron = RollCall::kSquadrons - 1;
        d.fall = Recorder::kLastFall;
        d.patched = true;
        cue(Cue::LastThrown);
    } else {
        scow.timer = 0.3f;  // all of it is in the air, or found
        return;
    }
    // It is where it lands by the time that it has lost its speed.
    d.drift = (land - from.x) * (d.pieces > 1 ? 0.5f : 1.0f);
    ++scow.throws;
    scow.timer = plan.gap;
    scow.since = 0.0f;
    t.recorders.push_back(d);
}

// ---------------------------------------------------------------- the recorders

void World::burst_bundle(MissionState& m, std::size_t at, int broken) {
    // By index: they join the list that the bundle is in.
    const Recorder bundle = m.roll.recorders[at];
    m.roll.recorders[at].gone = true;
    const int left = bundle.pieces - broken;
    const float side = bundle.strain() < 0.0f ? -1.0f : 1.0f;
    for (int i = 0; i < left; ++i) {
        Recorder d;
        d.kind = static_cast<RecorderKind>(i % 3);
        d.squadron = bundle.squadron;
        // Out to both sides, the furthest to the one that it was twisted to.
        const float k = left > 1 ? 2.0f * static_cast<float>(i) / static_cast<float>(left - 1) - 1.0f : side;
        d.pos = bundle.pos + Vec2{k * 14.0f, -4.0f * static_cast<float>(i)};
        d.anchor_x = d.pos.x;
        d.drift = (k + 0.25f * side) * Recorder::kSpill;
        d.fall = Recorder::kSpillFall + 9.0f * static_cast<float>(i % 3);
        d.spin = (i % 2 == 0 ? 1.0f : -1.0f) * (160.0f + 30.0f * static_cast<float>(i));
        m.roll.recorders.push_back(d);
    }
    cue(Cue::BundleBroke);
}

void World::lose_recorder(MissionState& m, const Recorder& d) {
    explode(d.pos, 26.0f, 5, Blast::Casing);
    if (d.squadron == RollCall::kSquadrons - 1 && m.outcome == MissionState::Outcome::Flying) {
        if (!m.bonus_missed) {
            say(mishap_call(m.spec->id));
        }
        m.bonus_missed = true;
    }
}

bool World::recorder_stops(Bullet& b) {
    if (!mission_ || b.from_player()) {
        return false;  // the ship's own go by them
    }
    MissionState& m = *mission_;
    for (std::size_t i = 0; i < m.roll.recorders.size(); ++i) {
        Recorder& d = m.roll.recorders[i];
        if (d.gone || d.pos.y < 0.0f || !circles_overlap(b.pos, b.radius, d.pos, d.radius() * Recorder::kFrail)) {
            continue;
        }
        b.dead = true;
        effects_.hit(b);
        if (d.patched && !d.cracked) {
            d.cracked = true;
            effects_.explode(d.pos, 14.0f, Blast::Casing);
            return true;
        }
        lose_recorder(m, d);
        if (d.pieces > 1) {
            burst_bundle(m, i, 1);
        } else {
            d.gone = true;
        }
        return true;
    }
    return false;
}

std::optional<Vec2> World::recorder_target(Vec2 from) const {
    const RollPlan* plan = mission_ && mission_->outcome == MissionState::Outcome::Flying ? mission_->roll_plan() : nullptr;
    if (plan == nullptr || !plan->shot_at) {
        return std::nullopt;
    }
    constexpr float kReach = 240.0f;
    constexpr float kShot = 200.0f;  // about how fast it gets there
    std::optional<Vec2> best;
    float least = player_.alive() ? std::min((player_.position() - from).length(), kReach) : kReach;
    for (const Recorder& d : mission_->roll.recorders) {
        const float far = (d.pos - from).length();
        if (!d.gone && d.pos.y > 0.0f && d.pos.y < kHeight - 40.0f && far < least) {
            least = far;
            best = d.pos + Vec2{0.0f, d.fall * std::min(far / kShot, 1.5f)};
        }
    }
    return best;
}

void World::drift_recorders(MissionState& m, float dt) {
    RollCall& t = m.roll;
    t.age += dt;
    for (float& lit : t.lit) {
        lit = std::max(lit - dt, 0.0f);
    }
    for (Filed& s : t.filed) {
        s.age += dt;
    }
    std::erase_if(t.filed, [](const Filed& s) { return s.age >= Filed::kSeconds; });
    if (t.scow) {
        Scow& scow = *t.scow;
        scow.flash = std::max(scow.flash - dt, 0.0f);
        if (m.outcome == MissionState::Outcome::Won) {
            scow.pos.y -= Scow::kSpeed * 1.6f * dt;  // it has nothing left to stay for
        } else {
            scow.pos.y = std::min(scow.pos.y + Scow::kSpeed * dt, Scow::kHeight);
            if (scow.there()) {
                scow.age += dt;
                scow.since += dt;
                scow.pos.x = kWidth * 0.5f + Scow::kSway * std::sin(scow.age * 0.42f);
            }
        }
    }
    const std::size_t falling = t.recorders.size();
    for (std::size_t i = 0; i < falling; ++i) {
        Recorder& d = t.recorders[i];
        if (d.gone) {
            continue;  // a shot has broken it this tick
        }
        d.age += dt;
        d.pos.y += d.fall * dt;
        d.anchor_x = std::clamp(d.anchor_x + d.drift * dt, 34.0f, kWidth - 34.0f);
        d.drift *= std::exp(-1.0f * dt);
        d.pos.x = d.anchor_x + (d.pieces > 1 ? 0.0f : std::sin(d.age * 2.1f) * Recorder::kSway * std::min(d.age, 1.0f));
        if (d.pos.y > kHeight + 24.0f) {
            d.gone = true;
            lose_recorder(m, d);
        } else if (d.pieces > 1 && d.age >= Recorder::kStrapSeconds) {
            burst_bundle(m, i, 0);
        }
    }
    std::erase_if(t.recorders, [](const Recorder& d) { return d.gone; });
}

void World::update_roll_call(MissionState& m, float dt) {
    RollCall& t = m.roll;
    const RollPlan& plan = *m.roll_plan();
    if (t.spare(plan) < 0) {  // before anything else is thrown: there isn't that much aboard
        lose_mission(MissionState::Loss::RecordersLost);
        return;
    }
    if (t.scow && t.scow->there() && (t.scow->timer -= dt) <= 0.0f) {
        throw_recorder(m, plan);
    }
    const float reach = player_.spec().hitbox_radius + 8.0f;
    for (Recorder& d : t.recorders) {
        if (!player_on_field()) {
            break;
        }
        tractor(d.pos, d.anchor_x, d.radius(), dt);
        if (!circles_overlap(d.pos, d.radius(), player_.position(), reach)) {
            continue;
        }
        d.gone = true;
        const auto s = static_cast<std::size_t>(d.squadron);
        effects_.sound(Sound::Catch, d.pos.x);
        if (d.kind == RecorderKind::Kane) {
            t.last = true;
            t.lit[s] = RollCall::kLitSeconds;
        } else {
            const bool before = t.done(d.squadron);
            t.found[s] = std::min(t.found[s] + d.pieces, RollCall::kPieces);
            if (!before && t.done(d.squadron)) {
                t.lit[s] = RollCall::kLitSeconds;
                score_ += 500;
                rumble({0.2f, 0.4f, 0.2f});
                cue(Cue::SquadronFound);
            }
        }
        score_ += static_cast<std::uint64_t>(50 * d.pieces);
        for (int i = 0; i < d.pieces; ++i) {
            t.filed.push_back({d.pos - Vec2{0.0f, 7.0f * static_cast<float>(i)}, d.pieces > 1 ? static_cast<RecorderKind>(i % 3) : d.kind, d.squadron,
                                -0.05f * static_cast<float>(i)});
        }
        effects_.spark({d.pos, {-40.0f, -70.0f}, 0.0f, 0.35f});
        effects_.spark({d.pos, {40.0f, -70.0f}, 0.0f, 0.35f});
    }
    std::erase_if(t.recorders, [](const Recorder& d) { return d.gone; });
    for (Parcel& p : m.parcels) {
        if (p.taken || !player_on_field() || !circles_overlap(p.pos, Parcel::kRadius, player_.position(), reach)) {
            continue;
        }
        p.taken = true;
        explode(p.pos, 40.0f, 10, Blast::Fire);
        rumble({0.4f, 0.4f, 0.15f});
        // It blows up two recorders of the squadron that has the most without being complete.
        int most = -1;
        for (int s = plan.first; s < plan.first + plan.squadrons; ++s) {
            const int n = t.found[static_cast<std::size_t>(s)];
            if (!t.done(s) && n > 0 && (most < 0 || n > t.found[static_cast<std::size_t>(most)])) {
                most = s;
            }
        }
        if (most >= 0) {
            int& found = t.found[static_cast<std::size_t>(most)];
            found = std::max(found - 2, 0);
            lose_recorder(m, {.squadron = most, .pos = p.pos});
        }
    }
    std::erase_if(m.parcels, [](const Parcel& p) { return p.taken; });
    if (t.complete(plan)) {
        next_act();
    } else if (t.spare(plan) < 0) {
        lose_mission(MissionState::Loss::RecordersLost);
    }
}

}  // namespace shooter
