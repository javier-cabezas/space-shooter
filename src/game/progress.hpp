#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace shooter {

struct MissionSpec;

// A pilot's way through the campaign: which missions are beaten, how well, and what that opens
// on the map. The records are saved with the pilot (see pilot.hpp).

struct MissionRecord {
    std::string id;  // MissionSpec::id
    int wins = 0;
    // Of the wins flown from the start: none of these count for a mission taken up again from a later act.
    std::uint64_t best_score = 0;
    int best_seconds = 0;  // the fastest win, or 0 if there is none yet
    bool bonus = false;    // its bonus has been done

    bool operator==(const MissionRecord&) const = default;
};
/// One record for each mission the pilot has beaten, in the order they were first beaten.
using MissionLog = std::vector<MissionRecord>;

inline constexpr std::size_t kMaxRecords = 256;  // more missions than the game will have
inline constexpr int kMaxWins = 999'999;
inline constexpr std::uint64_t kMaxBestScore = 999'999'999'999;
inline constexpr int kMaxBestSeconds = 99 * 60 + 59;

/// Whether `id` could be a mission's: lower-case letters, digits and underscores, up to 40.
[[nodiscard]] bool valid_mission_id(std::string_view id);

[[nodiscard]] const MissionRecord* find_record(const MissionLog& log, std::string_view id);
[[nodiscard]] bool mission_beaten(const MissionSpec& spec, const MissionLog& log);

/// The id a mission has now, for one saved under the name it had before.
[[nodiscard]] std::string_view current_mission_id(std::string_view id);

/// A region's boss opens once every story mission there is beaten and this many of the others:
/// 3 of 9 once the region is complete, and the same share of what there is until then.
[[nodiscard]] int boss_needs(int region);
/// Whether the pilot may fly it: everything it comes after is beaten and, for a boss, what
/// boss_needs() says. A beaten mission always stays open.
[[nodiscard]] bool mission_open(const MissionSpec& spec, const MissionLog& log);
/// What still keeps it shut, in one line, or nothing if it is open.
[[nodiscard]] std::string mission_lock_text(const MissionSpec& spec, const MissionLog& log);

/// What a win changed.
struct WinResult {
    bool first = false;       // never beaten before
    bool best_score = false;  // beats an earlier win's score
    bool best_time = false;   // beats an earlier win's time
    bool first_bonus = false;  // the mission's bonus, for the first time
    std::vector<const MissionSpec*> opened;  // missions it opened, in the list's order
};
/// Drops records past kMaxRecords, those of missions this build doesn't know first.
void trim_log(MissionLog& log);
/// How a win was flown, as far as its record cares.
struct WinFlown {
    std::uint64_t score = 0;
    int seconds = 0;
    bool from_start = true;  // not taken up again from a later act
    bool bonus = false;
};
/// Adds a win to the log.
WinResult record_win(MissionLog& log, const MissionSpec& spec, const WinFlown& win);

/// Where a new pilot stands on the Board, and where beating Kane puts them, which is as high as
/// the Board goes.
inline constexpr int kFirstRank = 912;
inline constexpr int kTopRank = 9;
/// The pilot's place on the Board: every mission beaten in the first region moves them up.
[[nodiscard]] int board_rank(const MissionLog& log);
/// A place as the Board prints it: "912TH", "471ST".
[[nodiscard]] std::string ordinal(int n);

/// The mission to point a pilot at: the first that is open and not beaten, or else the first.
/// These two are indices into missions().
[[nodiscard]] int next_mission(const MissionLog& log);
/// The mission a step `dx` or `dy` from `from` reaches on its region's chart: the nearest one
/// that way, or `from` if there is none.
[[nodiscard]] int mission_neighbour(int from, int dx, int dy, const MissionLog& log = {});
/// Whether it is on the map: a hidden one is only once it is open.
[[nodiscard]] bool mission_shown(const MissionSpec& spec, const MissionLog& log);

}  // namespace shooter
