#pragma once

#include <vector>

#include "core/math.hpp"

namespace shooter {

// Bring It Back: Bear's ship is dead and hangs on a line behind yours. Nothing pulls him down out here, so he goes
// on the way he was going until the line stops him: he is a weight on a rope, with a shield. World runs it
// (world_tow.cpp).

/// The way home in one act of a Tow mission.
struct TowPlan {
    float seconds = 100.0f;    // with Bear on the line, to be through it
    float rocks = 0.0f;        // seconds between one rock and the next, or 0 for none
    float mines = 0.0f;        // and between one row of Kane's mines and the next
    float first_mines = 10.0f;  // seconds into the act
};

/// A rock in the way, or one of Kane's mines on a chain across it.
struct TowHazard {
    static constexpr float kMineRadius = 15.0f;
    static constexpr float kMineReach = 27.0f;    // it goes off when a ship comes this close to its middle,
    static constexpr float kTowedReach = 18.0f;   // or Bear this close, who is a lot larger
    static constexpr float kMineFall = 56.0f;
    static constexpr float kMineApart = 60.0f;    // so that nothing gets through between two of them
    static constexpr float kMineBlast = 54.0f;    // what is in there as it goes off is hurt
    static constexpr float kMineDamage = 22.0f;   // times the wave's enemy hit point scale
    static constexpr int kChain = 2;              // how many more it sets off to each side
    static constexpr float kChainSeconds = 0.14f;  // one after another
    static constexpr float kRockHp = 0.42f;       // times its radius and the wave's enemy hit point scale
    static constexpr float kFlashSeconds = 0.08f;

    Vec2 pos;
    Vec2 vel;
    float radius = kMineRadius;
    float hp = 1.0f;
    float turn = 0.0f;  // degrees
    float spin = 0.0f;  // and how many a second
    float flash = 0.0f;
    bool mine = false;
    int row = 0;        // of the mines: only those of one row hang on the same chain
    int links = 0;      // how many more go off after it
    float fuse = 0.0f;  // seconds until it goes off with the one beside it
    bool gone = false;
};

/// Bear, and the line that he hangs on.
struct Tow {
    static constexpr float kLine = 112.0f;        // from your ship to his
    static constexpr float kHook = 62.0f;         // come this close to hook him on
    static constexpr float kLoaded = 0.88f;       // your ship is this much slower with him behind it, but for the heavy Aegis
    static constexpr float kDrag = 0.35f;         // of his speed that he loses in a second
    static constexpr float kFastest = 540.0f;
    static constexpr float kMargin = 30.0f;       // he bumps along the edges of the field
    static constexpr float kBounce = 0.45f;
    static constexpr float kHull = 25.0f;         // radius of the ship
    static constexpr float kShield = 38.0f;       // and of what is round it
    static constexpr float kCharge = 12.0f;       // shots that the shield stops
    static constexpr float kRecharge = 3.0f;      // of those a second,
    static constexpr float kCalm = 2.2f;          // once nothing has hit it for so long
    static constexpr float kBack = 0.4f;          // how full it has to be to come back on
    static constexpr int kHits = 16;              // that he can take without it
    static constexpr float kSwing = 165.0f;       // at this speed the shield breaks what it meets, and loses nothing by it
    static constexpr float kSwingDamage = 26.0f;  // at the speed of 300, times the wave's enemy hit point scale
    static constexpr float kBumpSeconds = 0.35f;  // between one blow and the next against something large
    static constexpr float kCutSeconds = 2.4f;    // a raider needs to be through the line
    static constexpr float kMend = 0.4f;          // of the line in a second, with nobody at it
    static constexpr float kReach = 11.0f;        // seconds until he has drifted too far to be hooked again
    static constexpr float kLoose = 0.7f;         // before he can be
    static constexpr float kDrift = 30.0f;        // units a second meanwhile
    static constexpr float kFlashSeconds = 0.12f;

    Vec2 pos;
    Vec2 vel;
    Vec2 end;              // where the line is tied to your ship, or was
    float heading = 0.0f;  // of his nose, radians clockwise from up
    bool hooked = false;
    bool adrift = false;   // the line was cut: he can be lost
    float away = 0.0f;     // seconds since then
    float loose = 0.0f;    // until he can be hooked
    bool taut = false;
    float shield = kCharge;
    bool shield_down = false;
    float shield_flash = 0.0f;
    float calm = 0.0f;     // seconds since something hit him
    int hits = kHits;      // that he can still take
    float flash = 0.0f;
    float bump = 0.0f;
    float cut = 0.0f;      // how far through the line they are, up to 1
    int cutters = 0;       // at it right now
    int cuts = 0;          // times it has been cut
    float hauled = 0.0f;   // seconds of this act done
    float rock_timer = 0.0f;
    float mine_timer = 0.0f;
    int rows = 0;
    int paid = 0;          // the last row of mines that he ran into: it costs him only once
    std::vector<TowHazard> hazards;

    [[nodiscard]] float radius() const { return shield_down ? kHull : kShield; }
    [[nodiscard]] bool swinging() const { return !shield_down && vel.length() >= kSwing; }
    /// The line goes with the ship that it was tied to. It wasn't cut, and he waits where he is.
    void let_go() {
        hooked = taut = false;
        cut = 0.0f;
        vel = vel * 0.3f;
    }
    /// The place on the line that the raiders go for.
    [[nodiscard]] Vec2 middle() const { return end + (pos - end) * 0.5f; }
};

}  // namespace shooter
