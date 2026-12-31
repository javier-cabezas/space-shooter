#pragma once

#include <algorithm>
#include <array>
#include <bitset>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/math.hpp"
#include "game/beacons.hpp"
#include "game/boss.hpp"
#include "game/chase.hpp"
#include "game/crossfire.hpp"
#include "game/field.hpp"
#include "game/player.hpp"
#include "game/lane.hpp"
#include "game/squad.hpp"
#include "game/relay.hpp"
#include "game/convoy.hpp"
#include "game/quiet.hpp"
#include "game/tow.hpp"
#include "game/roll_call.hpp"
#include "game/wings.hpp"
#include "game/waves.hpp"

namespace shooter {

struct Speech;  // story.hpp

// Missions: flights with a script, an objective and an end, as opposed to the endless run. The
// story they tell is in docs/design/STORY.md, and World flies them (see World::begin_mission).

/// The rules a mission is flown by. STORY.md lists the kinds still to come.
enum class MissionKind {
    Waves,   // survive every scripted wave
    Defend,  // survive them with the station behind you still standing
    Catch,   // collect enough of what the couriers throw, and see the big order across
    Hold,    // stay inside each marked ring until it fills
    Race,    // be at the end of the lane before the clock runs out
    Escort,  // see others across who only go on while you are with them
    Quiet,   // follow somebody without being seen, and without a shot
    Crack,   // take one huge machine apart in the right order
    Tow,     // bring somebody home on a line
    Boss,    // beat the boss at the end of the script
};

/// What a mission is to its region, which decides what it opens. STORY.md lists those to come.
enum class MissionRole {
    Story,     // told in order, and all of them come before the boss
    Contract,  // work on the side: the boss asks for some of it, whichever it is
    Character,  // about one of the squadron. It counts for the boss like a contract
    Hidden,    // the same, but it isn't on the map before it is open
};

/// One scripted wave. `threat` is the wave of the endless run it is as hard as: it sets enemy
/// strength and the level of the parts found, as the wave number does there.
struct MissionWave {
    int threat = 1;
    std::span<const WaveGroup> groups;  // empty for the boss
    bool boss = false;
};

/// A part of a mission that asks for something of its own. It starts with a pause and the name of what is
/// next, and a mission lost later can be tried again from here.
struct MissionAct {
    int first_wave = 1;
    std::string_view name;
    std::string_view objective;  // one line, shown under the name
};

/// Something extra to manage in a mission, for a gold mark on the map. It has to be done in one flight
/// from the start.
/// Defend asks that the station never falls low or that Wren hardly ever has to stop, Hold that no thief gets away with fuel, Catch that no
/// driver is lost or none of the Ninth's recorders is, and Race that the ship is there before Tanaka, or wins most heats against her. Tow asks that nobody cuts the line, Escort that no freighter is lost, Quiet that nothing ever sees the ship, and Crack that no surge is set off. The raid on the depot asks to
/// charge the guns full so many times. An act with a count or with lights asks to
/// beat Tanaka's count, or to leave no light on.
struct MissionBonus {
    static constexpr float kStationLeft = 1.0f / 3.0f;  // Defend: never less of the station than this
    static constexpr int kStops = 10;  // Defend, of Wren at her welding: she may be stopped this often
    std::string_view text;  // empty if the mission has none
    int salvage = 0;        // paid each time it is done
};

/// What an act has to ask for besides what its kind of mission does.
struct ActTask {
    int targets = 0;       // of Wren's painted ones to hit: the act isn't over before that
    bool escort = false;   // Bear is shot at, and has to come through
    bool contest = false;  // what you shoot down is counted against what Tanaka does
    int lights = 0;        // of Kane's to shoot out. They come over the waves of the act, in pairs
};

/// One of the squadron, and the waves of the script that they fly with you.
struct WingPlan {
    Wing who = Wing::Tanaka;
    int first_wave = 1;
    int last_wave = 1;
};

/// What the backdrop shows where a mission is flown, in place of a planet chosen by the flight's seed.
struct MissionPlace {
    int planet = -1;  // one of BackgroundSim's, or -1 for any
    float planet_scale = 1.0f;
    Vec2 planet_at;   // where its centre is as the mission starts
    std::array<float, 3> sky{1.0f, 1.0f, 1.0f};  // the colour the sky is seen through
};

/// A ring to fill in a Hold mission.
struct RingPlan {
    int act = 0;       // the act it comes with, as an index
    int last_act = 0;  // and the last one it has to be kept full in: then it is taken away
    float seconds = 0.0f;  // to fill it
    Vec2 at{};
    bool towed = false;    // a hauler pulls it across the field instead
};

/// What Dov's drivers do in one act of a Catch mission.
struct CourierRun {
    int launches = 0;
    int abreast = 1;   // 2 is one from each side
    float gap = 9.5f;  // seconds between launches
    int hunters = 0;   // raiders after each launch but the first of the mission, and one more in the second half
    int order = 0;     // parcels on the hauler that brings the big order instead, with its gifts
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
    std::span<const MissionAct> acts{};  // in order, the first from wave 1; or none
    std::span<const ActTask> tasks{};  // one for each act, or none
    std::span<const WingPlan> squad{};  // who flies beside you, and when
    bool show = false;  // it is flown between Kane's grandstands, and he goes by first
    float tempo = 1.0f;  // how many times as often everything fires, the ship too
    OverdrivePlan overdrive{};  // ammunition that fires faster the more it hits, or the usual kind
    MissionBonus bonus{};
    MissionPlace place{};
    int xp = 0;       // paid for finishing it, on top of what the flight earned
    int salvage = 0;  // likewise
    // Only what the kind needs is set.
    int station_hp = 0;          // Defend: damage the station can take
    float gun_seconds = 0.0f;    // Defend: how long Wren needs to mend each gun, from the second act on; 0 for no guns
    int parcels_needed = 0;      // Catch: parcels to collect
    std::span<const CourierRun> couriers{};  // Catch: who throws them, one for each act
    std::span<const RollPlan> rolls{};       // Catch: or flight recorders, one plan for each act
    std::span<const RingPlan> rings{};       // Hold: what to fill
    std::span<const WeldPlan> welds{};       // Defend: what Wren welds, one plan for each act, instead of a station to keep
    float clock = 0.0f;          // Race: seconds to start with
    float par = 0.0f;            // Race: how long Tanaka takes
    std::span<const LanePlan> lane{};  // Race: what is in the way, one plan for each act
    std::span<const HeatPlan> heats{};  // Race: against Tanaka for Kane's beacons, one for each act, instead of through gates to the doors
    std::span<const ChasePlan> chases{};  // Race: after somebody through the dark, one for each act, without a clock
    std::span<const ConvoyPlan> convoys{};  // Escort: the way, one plan for each act
    std::span<const QuietPlan> quiets{};  // Quiet: what searches the place, one plan for each act
    std::span<const RelayPlan> relays{};  // Crack: what to take apart, one plan for each act
    std::span<const TowPlan> tows{};    // Tow: the way home, one plan for each act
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
/// What the pilot has to do, in one line: "CATCH 110 PARCELS AND SAVE THE BIG ORDER".
[[nodiscard]] std::string mission_objective(const MissionSpec& spec);
/// What to do first, for the banner it begins under: what its first act asks for, if that is something else.
[[nodiscard]] std::string opening_objective(const MissionSpec& spec);
/// Whether the objective ends the acts and the mission. The script of an act starts over until it is met.
[[nodiscard]] constexpr bool mission_repeats(const MissionSpec& spec) {
    return spec.kind == MissionKind::Catch || spec.kind == MissionKind::Hold || spec.kind == MissionKind::Race || spec.kind == MissionKind::Tow || spec.kind == MissionKind::Crack ||
           spec.kind == MissionKind::Escort || spec.kind == MissionKind::Quiet ||
           !spec.welds.empty();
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

    /// One of the Perch's guns. They start in pieces, and Wren mends them one after another.
    struct Gun {
        static constexpr float kReach = 420.0f;        // how far it shoots at anything but a breaker,
        static constexpr float kArcDeg = 40.0f;        // this far either side of straight up
        static constexpr float kBreakerLane = 78.0f;   // a breaker has to come this close to being in front of it
        static constexpr float kFireSeconds = 0.6f;
        static constexpr float kDamage = 3.0f;         // times the wave's enemy hit point scale
        static constexpr float kShotSpeed = 620.0f;
        static constexpr float kTurnRate = 5.0f;       // radians a second
        static constexpr int kRepair = 30;             // hull Wren patches up as she finishes one
        Vec2 pos;
        float mended = 0.0f;  // 0 is in pieces, 1 is working
        float facing = 0.0f;  // heading of its barrels
        float cooldown = 0.0f;
        float flash = 0.0f;   // seconds of glow after a shot, or after it comes on
        bool held = false;    // a raider is cutting at it: it is neither mended nor fired
        [[nodiscard]] bool on() const { return mended >= 1.0f; }
    };
    /// Where they stand, from the middle of the field.
    static constexpr std::array<float, 4> kGunX{-126.0f, -62.0f, 64.0f, 128.0f};
    static constexpr float kGunY = 64.0f;  // up from the bottom edge
    std::vector<Gun> guns;  // empty if the mission has none

    [[nodiscard]] int guns_on() const { return static_cast<int>(std::ranges::count_if(guns, &Gun::on)); }
    /// The gun Wren is working on: the first that isn't on, or nullptr.
    [[nodiscard]] const Gun* mending() const {
        const auto it = std::ranges::find_if(guns, [](const Gun& g) { return !g.on(); });
        return it == guns.end() ? nullptr : &*it;
    }

    /// Whether something of this size at `pos` has reached the station.
    [[nodiscard]] static constexpr bool touches(Vec2 pos, float radius) {
        const float dx = pos.x < kFieldWidth * 0.5f ? kFieldWidth * 0.5f - pos.x : pos.x - kFieldWidth * 0.5f;
        return dx < kHalfWidth + radius && pos.y + radius > kFieldHeight - kHeight;
    }
};

/// Dov's hauler. It tows a ring in a Hold mission and brings the big order in a Catch mission.
struct Hauler {
    static constexpr float kSpeed = 7.5f;     // crossing with the big order
    static constexpr float kHeight = 250.0f;
    static constexpr float kStart = -105.0f;  // from outside the left edge to outside the right one
    static constexpr int kHp = 100;            // hits from the hunters it can take
    static constexpr int kGiftEvery = 8;      // one of so many throws is a gift
    static constexpr float kFlashSeconds = 0.12f;
    static constexpr float kTowSpeed = 92.0f;  // with a ring behind it
    static constexpr float kHook = 66.0f;      // from its middle back to where the rope is tied
    Vec2 pos;
    float heading = 90.0f;  // degrees, clockwise from up
    float turn = 0.0f;      // how far round it has towed a ring, in radians
    int hp = kHp;
    int thrown = 0;
    int parcels = 0;     // still aboard
    float flash = 0.0f;  // seconds of glow after a hit
    [[nodiscard]] bool gone() const { return pos.x > kFieldWidth - kStart; }
    [[nodiscard]] Vec2 hook() const { return pos - from_angle(heading * kDegToRad, kHook); }
};

/// A ring to stay inside in a Hold mission.
struct HoldRing {
    static constexpr float kRadius = 60.0f;
    static constexpr float kSway = 92.0f;       // it drifts further than its radius, so parking loses it
    static constexpr float kIdleTurn = 14.0f;  // degrees a second
    static constexpr float kPumpTurn = 48.0f;
    static constexpr float kDrainRate = 0.2f;  // one that hasn't been full yet empties this fast when left
    static constexpr float kTowRope = 112.0f;  // from the hauler's hook to the middle of the ring
    Vec2 anchor;
    Vec2 pos;
    float need = 1.0f;  // seconds to fill it
    float held = 0.0f;  // seconds filled so far
    int last_act = 0;
    float age = 0.0f;   // seconds since it came
    float leaving = 0.0f;  // how fast it is being taken away, or 0
    bool towed = false;
    bool sealed = false;  // it has been full once: only a thief gets anything out of it
    bool hosed = false;   // which one is doing right now
    float turned = 0.0f;  // degrees its fuel arms have gone round: faster while they pump, until it is full
    bool occupied = false;
    bool full = false;
};

/// A driver flying past in a Catch mission, throwing our supplies out of the hatch.
struct Courier {
    static constexpr float kSpeed = 66.0f;
    static constexpr int kHp = 8;      // hits from a hunter it can take
    static constexpr float kFlashSeconds = 0.12f;
    static constexpr int kThrows = 6;  // parcels and gifts each one throws
    static constexpr int kGifts = 1;   // how many of those are gifts
    Vec2 pos;
    float direction = 1.0f;
    int hp = kHp;
    int thrown = 0;
    int gift_at = 0;  // which throw is the gift
    float flash = 0.0f;  // seconds of glow after a hit
};

/// Something a courier threw: a parcel to catch, or one of Kane's gifts to leave alone or to shoot, which
/// blows up what is around it.
struct Parcel {
    static constexpr float kRadius = 13.0f;
    static constexpr float kFallSpeed = 95.0f;
    static constexpr float kBurnSeconds = 3.4f;   // what falls out of a wreck is on fire, and gone after this
    static constexpr float kBurnFall = 150.0f;    // and falls faster
    static constexpr float kBlastRadius = 95.0f;  // of a gift
    static constexpr float kBlastDamage = 22.0f;  // times the wave's enemy hit point scale
    static constexpr float kSway = 14.0f;
    Vec2 pos;
    float anchor_x = 0.0f;
    float drift = 0.0f;  // sideways speed
    float age = 0.0f;
    float fuse = 0.0f;   // seconds until it has burnt up, or 0 if it isn't on fire
    bool gift = false;
    bool taken = false;
};

/// How a mission in flight is going.
struct MissionState {
    enum class Outcome { Flying, Won, Lost };
    /// Why it was lost.
    enum class Loss { None, ShipLost, StationLost, OutOfParcels, OutOfTime, OrderLost, BearDown, RecordersLost, WrenIn, AlarmRaised, QuarryLost, BearAdrift, ConvoyLost, HaleTurnedBack, HaleLost };
    static constexpr float kWonSeconds = 3.3f;       // from winning to the result: the ship flies off
    static constexpr float kWaggleAt = 0.5f;         // seconds into that, it waggles its wings,
    static constexpr float kBurnAt = 1.7f;           // and lights its engines and leaves
    static constexpr float kSkipAfter = 0.8f;        // a button skips the rest, but not one still being mashed
    static constexpr float kWonGrace = 0.1f;         // seconds of safety at a time once it is won
    static constexpr float kRadioSeconds = 6.0f;     // a line on the radio stays this long
    static constexpr float kBossRadioSeconds = 3.3f;  // and what the boss says as he backs away, this long
    static constexpr float kFirstCourier = 3.0f;     // seconds into each act of a Catch mission
    static constexpr float kFirstHunters = 9.0f;     // and into the one with the big order
    static constexpr float kHunterGap = 7.5f;        // between those who go for it

