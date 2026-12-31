#pragma once

#include "core/math.hpp"

namespace shooter {

// The raid on the depot: guns that fire faster the more they shoot down, and the armour patches that its repair
// machines throw at every ship they see. World runs both (world_crossfire.cpp).

/// How much a mission's ammunition has to be fed.
struct OverdrivePlan {
    int points = 0;  // that fill the bar, or 0 for a mission with ordinary ammunition
    int surges = 0;  // times that it has to be filled for the bonus
};

/// The charge in the guns. Whatever is shot down adds to it, and it cools down when nothing is. Once it is
/// full the guns overdrive: the ship fires faster still for a while, and then it starts over.
struct Overdrive {
    static constexpr float kPatience = 1.7f;      // seconds after something is shot down before it cools
    static constexpr float kFade = 0.12f;         // of the whole bar, a second
    static constexpr float kJolt = 0.5f;          // what is left of it after a hit on the hull
    static constexpr float kBurnSeconds = 5.0f;
    static constexpr float kBurnRate = 1.5f;      // times as many shots meanwhile
    static constexpr float kSweepSeconds = 0.8f;  // once the mission is decided it is all over in this long
    static constexpr float kBlastSeconds = 0.17f;  // between two explosions, when the depot goes up
    float level = 0.0f;   // from 0 to 1
    float quiet = 0.0f;   // seconds since something was shot down
    float burn = 0.0f;    // seconds left of the overdrive
    float lit = 0.0f;     // seconds since it began
    float sweep = 1.0f;   // how much of it is left to show: it runs out once the mission is decided
    int surges = 0;       // times that the bar was full
    float jolted = 0.0f;  // seconds left of showing that a hit took half of it
    float age = 0.0f;     // seconds since the start, for what goes by behind it all
    float blast = 0.0f;   // seconds until more of the depot goes up, once it is won
};

/// An armour patch for mending warships, larger than a ship's nose. It stops every shot, whoever fired it, and
/// its magnets stick it to the ship if it gets that far.
struct Patch {
    static constexpr float kRadius = 25.0f;
    static constexpr float kHp = 24.0f;         // times the wave's enemy hit point scale
    static constexpr float kEnemyShot = 3.0f;   // what one of their own takes out of it, times the same
    static constexpr float kSpeed = 105.0f;
    static constexpr float kTurnRate = 0.9f;    // radians a second that it bends towards the ship at first,
    static constexpr float kBendSeconds = 3.0f;  // for this long
    static constexpr float kStuckSeconds = 6.0f;  // it blows off by itself in the end
    static constexpr float kNose = 36.0f;       // ahead of the middle of the ship, when it is stuck to it
    static constexpr float kFlashSeconds = 0.06f;
    static constexpr int kMost = 7;             // in the air at once
    Vec2 pos;
    Vec2 vel;
    float turn = 0.0f;  // degrees
    float spin = 0.0f;  // and how many a second
    float hp = 1.0f;
    float max_hp = 1.0f;
    float age = 0.0f;
    float stuck = 0.0f;  // seconds it has been on the ship's nose, or 0
    float flash = 0.0f;
    bool fallen = false;  // off a ship already: it doesn't stick again
};

}  // namespace shooter
