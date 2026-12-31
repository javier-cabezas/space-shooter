#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "game/mission.hpp"

namespace shooter {

// What people say: the briefings and debriefs around a mission, the radio during it, and the
// Board's notice after it. docs/design/STORY.md has the cast and how each of them talks.

enum class Speaker { Hale, Tanaka, Bear, Wren, Dov, Finch, Kane };

[[nodiscard]] std::string_view speaker_name(Speaker who);
/// The sprite of their portrait: "face_hale".
[[nodiscard]] std::string_view speaker_face(Speaker who);

struct Speech {
    Speaker who = Speaker::Hale;
    std::string_view text;
};

/// One of the two things the pilot can answer, and what that gets back. Neither is the wrong one.
struct Reply {
    std::string_view text;
    Speech answer;
};

struct Scene {
    std::span<const Speech> lines;
    std::span<const Reply> replies{};  // two after the last line, or none
};

/// A line on the radio as a wave of the script is announced, the first time through only.
struct RadioCall {
    int wave = 1;
    Speech line;
};

/// What a boss has something to say about: a weapon breaking or a phase ending, never an attack.
enum class BossCue { FirstGun, FirstPhase, SecondPhase };
inline constexpr std::size_t kBossCues = 3;

/// What else somebody has something to say about, whenever it happens.
enum class Cue {
    HalfTheTargets,  // half of Wren's painted targets are hit
    ShieldDown,      // Bear's shield has gone for the first time
    TanakaCounts,    // she has shot down ten
    CountWon,        // you shot down more than she did
    CountLost,       // or not
    Captain,         // the raiders' captain is coming in
    LightsOut,       // Kane has no light left
    LightsLeft,      // or he has some, and turns them on you
    Overdriven,      // the guns have gone into overdrive for the first time
    PatchStuck,      // an armour patch is on the ship's nose
    Sentries,        // both sentries are here
    OneSentry,       // and now there is one
    SquadronFound,   // every recorder of a squadron has been found, for the first time
    ScowShaken,      // shooting Kane's scow has shaken more out of it
    BundleBroke,     // a bundle of recorders came apart before anybody caught it
    LastThrown,      // Kane's own is on its way down
    WrenHides,       // something came close enough to make her stop welding
    SuitLow,         // and her suit has little left
    PartCaught,      // the ship has a part of the wing behind it
    PartGiven,       // and Wren has it
    PartStolen,      // or a thief has
    WingOn,          // the first wing is on, and its gun works
    LeftLit,         // a beacon has gone by with its light still on
    RunnerHere,      // the first messenger has overtaken you
    RunnerAway,      // one has got away
    HeatWon,         // you put out more of them than Tanaka in a heat
    HeatLost,        // or she did
    MastInSight,     // the mast at the end of the lane is coming up
    QuarryBolts,     // you came too close to the ship that you follow
    QuarryDark,      // it has put its lights out
    SignalLow,       // it has been out of sight for a while
    SleeperWakes,    // the first machine in the yard has woken up
    Watched,         // a watch light has had you for too long
    CrateLeft,       // the ship ahead has put its crate down
    FuseBlown,       // a circuit of the relay has lost its power for a while
    PowerBack,       // and has it again, from another fuse
    CircuitOut,      // both guns of one are gone
    PowerSurge,      // what is under power was shot at for too long
    RingLive,        // two plates of the ring are under power now
    RingTwo,         // a second ring turns the other way
    RingInside,      // the ship has been inside the ring for too long
    LockBroken,      // one of the three locks is open
    LockMended,      // and shut again
    CoreOpen,        // all three were open at once
    CoreShut,        // it shut again before it was hurt enough
    RelayDark,       // it is out for good
    ConvoyWaits,     // the freighters have stopped, because the ship is too far away
    Boarded,         // a raider is at the side of one
    FreighterLost,   // one of them is gone
    GateAhead,       // the first of Kane's toll gates comes
    CurtainHit,      // a shot ended in its curtain
    GateOpen,        // all of its guns are gone
    EngineOut,       // the damaged one has stopped
    BearTurns,       // Bear comes back for it
    Hooked,          // Bear is on the line
    HookedAgain,     // and he is again, after it was cut
    TowSwings,       // he has been swung into something
    TowShieldDown,   // the shield round his dead ship is gone
    LineCut,         // raiders have cut the line
    MinesAhead,      // the first row of mines is coming
    MinesPlated,     // somebody has shot at them
    HaleDark,        // Hale has switched his engine off, because a light is coming
    TakenForWreck,   // a light has gone over the ship while it was cold
    Spotted,         // or while it was not, for too long
    Heard,           // a patrol has heard its engine close by
    WallComes,       // the first wall of light is about to come
    Knocked,         // the ship has drifted into a wreck
    FallsBehind,     // it is losing him
    MinesOpened,     // Bear's shield has set some of them off
};
struct CueLine {
    Cue cue;
    Speech line;
};

/// A notice from the Board: what the pilot is wanted for, and what it adds to their bounty.
struct Charge {
    std::string text;  // empty if nothing was charged
    std::int64_t amount = 0;
};

struct MissionStory {
    std::string_view id;  // MissionSpec::id
    Scene briefing;
    Scene debrief;
    std::span<const RadioCall> radio;
    std::string_view charge;  // what the first win is wanted for
    std::int64_t amount = 0;
    std::span<const Speech> boss{};  // one line for each BossCue, or none
    std::span<const Speech> guns{};  // one as each of the station's guns comes back on, or none
    std::span<const Speech> mishap{};  // one as the bonus is missed for the first time, or none
    std::span<const CueLine> cues{};
    std::span<const Speech> calls{};  // that Hale makes at the end of his hour, one after another, or none
};

// What fits on the screens these are drawn on, in characters (see draw_scene and draw_radio).
inline constexpr std::size_t kSceneRow = 37;
inline constexpr std::size_t kSceneRows = 4;
inline constexpr std::size_t kReplyRow = 32;
inline constexpr std::size_t kRadioRow = 44;
inline constexpr std::size_t kRadioRows = 2;
inline constexpr std::size_t kChargeRow = 38;

inline constexpr std::int64_t kMaxBounty = 999'999'999;

[[nodiscard]] std::span<const MissionStory> stories();
/// The story around a mission, or nullptr.
[[nodiscard]] const MissionStory* find_story(std::string_view mission_id);
/// What is said on the radio as wave `wave` of a mission is announced, or nullptr.
[[nodiscard]] const Speech* radio_call(std::string_view mission_id, int wave);

/// What the boss of a mission says at `cue`, or nullptr.
[[nodiscard]] const Speech* boss_call(std::string_view mission_id, BossCue cue);

/// What is said about `cue` in a mission, or nullptr.
[[nodiscard]] const Speech* cue_call(std::string_view mission_id, Cue cue);

/// What is said as gun `gun` (from 0) of the station is mended, or nullptr.
[[nodiscard]] const Speech* gun_call(std::string_view mission_id, int gun);

/// What is said the first time that the bonus is missed, or nullptr.
[[nodiscard]] const Speech* mishap_call(std::string_view mission_id);

/// How a mission was flown, as far as the Board cares.
struct FlightReport {
    int wins = 0;  // how often it has been won, this time included; 0 if it was not won this time
    int hull_hits = 0;  // hits that got through to the hull
    int hull_left = 0;  // as it was won
    MissionState::Loss loss = MissionState::Loss::None;
};
/// The Board's notice for it. A first win has the mission's own; after that it depends on how it
/// was flown, and on how often. Nothing if the mission was left early.
[[nodiscard]] Charge mission_charge(const MissionSpec& spec, const FlightReport& flight);
/// An amount as the notice prints it: "49,200".
[[nodiscard]] std::string amount_text(std::int64_t amount);

}  // namespace shooter
