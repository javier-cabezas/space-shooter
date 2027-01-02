#pragma once

#include <vector>

#include "core/math.hpp"

namespace shooter {

// The Ninth Seat: a ship without a name leaves parts in scrapyards at night. You follow it through one by the light of
// your own lamp. World runs the chase (world_chase.cpp).

/// How the ship ahead flies in one act.
struct ChasePlan {
    float pace = 1.1f;        // as the speed of the lane is counted
    int blackouts = 0;        // times that it puts its lights out,
    float first_blackout = 0;  // the first of them this many lane seconds into the act,
    float gap = 0;            // and from one to the next
    float dark = 4.5f;        // seconds that each lasts
};

/// The chase as it stands.
struct Chase {
    static constexpr float kKeepSeconds = 8.0f;  // out of sight until the scope has lost it
    static constexpr float kFindSeconds = 3.0f;  // and in sight until it has it for sure
    static constexpr float kBonus = 0.5f;        // of the signal, that has to be left for the bonus
    static constexpr float kNear = 185.0f;       // closer than this and it bolts,
    static constexpr float kShotNear = 24.0f;    // or a shot this close to it, though not every one of them:
    static constexpr float kShotAgain = 7.0f;    // it is used to them for so long,
    static constexpr float kBoltSeconds = 2.4f;  // for this long
    static constexpr float kBoltPace = 0.65f;    // so much faster
    static constexpr float kBoltLead = 0.45f;    // and at least so much faster than the ship
    static constexpr float kAhead = 110.0f;      // it bolts as well if it is no further ahead than this
    static constexpr float kPlace = 300.0f;      // the height it starts an act at
    static constexpr float kFarthest = -420.0f;  // it never gets further away than this
    static constexpr float kSpeed = 270.0f;      // from side to side, units a second
    static constexpr float kRoom = 24.0f;        // that it leaves to what is in the way
    static constexpr float kBlinkSeconds = 0.9f;  // its lights flicker before they go out
    // Your lamp, which shines where the nose points.
    static constexpr float kLampReach = 440.0f;
    static constexpr float kLampHalfDeg = 21.0f;
    static constexpr float kHalo = 115.0f;       // and a little of it all round
    // The machines asleep in the yard.
    static constexpr float kStirSeconds = 1.5f;  // in the lamp until one wakes up,
    static constexpr float kCalmSeconds = 4.0f;  // and out of it until it sleeps soundly again
    static constexpr float kShotHeard = 240.0f;  // they hear shots this far from the gun,
    static constexpr float kShotSeconds = 1.3f;  // and wake up when it goes on for so long,
    static constexpr float kBlastHeard = 260.0f;  // and what blows up this far away, which wakes them at once
    // Kane's watch lights, which turn on their poles.
    static constexpr float kWatchReach = 330.0f;
    static constexpr float kWatchHalfDeg = 12.0f;
    static constexpr float kWatchTurn = 46.0f;    // degrees a second
    static constexpr float kWatchSeconds = 0.45f;  // in one until it raises the alarm,
    static constexpr float kWatchBlind = 5.0f;    // and it is out for so long after that
    // The end: it stops, leaves the crate and goes.
    static constexpr float kStopY = 270.0f;
    static constexpr float kDropSeconds = 2.2f;
    static constexpr float kCrateY = 330.0f;
    static constexpr float kCrateRadius = 34.0f;

    /// What its engine leaves behind, which glows for a while.
    struct Ember {
        static constexpr float kSeconds = 2.6f;
        static constexpr float kEvery = 0.07f;
        Vec2 pos;
        float age = 0.0f;
    };

    Vec2 pos;
    Vec2 vel;
    float age = 0.0f;
    float signal = 1.0f;  // on your scope: at nothing it is lost
    float bolt = 0.0f;
    float used = 0.0f;    // to shots
    float blink = 0.0f;
    float dark = 0.0f;
    int blackouts = 0;    // so far in this act
    bool seen = true;
    std::vector<Ember> trail;
    float ember = 0.0f;
    int woken = 0;        // machines, since the start
    float parting = 0.0f;  // seconds since it stopped at the end of the lane, or 0
    bool gone = false;    // and it has left
    bool crate = false;   // which is there to be taken

    [[nodiscard]] bool lights() const { return dark <= 0.0f && (blink <= 0.0f || static_cast<int>(blink * 14.0f) % 2 == 0); }
};

}  // namespace shooter
