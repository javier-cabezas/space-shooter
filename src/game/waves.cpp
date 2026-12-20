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
    d.group_gap = std::max(0.9f, 2.4f - 0.08f * n);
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
        case Formation::DartSweep: return 170.0f;
        case Formation::FighterPair: return 70.0f;
        case Formation::FighterTrio: return 120.0f;
        case Formation::TankEscort: return 70.0f + 63.0f;
        case Formation::TankPair: return 140.0f;
    }
    return 60.0f;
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

/// Where a formation goes: anywhere it fits, or (when `pair` is set and there's room) beside the
/// previous formation on the far side of the field, entering with it.
WaveGroup place(const FormationSpec& f, const Difficulty& d, const std::vector<WaveGroup>& groups, bool pair,
                Rng& rng) {
    const float half = formation_half_width(f.formation);
    WaveGroup g;
    g.formation = f.formation;
    if (pair && !groups.empty()) {
        const WaveGroup& prev = groups.back();
        const float prev_half = formation_half_width(prev.formation);
        constexpr float kGap = 10.0f;  // between the two formations
        constexpr float kEdge = 20.0f;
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
    }
    g.delay = groups.empty() ? 0.0f : d.group_gap * rng.range(0.85f, 1.15f);
    g.x = rng.range(half + 20.0f, kFieldWidth - half - 20.0f);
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
                // The signature formation that opens the second half enters on its own.
                const bool can_pair =
                    plan.number >= kPairFromWave && !plan.groups.empty() && !plan.groups.back().breather;
                const bool pair = can_pair && rng.unit() < kPairChance;
                plan.groups.push_back(place(f, d, plan.groups, pair, rng));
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
        WaveGroup g = place(*sig, d, plan.groups, false, rng);
        g.delay = 0.0f;
        g.breather = true;
        plan.groups.push_back(g);
        budget -= sig->cost;
    }
    draw_formations(plan, d, budget, rng);
    return plan;
}

}  // namespace shooter
