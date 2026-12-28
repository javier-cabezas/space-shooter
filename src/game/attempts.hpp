#pragma once

#include <string>
#include <string_view>

#include "game/mission.hpp"
#include "game/player.hpp"

namespace shooter {

// How long missions really take, to check the campaign's length against its plan ("Where sixty
// hours come from" in docs/PLAN.md). Every attempt by a pilot is a line in a file on the player's
// own computer, and nothing in the game reads it back.

/// One flight of a mission by a pilot, however it ended.
struct Attempt {
    std::string pilot;
    Hull hull = Hull::Lance;
    int level = 1;            // as the flight started
    std::string_view mission;  // the mission's id
    bool won = false;
    MissionState::Loss loss = MissionState::Loss::None;  // with `won` false: None if it was left early
    int seconds = 0;  // in flight, until it was decided; time spent paused doesn't count
    int wave = 1;     // the last one reached
    int act = 1;      // the one it was flown from: 1 is the start
    bool operator==(const Attempt&) const = default;
};

/// The first line of the file, which is comma-separated so that a spreadsheet opens it.
inline constexpr std::string_view kAttemptHeader = "ended,pilot,class,level,mission,result,seconds,wave,from_act\n";

/// The attempt as a line of the file. `ended` is when the flight ended, for the first column.
[[nodiscard]] std::string format_attempt(const Attempt& attempt, std::string_view ended);

}  // namespace shooter
