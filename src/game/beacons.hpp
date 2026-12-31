#pragma once

#include <array>

#include "core/math.hpp"

namespace shooter {

// Keeping Count: you and Tanaka race down a lane and shoot out Kane's beacons. Each counts for whoever puts it out.
// The beacons themselves are things of the lane (LaneThing). World runs the race (world_beacons.cpp).

/// What one heat of the race brings besides what stands in the lane.
struct HeatPlan {
    int runners = 0;         // messengers that set off up the lane with the alarm
    float first_runner = 0;  // lane seconds into the act that the first one comes at,
    float gap = 0;           // and from one to the next
    float pace = 1.1f;       // how fast Tanaka flies in it, as the speed of the lane is counted
};

/// How the race is going.
struct BeaconRace {
    static constexpr int kHeats = 3;
    static constexpr int kToWin = 2;               // of those, for the bonus
    static constexpr float kOwnSeconds = 3.0f;     // a beacon that you put out keeps the alarm back this long,
    static constexpr float kHerSeconds = 2.0f;     // and one of hers this long
    static constexpr float kLitSeconds = 3.0f;     // one that is left lit brings it this much closer,
    static constexpr float kEscapeSeconds = 8.0f;  // and a messenger that gets away this much
    static constexpr int kRunnerWorth = 3;         // beacons that a messenger counts for
    // Tanaka on the screen: she pulls ahead or drops back as she flies faster or slower than you.
    static constexpr float kFront = 190.0f;        // as far up as she goes,
    static constexpr float kBack = 800.0f;         // and as far down
    static constexpr float kPlace = 540.0f;        // she likes it best here,
    static constexpr float kHold = 0.0011f;        // and flies this much faster for each unit below it, or slower above it
    static constexpr float kMastRoom = 190.0f;     // she stays this far under the lamps at the end
    static constexpr float kSpeed = 290.0f;        // from side to side, units a second
    static constexpr float kHitbox = 13.0f;
    static constexpr float kCooldown = 0.18f;
    static constexpr float kDamage = 2.4f;         // times the wave's enemy hit point scale
    static constexpr float kReachDeg = 32.0f;
    static constexpr float kPush = 0.02f;          // she flies this much faster for each beacon that she is behind,
    static constexpr float kMostPush = 0.10f;      // or slower for each that she is ahead, up to this
    static constexpr float kKeen = 0.12f;          // and shoots so much faster, or slower,
    static constexpr float kMostKeen = 0.6f;       // up to this
    // Right behind her there is less in the way.
    static constexpr float kWakeHalf = 30.0f;      // how far to either side of her that is,
    static constexpr float kWakeNear = 34.0f;      // and from here
    static constexpr float kWakeFar = 260.0f;      // to here behind her
    static constexpr float kWakeSeconds = 0.6f;    // until it has its whole effect
    static constexpr float kHelpSeconds = 6.0f;    // she drops back to a ship in trouble for this long
    // A messenger. It comes from behind, and gets away over the top unless you keep up with it.
    static constexpr float kRunnerPace = 1.12f;
    static constexpr float kRunnerHurry = 0.03f;   // it goes this much faster every second
    static constexpr float kRunnerLow = 430.0f;    // it never lets you closer than this
    static constexpr float kRunnerSpeed = 300.0f;  // from side to side, and as it overtakes
    static constexpr float kRunnerWarn = 1.2f;     // seconds that the edge blinks before it is here

    int own = 0;   // beacons put out in this heat
    int hers = 0;
    std::array<int, kHeats> heats{};  // 1 for one that you won, -1 for one of hers, 0 for a draw or one still to come
    int lit = 0;       // that were left on, by both of you, since the start
    int escaped = 0;   // messengers likewise
    int runners = 0;   // that have set off in this act
    float warning = 0.0f;  // seconds until the next one is here, or 0
    float runner_x = 0.0f;  // and where it will be
    float drag = 0.0f;  // seconds until Tanaka has made up for a crash
    float help = 0.0f;  // seconds that she stays with a ship in trouble
    bool helped = false;  // she has done so in this act
    int last_hull = 0;  // of the ship, to know when it gets into trouble

    [[nodiscard]] int won() const {
        int n = 0;
        for (const int h : heats) {
            n += h > 0 ? 1 : 0;
        }
        return n;
    }
    [[nodiscard]] int lost() const {
        int n = 0;
        for (const int h : heats) {
            n += h < 0 ? 1 : 0;
        }
        return n;
    }
};

}  // namespace shooter
