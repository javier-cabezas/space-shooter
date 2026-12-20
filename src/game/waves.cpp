#include "game/waves.hpp"

#include <algorithm>

#include "game/field.hpp"

namespace shooter {

Difficulty difficulty(int wave) {
    wave = std::max(wave, 1);
    const auto n = static_cast<float>(wave - 1);
    Difficulty d;
    d.loop = (wave - 1) / kBossEvery;
    d.budget = std::min(22 + 8 * (wave - 1), 130);
    d.group_gap = std::max(1.1f, 2.4f - 0.08f * n);
    d.enemy_hp = std::min(1.0f + 0.08f * n, 3.0f);
    d.fire_interval = std::max(0.55f, 1.0f - 0.035f * n);
    d.shot_speed = std::min(1.0f + 0.025f * n, 1.5f);
    d.boss_hp = 700.0f * (1.0f + 0.6f * static_cast<float>(d.loop));
    return d;
}

float formation_half_width(Formation f) {
    switch (f) {
        // Drone formations: outermost lane, plus the weave (46) and a drone's radius (17).
        case Formation::DroneColumn: return 63.0f;
        case Formation::DroneVee: return 96.0f + 63.0f;
        case Formation::DroneWall: return 144.0f + 63.0f;
        case Formation::DartPair: return 40.0f;
        case Formation::DartSweep: return 160.0f + 14.0f;  // outer darts at 2.5 lanes of 64, plus a radius
        case Formation::FighterPair: return 70.0f;
        case Formation::FighterTrio: return 120.0f;
        case Formation::TankEscort: return 70.0f + 63.0f;
        case Formation::TankPair: return 140.0f;
        case Formation::SplitterDrop: return 50.0f + 25.0f;
        // Sowers cross the whole field: the formation always sits in the middle and never pairs.
        case Formation::SowerRun: return kFieldWidth * 0.5f - 20.0f;
        // The strafe (120), the escort's offset (28) and a fighter's radius (20).
        case Formation::WardenScreen: return 120.0f + 28.0f + 20.0f;
        case Formation::LancerPair: return 110.0f + 17.0f;
    }
    return 60.0f;
}

bool is_heavy(Formation f) {
    switch (f) {
        case Formation::TankEscort:
        case Formation::TankPair:
        case Formation::WardenScreen:
        case Formation::LancerPair:
            return true;
        default:
            return false;
    }
}

const FormationSpec* signature_formation(int number, int budget) {
    const FormationSpec* best = nullptr;
    for (const auto& f : kFormations) {
        if (f.min_wave > number || f.cost > budget) {
            continue;
        }
        if (best == nullptr || f.min_wave > best->min_wave || (f.min_wave == best->min_wave && f.cost > best->cost)) {
            best = &f;
        }
    }
    return best;
}

namespace {

enum class Entry {
    Spaced,  // a group gap after the previous formation
    Paired,  // with the previous formation, on the far side of the field, if there's room
    Now,     // straight away (the first formation, and the signature after the breather)
};

/// Where and when a formation enters. A pairing that doesn't fit falls back to Spaced.
WaveGroup place(const FormationSpec& f, const Difficulty& d, const std::vector<WaveGroup>& groups, Entry entry,
                Rng& rng) {
    constexpr float kEdge = 20.0f;  // from a formation's outer edge to the field's
    constexpr float kGap = 10.0f;   // between two formations entering together
    const float half = formation_half_width(f.formation);
    WaveGroup g;
    g.formation = f.formation;
    if (entry == Entry::Paired && !groups.empty()) {
        const WaveGroup& prev = groups.back();
        const float prev_half = formation_half_width(prev.formation);
        float lo = 0.0f;
        float hi = 0.0f;
        if (prev.x < kFieldWidth * 0.5f) {
            lo = prev.x + prev_half + kGap + half;
            hi = kFieldWidth - half - kEdge;
        } else {
            lo = half + kEdge;
            hi = prev.x - prev_half - kGap - half;
        }
        if (lo <= hi) {
            g.x = rng.range(lo, hi);
            g.delay = 0.0f;
            return g;
        }
        entry = Entry::Spaced;
    }
    if (entry == Entry::Spaced && !groups.empty()) {
        g.delay = d.group_gap * rng.range(0.85f, 1.15f);
    }
    g.x = rng.range(half + kEdge, kFieldWidth - half - kEdge);
    return g;
}

/// Draws unlocked formations by weight until nothing affordable is left in `budget`.
void draw_formations(WavePlan& plan, const Difficulty& d, int& budget, Rng& rng) {
    while (true) {
        int total = 0;
        for (const auto& f : kFormations) {
            if (f.min_wave <= plan.number && f.cost <= budget) {
                total += f.weight;
            }
        }
        if (total == 0) {
            return;  // nothing affordable is left
        }
        int pick = std::min(static_cast<int>(rng.unit() * static_cast<float>(total)), total - 1);
        for (const auto& f : kFormations) {
            if (f.min_wave > plan.number || f.cost > budget) {
                continue;
            }
            if ((pick -= f.weight) < 0) {
                // At most two formations enter together: never beside the signature formation,
                // beside one that is already half of a pair, or two heavy formations at once.
                bool can_pair = plan.number >= kPairFromWave && !plan.groups.empty();
                if (can_pair) {
                    const WaveGroup& prev = plan.groups.back();
                    const bool prev_paired = plan.groups.size() >= 2 && prev.delay == 0.0f && !prev.breather;
                    can_pair = !prev.breather && !prev_paired && !(is_heavy(prev.formation) && is_heavy(f.formation));
                }
                const bool pair = can_pair && rng.unit() < kPairChance;
                Entry entry = Entry::Spaced;
                if (plan.groups.empty()) {
                    entry = Entry::Now;
                } else if (pair) {
                    entry = Entry::Paired;
                }
                plan.groups.push_back(place(f, d, plan.groups, entry, rng));
                budget -= f.cost;
                break;
            }
        }
    }
}

}  // namespace

WavePlan make_wave(int number, Rng& rng) {
    WavePlan plan;
    plan.number = std::max(number, 1);
    plan.boss = is_boss_wave(plan.number);
    if (plan.boss) {
        return plan;
    }
    const Difficulty d = difficulty(plan.number);
    // First half: half the budget. What it leaves unspent carries into the second half.
    int first = d.budget / 2;
    draw_formations(plan, d, first, rng);
    int budget = d.budget - (d.budget / 2 - first);
    // Second half: the signature formation after a breather, then the rest.
    if (const FormationSpec* sig = signature_formation(plan.number, budget); sig != nullptr && !plan.groups.empty()) {
        WaveGroup g = place(*sig, d, plan.groups, Entry::Now, rng);
        g.breather = true;
        plan.groups.push_back(g);
        budget -= sig->cost;
    }
    draw_formations(plan, d, budget, rng);
    return plan;
}

}  // namespace shooter
