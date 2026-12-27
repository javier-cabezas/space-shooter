#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/math.hpp"
#include "game/boss.hpp"
#include "game/field.hpp"
#include "game/player.hpp"
#include "game/waves.hpp"

namespace shooter {

struct Speech;  // story.hpp

// Missions: flights with a script, an objective and an end, as opposed to the endless run. The
// story they tell is in docs/design/STORY.md, and World flies them (see World::begin_mission).

/// The rules a mission is flown by. STORY.md lists the kinds still to come.
enum class MissionKind {
    Waves,   // survive every scripted wave
    Defend,  // survive them with the station behind you still standing
    Catch,   // collect enough of what the couriers throw, and leave the gifts alone
    Hold,    // stay inside each marked ring until it fills
    Race,    // clear every wave before the clock runs out
    Boss,    // beat the boss at the end of the script
};

/// What a mission is to its region, which decides what it opens. STORY.md lists those to come.
enum class MissionRole {
    Story,     // told in order, and all of them come before the boss
    Contract,  // work on the side: the boss asks for some of it, whichever it is
};

/// One scripted wave. `threat` is the wave of the endless run it is as hard as: it sets enemy
/// strength and the level of the parts found, as the wave number does there.
struct MissionWave {
    int threat = 1;
    std::span<const WaveGroup> groups;  // empty for the boss
    bool boss = false;
};

inline constexpr float kChartWidth = 432.0f;
inline constexpr float kChartHeight = 356.0f;

struct MissionSpec {
    std::string_view id;    // never changes: the command line and the pilots' saves use it
    std::string_view name;  // as in STORY.md, in the characters the font has
    MissionKind kind = MissionKind::Waves;
    MissionRole role = MissionRole::Story;
    int region = 1;
    std::string_view briefing;
    Vec2 chart;  // where it is on its region's chart, kChartWidth x kChartHeight
    std::span<const std::string_view> after{};  // ids of the missions to beat before this one opens
    std::span<const MissionWave> waves;
    int xp = 0;       // paid for finishing it, on top of what the flight earned
    int salvage = 0;  // likewise
    // Only what the kind needs is set.
    int station_hp = 0;          // Defend: damage the station can take
    int parcels_needed = 0;      // Catch: parcels to collect
    int couriers = 0;            // Catch: ships that fly past throwing them
    float ring_seconds = 0.0f;   // Hold: time to fill each ring
    float clock = 0.0f;          // Race: seconds to clear the lane
    BossKind boss = BossKind::Dreadnought;  // Boss: who is waiting at the end
};

/// Every mission that can be flown, in the order the mission screen lists them.
[[nodiscard]] std::span<const MissionSpec> missions();
/// The mission with this id, or nullptr.
[[nodiscard]] const MissionSpec* find_mission(std::string_view id);

/// The name of a region, from 1, as the star chart titles it.
[[nodiscard]] std::string_view region_name(int region);
[[nodiscard]] std::string_view mission_kind_name(MissionKind kind);
[[nodiscard]] std::string_view mission_role_name(MissionRole role);
/// What the pilot has to do, in one line: "CATCH 75 PARCELS AND LEAVE THE RED ONES".
[[nodiscard]] std::string mission_objective(const MissionSpec& spec);
/// Whether the script starts over until the objective is met, rather than ending the mission.
[[nodiscard]] constexpr bool mission_repeats(MissionKind kind) {
    return kind == MissionKind::Catch || kind == MissionKind::Hold;
}

/// How much harder a repeating script can get. Without a limit, putting off the objective would
/// raise the enemies and their loot for ever.
inline constexpr int kMaxRepeatThreat = 3;

/// The Perch, along the bottom of the field in a Defend mission.
struct Station {
    static constexpr float kHalfWidth = 170.0f;
    static constexpr float kHeight = 44.0f;  // of the part that can be hit, up from the bottom edge
    static constexpr float kFlashSeconds = 0.12f;
    int hp = 0;
    int max_hp = 0;
    float flash = 0.0f;  // seconds of glow after a hit

