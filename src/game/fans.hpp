#pragma once

#include "core/math.hpp"

namespace shooter {

// Flying in front of Kane's fan club: the applause, and the photographs that his fans hold up. World runs
// both (world_fans.cpp).

/// What a mission asks of the crowd.
struct ApplausePlan {
    int points = 0;  // it takes to bring the house down, or 0 for a mission without a crowd
    int houses = 0;  // times that it has to come down for the bonus
};

/// How the crowd likes it. Whatever is shot down adds to it, and it dies down when nothing is. Once it is
/// full the house comes down: the ship fires faster still for a while, and then it starts over.
struct Applause {
    static constexpr float kPatience = 1.7f;  // seconds after something is shot down before it dies down
    static constexpr float kFade = 0.12f;     // of the whole bar, a second
    static constexpr float kBoo = 0.5f;       // what is left of it after a hit on the hull
    static constexpr float kHouseSeconds = 5.0f;
    static constexpr float kSweepSeconds = 0.8f;  // once the mission is decided it is all over in this long
    static constexpr float kHouseRate = 1.5f;  // times as many shots meanwhile
    float level = 0.0f;  // from 0 to 1
    float quiet = 0.0f;  // seconds since something was shot down
    float house = 0.0f;  // seconds left of the house being down
    float party = 0.0f;  // seconds since it came down
    float sweep = 1.0f;  // how much of the show is left: it runs out once the mission is decided
    int houses = 0;      // times it has come down
    float booed = 0.0f;  // seconds left of showing that it went down with a hit
    float age = 0.0f;    // seconds since the start, for what goes by behind it all
};

/// A signed photograph of Viktor Kane, larger than a ship's nose. It stops every shot, whoever fired it, and
/// sticks to the ship if it gets that far.
struct Photo {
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