    const MissionSpec* spec = nullptr;
    Outcome outcome = Outcome::Flying;
    Loss loss = Loss::None;
    float won_timer = 0.0f;
    int seconds = 0;  // how long it took to win or lose
    int hull_hits = 0;  // hits that got through to the hull
    int hull_left = 0;  // as it was won
    int act = 0;           // the one being flown, as an index into the mission's acts
    int first_act = 0;     // where this flight began
    bool retried = false;  // which was not the first act
    int act_wave = 1;      // the number of its first wave, which goes on counting as a script starts over
    bool bonus_missed = false;
    bool bonus_won = false;
    Station station;
    std::vector<HoldRing> rings;
    std::vector<Courier> couriers;
    std::vector<Parcel> parcels;
    std::optional<Hauler> hauler;
    int launches = 0;            // of this act's couriers, so far
    float courier_timer = 0.0f;  // until the next one, or the next hunters for the hauler
    int caught = 0;
    int most_caught = 0;  // a parcel pays once: winning back what a gift took pays nothing
    float clock = 0.0f;  // seconds left in a Race
    Lane lane;
    std::vector<Wingman> squad;
    std::vector<Target> targets;
    int targets_hit = 0;
    int target_patterns = 0;    // that have come so far
    float target_timer = 0.0f;  // until the next one
    int own_kills = 0;          // while they are being counted
    std::vector<ShowLight> lights;
    int lights_out = 0;
    int lights_left = 0;  // that got away and shine on you in the fight with Kane
    Overdrive overdrive;
    std::vector<Patch> patches;
    RollCall roll;
    Yard yard;
    BeaconRace race;
    Chase chase;
    Relay relay;
    Convoy convoy;
    Quiet quiet;
    Tow tow;
    float show_time = 0.0f;  // seconds since the start of a show
    std::bitset<96> said;    // a bit for each Cue that has been spoken about
    const Speech* radio = nullptr;  // what is being said over the radio
    float radio_age = 0.0f;       // for how long so far
    float radio_seconds = kRadioSeconds;  // and how long it stays
    bool radio_cue = false;               // whether it answers something that has just happened: it is heard out,
    const Speech* radio_next = nullptr;   // and what the next wave opens with waits for it