    /// Whether something of this size at `pos` has reached the station.
    [[nodiscard]] static constexpr bool touches(Vec2 pos, float radius) {
        const float dx = pos.x < kFieldWidth * 0.5f ? kFieldWidth * 0.5f - pos.x : pos.x - kFieldWidth * 0.5f;
        return dx < kHalfWidth + radius && pos.y + radius > kFieldHeight - kHeight;
    }
};

/// A ring to stay inside in a Hold mission.
struct HoldRing {
    static constexpr float kRadius = 60.0f;
    static constexpr float kSway = 92.0f;       // it drifts further than its radius, so parking loses it
    static constexpr float kIdleTurn = 14.0f;  // degrees a second
    static constexpr float kPumpTurn = 48.0f;
    static constexpr float kDrainRate = 0.2f;  // an unfinished ring empties this fast when left
    Vec2 anchor;
    Vec2 pos;
    float held = 0.0f;  // seconds filled so far
    float turned = 0.0f;  // degrees its fuel arms have gone round: faster while they pump, until it is full
    bool occupied = false;
    bool full = false;
};

/// A courier flying past in a Catch mission, throwing our supplies out of the hatch.
struct Courier {
    static constexpr float kSpeed = 105.0f;
    static constexpr int kThrows = 6;  // parcels and gifts each one throws
    static constexpr int kGifts = 1;   // how many of those are gifts
    Vec2 pos;
    float direction = 1.0f;
    Hull hull = Hull::Lance;
    int paint = 0;
    int thrown = 0;
    int gift_at = 0;  // which throw is the gift
};

/// Something a courier threw: a parcel to catch, or one of Kane's gifts to leave alone.
struct Parcel {
    static constexpr float kRadius = 13.0f;
    static constexpr float kFallSpeed = 95.0f;
    static constexpr float kSway = 14.0f;
    Vec2 pos;
    float anchor_x = 0.0f;
    float age = 0.0f;
    bool gift = false;
    bool taken = false;
};

/// How a mission in flight is going.
struct MissionState {
    enum class Outcome { Flying, Won, Lost };
    /// Why it was lost.
    enum class Loss { None, ShipLost, StationLost, OutOfParcels, OutOfTime };
    static constexpr float kWonSeconds = 3.3f;       // from winning to the result: the ship flies off
    static constexpr float kWaggleAt = 0.5f;         // seconds into that, it waggles its wings,
    static constexpr float kBurnAt = 1.7f;           // and lights its engines and leaves
    static constexpr float kSkipAfter = 0.8f;        // a button skips the rest, but not one still being mashed
    static constexpr float kWonGrace = 0.1f;         // seconds of safety at a time once it is won
    static constexpr float kRadioSeconds = 6.0f;     // a line on the radio stays this long
    static constexpr float kBossRadioSeconds = 3.3f;  // and what the boss says as he backs away, this long
    static constexpr float kFirstCourier = 3.0f;     // seconds into a Catch mission
    static constexpr float kCourierInterval = 9.5f;  // between one courier and the next

    const MissionSpec* spec = nullptr;
    Outcome outcome = Outcome::Flying;
    Loss loss = Loss::None;
    float won_timer = 0.0f;
    int seconds = 0;  // how long it took to win or lose
    int hull_hits = 0;  // hits that got through to the hull
    int hull_left = 0;  // as it was won
    Station station;
    std::vector<HoldRing> rings;
    std::vector<Courier> couriers;
    std::vector<Parcel> parcels;
    int couriers_left = 0;       // still to come
    float courier_timer = 0.0f;  // until the next one
    int caught = 0;
    int most_caught = 0;  // a parcel pays once: winning back what a gift took pays nothing
    float clock = 0.0f;  // seconds left in a Race
    const Speech* radio = nullptr;  // what is being said over the radio
    float radio_age = 0.0f;       // for how long so far
    float radio_seconds = kRadioSeconds;  // and how long it stays

    /// Seconds since it was won.
    [[nodiscard]] float won_age() const { return outcome == Outcome::Won ? kWonSeconds - won_timer : 0.0f; }
    /// Parcels that could still be caught: falling, or not thrown yet.
    [[nodiscard]] int parcels_left() const;
};

[[nodiscard]] std::string_view mission_loss_text(MissionState::Loss loss);

}  // namespace shooter
