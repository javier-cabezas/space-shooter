#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/math.hpp"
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
    Catch,   // collect enough of what the regulars throw, and leave the bills alone
    Hold,    // stay inside each marked ring until it fills
    Race,    // clear every wave before the clock runs out
    Boss,    // beat the boss at the end of the script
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
    int region = 1;
    std::string_view briefing;
    Vec2 chart;  // where it is on its region's chart, kChartWidth x kChartHeight
    std::span<const std::string_view> after{};  // ids of the missions to beat before this one opens
    std::span<const MissionWave> waves;
    int xp = 0;       // paid for finishing it, on top of what the flight earned
    int salvage = 0;  // likewise
    // Only what the kind needs is set.
    int station_hp = 0;          // Defend: damage the station can take
    int tabs_needed = 0;         // Catch: tabs to collect
    int regulars = 0;            // Catch: ships that fly past throwing them
    float ring_seconds = 0.0f;   // Hold: time to fill each ring
    float clock = 0.0f;          // Race: seconds to clear the lane
    std::string_view boss_name{};  // Boss: what the warning and the health bar call it
};

/// Every mission that can be flown, in the order the mission screen lists them.
[[nodiscard]] std::span<const MissionSpec> missions();
/// The mission with this id, or nullptr.
[[nodiscard]] const MissionSpec* find_mission(std::string_view id);

/// The name of a region, from 1, as the star chart titles it.
[[nodiscard]] std::string_view region_name(int region);
[[nodiscard]] std::string_view mission_kind_name(MissionKind kind);
/// What the pilot has to do, in one line: "CATCH 75 TABS AND LEAVE THE RED BILLS".
[[nodiscard]] std::string mission_objective(const MissionSpec& spec);
/// Whether the script starts over until the objective is met, rather than ending the mission.
[[nodiscard]] constexpr bool mission_repeats(MissionKind kind) {
    return kind == MissionKind::Catch || kind == MissionKind::Hold;
}

/// How much harder a repeating script can get. Without a limit, putting off the objective would
/// raise the enemies and their loot for ever.
inline constexpr int kMaxRepeatThreat = 3;

/// Halfway, along the bottom of the field in a Defend mission.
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
    static constexpr float kDrainRate = 0.2f;  // an unfinished ring empties this fast when left
    Vec2 anchor;
    Vec2 pos;
    float held = 0.0f;  // seconds filled so far
    bool occupied = false;
    bool full = false;
};

/// A regular flying past in a Catch mission, throwing what it owes out of the hatch.
struct Regular {
    static constexpr float kSpeed = 105.0f;
    static constexpr int kThrows = 6;  // tabs and bills each one throws
    static constexpr int kBills = 1;   // how many of those are bills
    Vec2 pos;
    float direction = 1.0f;
    Hull hull = Hull::Lance;
    int paint = 0;
    int thrown = 0;
    int bill_at = 0;  // which throw is the bill
};

/// Something a regular threw: a tab to catch, or one of the Tally's bills to leave alone.
struct Tab {
    static constexpr float kRadius = 13.0f;
    static constexpr float kFallSpeed = 95.0f;
    static constexpr float kSway = 14.0f;
    Vec2 pos;
    float anchor_x = 0.0f;
    float age = 0.0f;
    bool bill = false;
    bool taken = false;
};

/// How a mission in flight is going.
struct MissionState {
    enum class Outcome { Flying, Won, Lost };
    /// Why it was lost.
    enum class Loss { None, ShipLost, StationLost, OutOfTabs, OutOfTime };
    static constexpr float kWonSeconds = 3.5f;       // the ship flies on this long after winning
    static constexpr float kRadioSeconds = 6.0f;     // a line on the radio stays this long
    static constexpr float kFirstRegular = 3.0f;     // seconds into a Catch mission
    static constexpr float kRegularInterval = 9.5f;  // between one regular and the next

    const MissionSpec* spec = nullptr;
    Outcome outcome = Outcome::Flying;
    Loss loss = Loss::None;
    float won_timer = 0.0f;
    int seconds = 0;  // how long it took to win or lose
    Station station;
    std::vector<HoldRing> rings;
    std::vector<Regular> regulars;
    std::vector<Tab> tabs;
    int regulars_left = 0;       // still to come
    float regular_timer = 0.0f;  // until the next one
    int caught = 0;
    int most_caught = 0;  // a tab pays once: winning back what a bill took pays nothing
    float clock = 0.0f;  // seconds left in a Race
    const Speech* radio = nullptr;  // what is being said over the radio
    float radio_age = 0.0f;       // for how long so far

    /// Tabs that could still be caught: falling, or not thrown yet.
    [[nodiscard]] int tabs_left() const;
};

[[nodiscard]] std::string_view mission_loss_text(MissionState::Loss loss);

}  // namespace shooter
