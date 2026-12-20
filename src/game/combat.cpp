#include "game/combat.hpp"

namespace shooter {

std::vector<Muzzle> primary_volley(Hull hull, int level) {
    level = std::clamp(level, 1, kMaxWeaponLevel);
    std::vector<Muzzle> out;
    out.reserve(8);
    switch (hull) {
        case Hull::Lance: {
            // Parallel lasers first (9 units apart, tighter than the level-1 twin guns' 16 so
            // four still fit the nose), then angled outer pairs outside the parallel ones.
            const int parallel = level >= 4 ? 4 : (level >= 2 ? 3 : 2);
            const float gap = 9.0f;
            const float centre = static_cast<float>(parallel - 1) * 0.5f;
            for (int i = 0; i < parallel; ++i) {
                out.push_back({(static_cast<float>(i) - centre) * gap, 0.0f});
            }
            if (level >= 3) {
                out.push_back({-18.0f, -6.0f});
                out.push_back({18.0f, 6.0f});
            }
            if (level >= 5) {
                out.push_back({-22.0f, -14.0f});
                out.push_back({22.0f, 14.0f});
            }
            break;
        }
        case Hull::Aegis:
        case Hull::Wisp: {
            // One more shot per level, fanned at the hull's spread.
            const PrimaryWeapon& w = primary_weapon(hull);
            const int shots = w.shots + level - 1;
            const float centre = static_cast<float>(shots - 1) * 0.5f;
            for (int i = 0; i < shots; ++i) {
                const float k = static_cast<float>(i) - centre;
                out.push_back({k * w.offset_x, k * w.spread_deg});
            }
            break;
        }
    }
    return out;
}

PowerUpKind roll_power_up(Rng& rng) {
    int total = 0;
    for (const auto& p : kPowerUps) {
        total += p.weight;
    }
    auto pick = static_cast<int>(rng.unit() * static_cast<float>(total));
    for (const auto& p : kPowerUps) {
        if (pick < p.weight) {
            return p.kind;
        }
        pick -= p.weight;
    }
    return kPowerUps.back().kind;
}

}  // namespace shooter
