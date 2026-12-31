#pragma once

#include <algorithm>
#include <array>
#include <optional>

#include "core/math.hpp"

namespace shooter {

// Straight Through: three freighters with food and water for a town that Kane has closed the lane to. They only go on
// while your ship is with them, so everything that you go after costs time. World runs it (world_convoy.cpp).

/// What is between them and the end of one act of an Escort mission.
struct ConvoyPlan {
    float seconds = 90.0f;     // on the move, to be through it
    int gates = 0;             // of Kane's, across the lane
    float first_gate = 6.0f;   // seconds on the move until the first,
    float gate_every = 24.0f;  // and from one to the next
    bool lame = false;         // one of them is damaged and the others go on ahead
};

/// One of the freighters.
struct Freighter {
    static constexpr float kRadius = 24.0f;    // of what can be hit: two of them, one behind the other
    static constexpr float kHalfLength = 20.0f;
    static constexpr float kHull = 52.0f;      // hits that it takes,
    static constexpr float kBearHull = 78.0f;  // and Bear's, which goes first
    static constexpr float kSpeed = 130.0f;    // to its place among the others
    static constexpr float kFlashSeconds = 0.1f;
    static constexpr float kBumpSeconds = 0.5f;

    Vec2 pos;
    Vec2 vel;
    float hull = kHull;
    float whole = kHull;
    float flash = 0.0f;
    float bump = 0.0f;   // until something large that it is in contact with hurts it again
    bool lost = false;
    bool ahead = false;  // gone on ahead, and off the field

    [[nodiscard]] bool here() const { return !lost && !ahead; }
    /// It isn't still above the screen on its way back.
    [[nodiscard]] bool in_reach() const { return here() && pos.y > 0.0f; }
};

/// One of Kane's toll gates: a bar across the lane with guns on it, and a curtain in front that no shot gets through.
struct TollGate {
    static constexpr int kGuns = 4;
    static constexpr float kGunRadius = 23.0f;
    static constexpr float kGunHp = 28.0f;       // times the wave's enemy hit point scale
    static constexpr float kFlakForce = 2.0f;    // the flak of the heavy ship bursts them, as it does the parts of the relay
    static constexpr float kFireSeconds = 2.6f;
    static constexpr float kReach = 320.0f;      // how far its guns shoot
    static constexpr float kCurtain = 170.0f;    // how far in front of the bar it hangs, once that is in its place
    static constexpr float kFromY = -60.0f;      // it comes in from here, with the curtain rolled up,
    static constexpr float kArriveY = 165.0f;    // it comes down to here by itself,
    static constexpr float kArrive = 90.0f;      // so many units a second,
    static constexpr float kFlow = 22.0f;        // and from there on as they fly up to it
    static constexpr float kFlashSeconds = 0.08f;

    struct Gun {
        float hp = kGunHp;
        float facing = 3.14159f;  // radians clockwise from up
        float timer = 1.5f;
        float flash = 0.0f;
        [[nodiscard]] bool gone() const { return hp <= 0.0f; }
    };

    float y = kFromY;
    std::array<Gun, kGuns> guns{};
    float open = 0.0f;  // seconds since the last gun went, or 0 while it is shut

    [[nodiscard]] bool shut() const { return open <= 0.0f; }
    [[nodiscard]] float curtain() const { return y + kCurtain * std::clamp((y - kFromY) / (kArriveY - kFromY), 0.0f, 1.0f); }
    [[nodiscard]] Vec2 gun_pos(int i) const { return {90.0f + 140.0f * static_cast<float>(i), y}; }
    /// Whether something at `at` is behind the curtain, where its guns can be hit.
    [[nodiscard]] bool inside(Vec2 at) const { return at.y < curtain(); }
};

struct Convoy {
    static constexpr int kShips = 3;              // Bear's comes first
    static constexpr float kNear = 200.0f;        // how close to the middle of them your ship has to be,
    static constexpr float kNearLame = 150.0f;    // and to the damaged one
    static constexpr float kFlow = 54.0f;         // how fast an open gate goes by, units a second
    static constexpr float kHomeY = 650.0f;
    static constexpr float kSway = 80.0f;         // how far they go to each side,
    static constexpr float kSwayLame = 165.0f;    // and the damaged one, which can't hold its course
    static constexpr float kBoardSeconds = 1.1f;  // between one hit of a raider at its side and the next
    static constexpr float kMendAct = 0.5f;       // of what is missing, that is mended before the next act
    static constexpr float kStallEvery = 21.0f;   // seconds on the move until the damaged engine cuts out,
    static constexpr float kStallSeconds = 5.0f;  // and for how long
    static constexpr float kGateGap = 60.0f;      // between the curtain and the first of them

    std::array<Freighter, kShips> ships{};
    float moved = 0.0f;    // seconds of this act done
    float course = 0.0f;   // and of all of them, for the way they sway
    bool moving = false;
    bool held = false;     // a shut gate is right in front of them
    float alone = 0.0f;    // seconds that the ship has been too far away
    std::optional<TollGate> gate;
    int gates = 0;         // that have come so far in this act
    int lame = -1;         // the damaged one
    float stall_in = kStallEvery;
    float stall = 0.0f;    // seconds until its engine runs again
    bool turned = false;   // Bear has come back for it

    /// Where your ship should be, and how close to it.
    [[nodiscard]] Vec2 middle() const;
    [[nodiscard]] float near() const { return lame >= 0 ? kNearLame : kNear; }
    /// Whether a ship at `at` is behind the curtain of a shut gate, where it is needed more than beside them.
    [[nodiscard]] bool at_gate(Vec2 at) const { return gate && gate->shut() && gate->inside(at); }
    [[nodiscard]] int left() const { return (ships[0].lost ? 0 : 1) + (ships[1].lost ? 0 : 1) + (ships[2].lost ? 0 : 1); }
};

}  // namespace shooter
