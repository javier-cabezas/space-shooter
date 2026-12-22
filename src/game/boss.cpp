#include "game/boss.hpp"

#include <algorithm>

namespace shooter {

namespace {

using enum BossMove;
using enum BossFire;

// The Dreadnought: a machine. No showing off, only guns, drones and coming straight down.
constexpr std::array kMachine1{
    BossStep{Drift, Guns, 8.0f},
};
constexpr std::array kMachine2{
    BossStep{Drift, Spiral, 7.5f},
    BossStep{Dive},
};
constexpr std::array kMachine3{
    BossStep{Drift, Rage, 5.0f},
    BossStep{Dive},
    BossStep{Dive},
};

// The Victory: Kane puts a spotlight on whoever he is about to shoot, flies a lap of honour once
// his guns are gone, and ends with everything at once.
constexpr std::array kKane1{
    BossStep{Drift, Guns, 4.0f},
    BossStep{Spotlights, Guns, 0.0f, 1},
    BossStep{Drift, Guns, 3.0f},
    BossStep{Spotlights, Guns, 0.0f, 2},
};
constexpr std::array kKane2{
    BossStep{Lap, Fireworks},
    BossStep{Drift, Spiral, 5.5f},
    BossStep{Spotlights, Fireworks, 0.0f, 2},
    BossStep{Drift, Spiral, 5.5f},
    BossStep{Spotlights, Fireworks, 0.0f, 3},
};
constexpr std::array kKane3{
    BossStep{Dive},
    BossStep{Drift, Rage, 4.5f},
    BossStep{Spotlights, Fireworks, 0.0f, 3},
    BossStep{Dive},
    BossStep{Dive},
    BossStep{Spotlights, Rage, 0.0f, 2},
    BossStep{Lap, Fireworks},
};

constexpr std::array kBosses{
    BossSpec{BossKind::Dreadnought, "DREADNOUGHT", 1.0f, 50.0f, {kMachine1, kMachine2, kMachine3}},
    BossSpec{BossKind::Victory, "THE VICTORY", 2.0f, 93.0f, {kKane1, kKane2, kKane3}},
};

}  // namespace

const BossSpec& boss_spec(BossKind kind) { return *std::ranges::find(kBosses, kind, &BossSpec::kind); }

Vec2 Boss::lap_point(int n) const {
    const float ahead = kFieldWidth * 0.5f + lap_side * (kFieldWidth * 0.5f - kLapMargin);
    const float back = kFieldWidth - ahead;
    switch (n) {
        case 1: return {ahead, kStationY};
        case 2: return {ahead, kLapBottom};
        case 3: return {back, kLapBottom};
        case 4: return {back, kStationY};
        default: return {kFieldWidth * 0.5f, kStationY};
    }
}

std::optional<Vec2> Boss::weak_point(Vec2 from) const {
    if (!vulnerable()) {
        return std::nullopt;
    }
    if (!armoured()) {
        return pos + kEyeOffset;
    }
    std::optional<Vec2> best;
    for (int i = 0; i < kGuns; ++i) {
        if (gun_working(i) && (!best || (gun_pos(i) - from).length() < (*best - from).length())) {
            best = gun_pos(i);
        }
    }
    return best;
}

int Boss::gun_at(Vec2 p, float r) const {
    for (int i = 0; i < kGuns; ++i) {
        if (gun_working(i) && (p - gun_pos(i)).length() < r + kGunBoxes[static_cast<std::size_t>(i)].radius) {
            return i;
        }
    }
    return -1;
}

bool Boss::overlaps(Vec2 p, float r) const {
    const auto touches = [&](const Circle& c) {
        const Vec2 d = p - (pos + c.offset);
        const float rr = r + c.radius;
        return d.x * d.x + d.y * d.y < rr * rr;
    };
    return std::ranges::any_of(kHitboxes, touches);
}

}  // namespace shooter
