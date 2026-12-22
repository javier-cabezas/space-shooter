#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "game/combat.hpp"
#include "game/hangar.hpp"
#include "game/progress.hpp"
#include "game/skills.hpp"

namespace shooter {

// Pilots: the characters the player creates and keeps. Each flies one class of ship (a hull
// frame), has a name, a look, installed parts, skills, experience and their own salvage, and
// is saved in a file of its own.

/// How many pilots can be kept, one save slot each.
inline constexpr int kPilotSlots = 6;
inline constexpr std::size_t kMaxNameLength = 12;
/// What a name may hold, in the order the name keyboard lays them out.
inline constexpr std::string_view kNameChars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789- ";

/// The class a hull frame makes: Striker (Lance), Vanguard (Aegis), Phantom (Wisp).
[[nodiscard]] std::string_view class_name(Hull hull);

struct Pilot {
    static constexpr int kVersion = 7;  // 5: beaten missions, 6: the Statement, 7: slower levels, challenge
    std::string name;
    Hull hull = Hull::Lance;
    Outfit outfit = stock_outfit(Hull::Lance);
    std::vector<Part> spares;  // parts in the 8x3 cargo grid, at most kMaxSpares (24)
    std::int64_t salvage = 0;
    std::int64_t xp = 0;
    Challenge challenge = Challenge::Normal;  // chosen in the hangar, for every flight
    SkillRanks skills{};
    MissionLog missions;  // beaten so far
    std::int64_t owed = 0;  // what the Tally has charged them, on top of the first sum

    [[nodiscard]] int level() const { return pilot_level(xp); }
    [[nodiscard]] int unspent_skill_points() const { return available_skill_points(level(), skills); }

    bool operator==(const Pilot&) const = default;
};

/// A new pilot of `hull`'s class: stock outfit, no salvage.
[[nodiscard]] Pilot new_pilot(Hull hull, std::string_view name);

/// `raw` as a name: upper case, only kNameChars, no leading, trailing or doubled spaces, at
/// most kMaxNameLength. May come back empty.
[[nodiscard]] std::string clean_name(std::string_view raw);
/// A callsign to offer a new pilot, `n` picking which (it wraps round).
[[nodiscard]] std::string_view suggested_name(std::uint64_t n);

/// A pilot file's contents, or nothing if the text isn't a pilot (no class or no name). The
/// game keeps such a file as it is and never saves over it.
[[nodiscard]] std::optional<Pilot> parse_pilot(std::string_view text);
[[nodiscard]] std::string format_pilot(const Pilot& pilot);

/// The pilots a hangar.cfg from before pilots becomes: one for each hull that was upgraded or
/// repainted, keeping its look, named after the hull, with stock parts and what its levels
/// cost refunded. The unspent salvage goes to the first; with no hull touched but salvage
/// left, a Lance pilot carries it. Nothing at all: no pilots.
[[nodiscard]] std::vector<Pilot> migrate_profile(const Profile& profile);

/// Every save slot: a pilot, or empty. A locked slot holds a file that couldn't be read or
/// isn't a pilot: it is shown but can't be used, so the file is never overwritten.
struct Roster {
    std::array<std::optional<Pilot>, kPilotSlots> pilots{};
    std::array<bool, kPilotSlots> locked{};
};

}  // namespace shooter
