#pragma once

#include <algorithm>
#include <array>
#include <optional>
#include <vector>

#include "core/math.hpp"

namespace shooter {

// Getting the flight recorders of nine squadrons back from Kane, who has a scow full of scrap from the war and
// throws it out. World runs it (world_roll_call.cpp).

/// What the scow throws, and whose it is, in one act of a mission.
struct RollPlan {
    int first = 0;          // of the squadrons whose recorders this act brings back, from 0
    int squadrons = 1;      // and how many of them
    int load = 0;           // recorders aboard the scow. Too few left, and the mission is lost
    float gap = 3.0f;       // seconds between throws
    int bundle = 1;         // recorders in one throw
    int mines = 0;          // one of so many throws is a mine instead, or 0 for none
    bool shot_at = false;  // the machines aim at what falls, if it is closer than the ship
    bool last = false;      // Kane's own comes last
};

enum class RecorderKind { Box, Drum, Ball, Kane };  // of a fighter, a bomber and a scout, and Kane's own

/// A flight recorder on its way down, or a bundle of them that shakes harder and harder until its strap gives.
struct Recorder {
    static constexpr float kRadius = 13.0f;
    static constexpr float kBundleRadius = 21.0f;
    static constexpr float kFrail = 0.55f;  // a shot has to come this far into it, as a part of its radius
    static constexpr float kFall = 100.0f;
    static constexpr float kBundleFall = 62.0f;
    static constexpr float kNinthFall = 135.0f;   // the last ones are thrown harder
    static constexpr float kSpillFall = 128.0f;   // out of a bundle that has come apart
    static constexpr float kLastFall = 72.0f;
    static constexpr float kStrapSeconds = 3.2f;  // the strap round a bundle holds this long
    static constexpr float kSpill = 150.0f;       // and then they spread this fast, to either side
    static constexpr float kSway = 16.0f;
    RecorderKind kind = RecorderKind::Box;
    int squadron = 0;  // whose it is, from 0
    int pieces = 1;
    Vec2 pos;
    float anchor_x = 0.0f;
    float drift = 0.0f;  // sideways speed, which the air stops
    float fall = kFall;
    float age = 0.0f;
    float spin = 0.0f;   // degrees a second
    bool patched = false;  // it has been hit before, and holds out one more
    bool cracked = false;  // that hit has come
    bool gone = false;
    [[nodiscard]] float radius() const { return pieces > 1 ? kBundleRadius : kRadius; }
    /// How far a bundle is twisted to one side by now, in degrees.
    [[nodiscard]] float strain() const;
};

/// Kane's scow, with the recorders in it. It can't be shot down, but shooting it shakes more of them out.
struct Scow {
    static constexpr float kHeight = 236.0f;  // below the radio
    static constexpr float kStart = -90.0f;
    static constexpr float kSpeed = 130.0f;   // on its way in
    static constexpr float kSway = 185.0f;
    static constexpr float kHalfWidth = 58.0f;
    static constexpr float kHalfHeight = 24.0f;
    static constexpr float kFirstThrow = 1.2f;  // seconds after it is in its place
    static constexpr float kShake = 34.0f;      // damage that shakes a throw loose, times the wave's hit points
    static constexpr float kLeastGap = 0.55f;   // but no sooner than this part of the usual time after the last
    static constexpr float kFlashSeconds = 0.12f;
    Vec2 pos;
    float age = 0.0f;  // seconds in its place
    int load = 0;
    int throws = 0;
    float timer = kFirstThrow;  // until the next one
    float since = 0.0f;         // the last one
    float shaken = 0.0f;
    float flash = 0.0f;
    [[nodiscard]] bool there() const { return pos.y >= kHeight - 20.0f; }
    [[nodiscard]] bool touches(Vec2 at, float radius) const;
};

/// A recorder on its way to its place at the top of the screen. Only for show.
struct Filed {
    static constexpr float kSeconds = 0.55f;
    Vec2 from;
    RecorderKind kind = RecorderKind::Box;
    int squadron = 0;
    float age = 0.0f;
};

/// The recorders that have been found, of nine squadrons.
struct RollCall {
    static constexpr int kSquadrons = 9;
    static constexpr int kPieces = 9;  // that there are of each squadron
    static constexpr float kLitSeconds = 1.2f;
    std::array<int, kSquadrons> found{};
    std::array<float, kSquadrons> lit{};  // seconds left of showing that one has just been finished
    std::optional<Scow> scow;
    std::vector<Recorder> recorders;
    std::vector<Filed> filed;
    bool last = false;   // Kane's own is there too
    float age = 0.0f;    // seconds since the start, for what drifts by behind it all

    [[nodiscard]] bool done(int squadron) const { return found[static_cast<std::size_t>(squadron)] >= kPieces; }
    [[nodiscard]] int squadrons_found() const {
        return static_cast<int>(std::ranges::count_if(found, [](int n) { return n >= kPieces; }));
    }
    /// Recorders of one squadron's in the air.
    [[nodiscard]] int falling(int squadron) const;
    /// How many more of them the scow still has to throw.
    [[nodiscard]] int wanted(int squadron) const {
        return kPieces - found[static_cast<std::size_t>(squadron)] - falling(squadron);
    }
    /// How many can still be lost with enough left for the squadrons of `plan`. Below 0 it can't be done.
    [[nodiscard]] int spare(const RollPlan& plan) const;
    /// Whether all that `plan` asks for has been found.
    [[nodiscard]] bool complete(const RollPlan& plan) const;
};

}  // namespace shooter
