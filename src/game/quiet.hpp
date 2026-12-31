#pragma once

#include <span>
#include <vector>

#include "core/math.hpp"
#include "game/field.hpp"

namespace shooter {

// Hale's Hour: he flies out alone, and you follow him between machines from the war that still search the place. They
// see an engine, and take a cold ship for a wreck. Let go of the stick and the engine is off. World runs it
// (world_quiet.cpp).

/// What comes into sight at some point of an act.
struct QuietThing {
    enum class Kind {
        Hulk,    // a wreck: light doesn't get through it, and ships had better not try. `size` is its radius
        Post,    // a search light on a buoy, that swings by `swing` degrees to each side of `angle`
        Across,  // a machine that flies in from the side that `x` is on, at the height `y`, turns round and flies back out
        Down,    // the same from the top, down to `y`
        Wall,    // two machines with a wall of light between them, from the top to the bottom, or the other way if `y` is not 0
    };
    float at = 0.0f;  // seconds into the act
    Kind kind = Kind::Hulk;
    float x = 0.0f;
    float y = 0.0f;
    float size = 0.0f;
    float angle = 180.0f;
    float swing = 0.0f;
};

/// What there is in one act of a Quiet mission.
struct QuietPlan {
    float seconds = 80.0f;
    std::span<const QuietThing> things;  // in the order they come
    int from = 0;  // what his clock says as it starts, in minutes past eight in the evening
    int to = 0;    // and as it ends
};

/// A piece of something that was lost here.
struct Hulk {
    Vec2 pos{};
    float radius = 40.0f;
    float angle = 0.0f;  // degrees, for its looks
    float spin = 0.0f;
};

/// One of the machines, with its light.
struct Searcher {
    static constexpr float kPostReach = 350.0f;    // how far a light shines,
    static constexpr float kPostHalfDeg = 12.0f;   // and half as wide as it is
    static constexpr float kPostRate = 0.62f;      // radians a second of its swing
    static constexpr float kPatrolReach = 290.0f;
    static constexpr float kPatrolHalfDeg = 15.0f;
    static constexpr float kPatrolSpeed = 88.0f;
    static constexpr float kPatrolTurn = 95.0f;    // degrees a second as it turns round
    static constexpr float kFarSide = 120.0f;      // it turns this far from the other side
    static constexpr float kWallHalf = 48.0f;      // half as deep as the wall is
    static constexpr float kWallSpeed = 130.0f;
    static constexpr float kWallWarn = 1.6f;       // seconds that it waits at the edge first
    static constexpr float kHears = 135.0f;        // an engine this close to a patrol is heard in the dark,
    static constexpr float kListens = 1.6f;        // and it goes on looking there for so long
    static constexpr float kLookTurn = 80.0f;      // degrees a second
    static constexpr float kBody = 19.0f;          // the radius of what a ship runs into

    QuietThing::Kind kind = QuietThing::Kind::Post;
    Vec2 pos{};
    float angle = 180.0f;  // of its light, in degrees clockwise from up
    float base = 180.0f;   // Post: the middle of its swing
    float swing = 0.0f;
    float phase = 0.0f;
    Vec2 way{};            // a patrol or a wall: where it is going
    float turn_at = 0.0f;  // the x, or y, where a patrol turns round
    bool back = false;     // and it has
    float listens = 0.0f;
    float wait = 0.0f;     // Wall: seconds until it starts
    bool passed = false;   // it has had its light on a ship that it took for a wreck
    bool gone = false;

    [[nodiscard]] bool patrol() const { return kind == QuietThing::Kind::Across || kind == QuietThing::Kind::Down; }
    [[nodiscard]] bool wall() const { return kind == QuietThing::Kind::Wall; }
    [[nodiscard]] float reach() const { return patrol() ? kPatrolReach : kPostReach; }
    [[nodiscard]] float half() const { return patrol() ? kPatrolHalfDeg : kPostHalfDeg; }
    /// Moves it on by itself, as if nobody were there to be heard.
    void advance(float dt);
};

/// Hale's hour as it stands.
struct Quiet {
    static constexpr float kFlow = 62.0f;         // units a second that everything comes down
    static constexpr float kWarmSeconds = 0.10f;  // of steering until the engine is as warm as it gets,
    static constexpr float kCoolSeconds = 0.55f;  // and of none until it doesn't
    static constexpr float kSpeedScale = 0.85f;   // the engine is kept low
    static constexpr float kFall = 58.0f;         // a cold ship falls back as fast as this,
    static constexpr float kFallRate = 0.55f;     // and gets there at this rate, a second
    static constexpr float kGlide = 0.22f;        // what it loses of its way to the side, a second
    static constexpr float kNoticeSeconds = 0.5f;  // in the light with the engine on until it is seen,
    static constexpr float kForgetSeconds = 2.5f;  // and to be forgotten again
    static constexpr float kAlarmSeconds = 3.2f;  // they look for it after that
    static constexpr int kTimes = 3;              // in one act, and Hale turns back
    static constexpr float kHighest = 340.0f;     // the ship stays behind him
    static constexpr float kBehindY = 815.0f;     // below this it falls behind,
    static constexpr float kBehindSeconds = 8.0f;  // and has lost him after so long
    static constexpr float kHaleY = 245.0f;
    static constexpr float kHaleSpeed = 95.0f;
    static constexpr float kHaleSees = 0.8f;      // seconds before a light gets to him he switches off,
    static constexpr float kHaleWaits = 0.5f;     // and on again this long after it has gone
    static constexpr float kStopY = 340.0f;       // where he stops at the end
    static constexpr float kStopSeconds = 3.0f;   // before the first call
    static constexpr float kCallSeconds = 3.1f;   // for each of them

    float run = 0.0f;       // seconds into this act
    std::size_t next = 0;   // of its things to come
    std::vector<Hulk> hulks;
    std::vector<Searcher> searchers;
    float heat = 0.0f;      // of the ship's engine: it is cold at 0
    float notice = 0.0f;    // how nearly it has been seen, up to 1
    int seen = 0;           // times in this act
    float alarm = 0.0f;
    float behind = 0.0f;    // seconds
    bool lit = false;       // there is a light on the ship
    Vec2 hale;
    Vec2 hale_vel;
    float hale_age = 0.0f;
    float hale_dark = 0.0f;  // seconds until his engine is on again
    float stopped = 0.0f;   // seconds since he stopped at the end, or 0
    int calls = 0;          // that he has made

    [[nodiscard]] bool cold() const { return heat <= 0.0f; }
    /// Whether the light of `s` is on something at `at`, wrecks in between included.
    [[nodiscard]] bool lights(const Searcher& s, Vec2 at, float radius = 8.0f) const;
    /// Whether any light will be on `at` in `ahead` seconds, if they go on as they do now.
    [[nodiscard]] bool searched(Vec2 at, float ahead = 0.0f) const;
};

}  // namespace shooter