    /// Seconds since it was won.
    [[nodiscard]] float won_age() const { return outcome == Outcome::Won ? kWonSeconds - won_timer : 0.0f; }
    /// Parcels that could still be caught: falling, or not thrown yet.
    [[nodiscard]] int parcels_left() const;
    /// The parcels the acts after this one bring.
    [[nodiscard]] int parcels_to_come() const;
    /// How far down the lane the ship is, and Tanaka, from 0 to 1.
    [[nodiscard]] float lane_done() const;
    [[nodiscard]] float rival_done() const;
    /// Whether it is ahead of her, or was as it got there.
    [[nodiscard]] bool ahead() const {
        const bool decided = outcome == Outcome::Won || rival_done() >= 1.0f;
        return decided ? !bonus_missed : lane_done() >= rival_done();
    }
    /// Whether the end of the lane is in this act, and whether that is the doors.
    [[nodiscard]] bool last_leg() const { return static_cast<std::size_t>(act) + 1 >= spec->lane.size(); }
    [[nodiscard]] bool doors() const { return last_leg() && spec->heats.empty() && spec->chases.empty(); }
    /// The heat against Tanaka that is being flown, or nullptr.
    [[nodiscard]] const HeatPlan* heat() const {
        const auto now = static_cast<std::size_t>(act);
        return now < spec->heats.size() ? &spec->heats[now] : nullptr;
    }
    /// How the ship that is being followed flies in this act, or nullptr.
    [[nodiscard]] const ChasePlan* chase_plan() const {
        const auto now = static_cast<std::size_t>(act);
        return now < spec->chases.size() ? &spec->chases[now] : nullptr;
    }
    /// What is to be taken apart in the act being flown, or nullptr.
    [[nodiscard]] const RelayPlan* relay_plan() const {
        const auto now = static_cast<std::size_t>(act);
        return now < spec->relays.size() ? &spec->relays[now] : nullptr;
    }
    /// The way of the freighters in the act being flown, or nullptr.
    [[nodiscard]] const ConvoyPlan* convoy_plan() const {
        const auto now = static_cast<std::size_t>(act);
        return now < spec->convoys.size() ? &spec->convoys[now] : nullptr;
    }
    /// What searches the place in the act being flown, or nullptr.
    [[nodiscard]] const QuietPlan* quiet_plan() const {
        const auto now = static_cast<std::size_t>(act);
        return now < spec->quiets.size() ? &spec->quiets[now] : nullptr;
    }
    /// The way home in the act being flown, with Bear on the line, or nullptr.
    [[nodiscard]] const TowPlan* tow_plan() const {
        const auto now = static_cast<std::size_t>(act);
        return now < spec->tows.size() ? &spec->tows[now] : nullptr;
    }
    /// What the act being flown asks for, on top of the rest.
    [[nodiscard]] const ActTask& task() const {
        static constexpr ActTask kNone{};
        const auto now = static_cast<std::size_t>(act);
        return now < spec->tasks.size() ? spec->tasks[now] : kNone;
    }
    /// The recorders that the act being flown brings back, or nullptr.
    [[nodiscard]] const RollPlan* roll_plan() const {
        const auto now = static_cast<std::size_t>(act);
        return now < spec->rolls.size() ? &spec->rolls[now] : nullptr;
    }
    /// What Wren welds in the act being flown, or nullptr.
    [[nodiscard]] const WeldPlan* weld_plan() const {
        const auto now = static_cast<std::size_t>(act);
        return now < spec->welds.size() ? &spec->welds[now] : nullptr;
    }
    /// Whether there are targets left to hit before the act can end.
    [[nodiscard]] bool targets_wanted() const { return targets_hit < task().targets; }
    /// Whether wave `wave` of the script is the last of the act being flown.
    [[nodiscard]] bool ends_act(int wave) const {
        const auto next = static_cast<std::size_t>(act) + 1;
        return wave + 1 >= (next < spec->acts.size() ? spec->acts[next].first_wave : static_cast<int>(spec->waves.size()) + 1);
    }
    [[nodiscard]] const Wingman* wingman(Wing who) const {
        const auto it = std::ranges::find_if(squad, [who](const Wingman& w) { return w.who == who && !w.leaving; });
        return it == squad.end() ? nullptr : &*it;
    }
    /// Bear while he is the one they shoot at, or nullptr.
    [[nodiscard]] const Wingman* escorted() const { return task().escort ? wingman(Wing::Bear) : nullptr; }
    /// Where Kane's ship is as it goes by over the stands, or nothing before and after.
    [[nodiscard]] std::optional<Vec2> flyby() const;
    static constexpr float kFlybyStart = 0.6f;
    static constexpr float kFlybySeconds = 5.2f;
    /// Whether the big order still has to get across.
    [[nodiscard]] bool order_pending() const;
};

/// The act that starts with this wave of the script, as an index, or -1.
[[nodiscard]] int act_starting(const MissionSpec& spec, int wave);

[[nodiscard]] std::string_view mission_loss_text(MissionState::Loss loss);

}  // namespace shooter
