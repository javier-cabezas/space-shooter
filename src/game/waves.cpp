#include "game/waves.hpp"

#include <algorithm>

#include "game/background.hpp"

namespace shooter {

Difficulty difficulty(int wave) {
    wave = std::max(wave, 1);
    const auto n = static_cast<float>(wave - 1);
    Difficulty d;
    d.loop = (wave - 1) / kBossEvery;
    d.budget = std::min(8 + 3 * (wave - 1), 48);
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

WavePlan make_wave(int number, Rng& rng) {
    WavePlan plan;
    plan.number = std::max(number, 1);
    plan.boss = is_boss_wave(plan.number);
    if (plan.boss) {
        return plan;
    }
    const Difficulty d = difficulty(plan.number);
    int budget = d.budget;
    while (true) {
        int total = 0;
        for (const auto& f : kFormations) {
            if (f.min_wave <= plan.number && f.cost <= budget) {
                total += f.weight;
            }
        }
        if (total == 0) {
            break;  // nothing affordable is left
        }
        int pick = std::min(static_cast<int>(rng.unit() * static_cast<float>(total)), total - 1);
        for (const auto& f : kFormations) {
            if (f.min_wave > plan.number || f.cost > budget) {
                continue;
            }
            if ((pick -= f.weight) < 0) {
                const float half = formation_half_width(f.formation);
                WaveGroup g;
                g.formation = f.formation;
                g.delay = plan.groups.empty() ? 0.0f : d.group_gap * rng.range(0.85f, 1.15f);
                g.x = rng.range(half + 20.0f, BackgroundSim::kWidth - half - 20.0f);
                plan.groups.push_back(g);
                budget -= f.cost;
                break;
            }
        }
    }
    return plan;
}

}  // namespace shooter
