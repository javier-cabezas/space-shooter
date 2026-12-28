#pragma once

#include <algorithm>
#include <span>
#include <string_view>
#include <vector>

#include "core/math.hpp"
#include "game/field.hpp"

namespace shooter {

// The lane of a Race mission: gates to fly through and things to fly round, which rush down the field as fast
// as the ship is flying. How far it is measured in lane seconds: what goes by in a second at speed 1.

/// Something that comes down the lane.
struct LaneThing {
    enum class Kind {
        Gate,     // two posts with a light between them: flying through it wins time
        Barrier,  // a length of one of Kane's walls: nothing the ship has breaks it, but flying into it does
        Poster,   // a length that is only cloth on a frame, and can be shot away
        Wreck,    // a piece of a lost ship, of one of three sizes: the smallest can be shot
    };
    static constexpr float kCell = 60.0f;       // how wide a length of wall is
    static constexpr float kGateHalf = 72.0f;   // from the middle of a gate to its posts
    static constexpr float kWallHalf = 12.0f;   // half as deep as a wall is
    static constexpr float kPosterHp = 9.0f;    // times the wave's enemy hit point scale
    static constexpr float kScrapHp = 7.0f;     // likewise, of the smallest wreck
    static constexpr float kFlashSeconds = 0.1f;

    Kind kind = Kind::Gate;
    Vec2 pos;
    float anchor_x = 0.0f;
    float slide = 0.0f;   // how far its row moves to each side
    float swing = 0.0f;   // where in that movement it is, in radians
    float radius = 0.0f;  // of a wreck
    float angle = 0.0f;   // of a wreck, in degrees, and how fast it turns
    float spin = 0.0f;
    float hp = 0.0f;      // 0 for what can't be shot away
    float flash = 0.0f;
    bool passed = false;  // a gate: flown through,
    bool missed = false;  // or past
    bool gone = false;

    /// Whether it is in the way of something this big.
    [[nodiscard]] bool touches(Vec2 at, float r) const;
};

/// A row of the lane as it is written down: ten cells across the field. '.' is free, '#' a barrier, '=' a
/// poster, 'O', 'o' and 's' a wreck from large to small, and 'G' the middle of a gate.
struct LaneRow {
    float at = 0.0f;  // lane seconds into its section
    std::string_view cells;
    float slide = 0.0f;  // how far the whole row swings to each side
};
inline constexpr int kLaneCells = 10;
static_assert(static_cast<float>(kLaneCells) * LaneThing::kCell == kFieldWidth);

/// A stretch of lane that belongs together.
struct LaneSection {
    float seconds = 0.0f;
    std::span<const LaneRow> rows;
};

/// Which stretches make up one act of a Race mission, in order.
struct LaneLeg {
    const LaneSection* section = nullptr;
    bool mirrored = false;  // left for right
};
using LanePlan = std::span<const LaneLeg>;

[[nodiscard]] float lane_seconds(LanePlan plan);

/// The lane as it is being flown.
struct Lane {
    static constexpr float kFlow = 240.0f;     // units a lane second is long
    static constexpr float kSlowest = 0.8f;    // with the ship at the bottom of the screen
    static constexpr float kFastest = 1.5f;    // and up here
    static constexpr float kSlowY = 820.0f;
    static constexpr float kFastY = 380.0f;
    static constexpr float kPickUp = 1.1f;     // how quickly the speed follows, a second
    static constexpr float kCrashSpeed = 0.35f;   // what is left of it after flying into something,
    static constexpr float kCrashSeconds = 1.6f;  // and how long that takes to come back
    static constexpr float kEntryY = -70.0f;   // where a row comes in
    static constexpr float kGateSeconds = 4.0f;   // a gate adds to the clock,
    static constexpr float kEliteSeconds = 3.0f;  // so does an elite,
    static constexpr float kActSeconds = 15.0f;   // and so does every act after the first
    static constexpr float kMostClock = 90.0f;    // it never holds more
    static constexpr float kLeastClock = 45.0f;   // to start a later act again with
    static constexpr float kDoorY = 270.0f;       // where the doors at the end stop
    static constexpr float kDoorHalf = 36.0f;     // half as deep as they are
    static constexpr float kDoorOpen = 330.0f;    // how wide the gap is with time to spare,
    static constexpr float kDoorStuck = 96.0f;    // and where the doors stick
    static constexpr float kDoorCloses = 9.0f;    // seconds from when they come into sight until then,
    static constexpr float kDoorClock = 75.0f;    // or sooner, with less than this much time left
    static constexpr float kStickSeconds = 5.0f;  // and stick for this long
    static constexpr float kSwingRate = 0.9f;     // radians a second of a row that slides

    /// Seconds won, shown where that happened.
    struct Note {
        static constexpr float kSeconds = 1.1f;
        Vec2 pos;
        int seconds = 0;
        float age = 0.0f;
    };

    float speed = kSlowest;
    float drag = 0.0f;       // seconds until a crash is made up for
    float travelled = 0.0f;  // units, for what is drawn going by
    float run = 0.0f;        // lane seconds into this act,
    float behind = 0.0f;     // and in the acts before it
    float time = 0.0f;       // seconds on the race's own clock: it stops while an act is announced
    std::size_t leg = 0;     // the next row to come, by its leg
    std::size_t row = 0;     // and its place there
    float leg_start = 0.0f;
    float seen = 0.0f;       // seconds the doors have been in sight for,
    float stuck = 0.0f;      // and stuck for with no time left
    std::vector<LaneThing> things;
    std::vector<Note> notes;
    int gates = 0;           // flown through
    int gates_missed = 0;

    /// How fast it goes by right now: a crash holds the ship back for a while.
    [[nodiscard]] float pace() const { return speed * (1.0f - (1.0f - kCrashSpeed) * std::min(drag / kCrashSeconds, 1.0f)); }
    /// How fast the lane goes by for a ship at this height.
    [[nodiscard]] static float throttle(float y);
    /// Moves everything on. Rows of `plan` come in as `run` reaches them, unless it is `held`.
    void advance(LanePlan plan, float ship_y, bool held, float dt);
    /// Puts a row in at the top.
    void place(const LaneRow& row, bool mirrored);
    /// The height the doors are at, with the lane this long.
    [[nodiscard]] float door_y(LanePlan plan) const { return kDoorY - (lane_seconds(plan) - run) * kFlow; }
    /// How wide the gap between them is with this much time left.
    [[nodiscard]] float door_gap(float clock) const;
    /// What a ship or a shot of this size runs into, or nullptr. Never a gate.
    [[nodiscard]] LaneThing* hit(Vec2 at, float r);
};

}  // namespace shooter
