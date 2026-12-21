#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/rng.hpp"

namespace shooter {

// Ship parts: what is installed in each of a ship's six part slots and two module slots, and
// what the ship's stats come to. A part's kind decides which stats it can carry, so a plating
// never adds fire rate. The design is the "Space Shooter RPG design" doc, "Ship parts".

enum class PartKind { Core, Wings, Engine, Plating, Reactor, Shield, Module };
inline constexpr int kPartKinds = 7;

/// The slots, in the order the loadout screen lists them: six parts, then two modules.
inline constexpr int kPartSlots = 8;
inline constexpr std::array<PartKind, kPartSlots> kSlotKinds{PartKind::Core,    PartKind::Wings,  PartKind::Engine,
                                                             PartKind::Plating, PartKind::Reactor, PartKind::Shield,
                                                             PartKind::Module,  PartKind::Module};
[[nodiscard]] constexpr PartKind slot_kind(int slot) {
    return kSlotKinds[static_cast<std::size_t>(slot < 0 || slot >= kPartSlots ? 0 : slot)];
}

/// What a part can add. Percentages are of the class's own value; the rest are counts or
/// game units.
enum class PartStat {
    Damage,          // % primary weapon damage
    FireRate,        // % shots per second
    Handling,        // % how quickly the ship reaches the speed the stick asks for
    Speed,           // % top speed
    HullPoints,      // + hull points
    SpecialCharge,   // % how fast the special meter fills
    Bombs,           // + bombs at the start of a run and in the bay
    Shield,          // shield layers, back after each life and recharging
    ShieldRecharge,  // % how fast a lost layer comes back
    PickupRange,     // game units: power-ups this far off drift in
    SalvageFind,     // % more salvage from kills and bosses
};
inline constexpr int kPartStatCount = 11;

struct PartStatSpec {
    PartStat stat;
    std::string_view key;    // in save files: "fire_rate"
    std::string_view label;  // on screen: "FIRE RATE"
    int max;                 // the most one part (and one ship) can carry
    bool percent;
};
inline constexpr std::array<PartStatSpec, kPartStatCount> kPartStats{{
    {PartStat::Damage, "damage", "DAMAGE", 100, true},
    {PartStat::FireRate, "fire_rate", "FIRE RATE", 60, true},
    {PartStat::Handling, "handling", "HANDLING", 100, true},
    {PartStat::Speed, "speed", "SPEED", 40, true},
    {PartStat::HullPoints, "hull_points", "HULL", 6, false},
    {PartStat::SpecialCharge, "special_charge", "SPECIAL", 100, true},
    {PartStat::Bombs, "bombs", "BOMBS", 3, false},
    {PartStat::Shield, "shield", "SHIELD", 3, false},
    {PartStat::ShieldRecharge, "shield_recharge", "RECHARGE", 75, true},
    {PartStat::PickupRange, "pickup_range", "PICKUP", 120, false},
    {PartStat::SalvageFind, "salvage_find", "SALVAGE", 100, true},
}};
[[nodiscard]] constexpr const PartStatSpec& stat_spec(PartStat s) { return kPartStats[static_cast<std::size_t>(s)]; }

/// Whether a part of `kind` can carry `stat`.
[[nodiscard]] bool carries(PartKind kind, PartStat stat);
/// The stats a part of `kind` can carry, in kPartStats order.
[[nodiscard]] std::vector<PartStat> kind_stats(PartKind kind);

/// How rare a part is. Only Standard parts drop until loot brings the rest.
enum class Rarity { Scrap, Standard, Tuned, Prototype, FleetSet, Relic };
inline constexpr int kRarities = 6;
[[nodiscard]] std::string_view rarity_key(Rarity r);  // "standard"

/// A part as installed or offered.
struct Part {
    PartKind kind = PartKind::Core;
    Rarity rarity = Rarity::Standard;
    int level = 0;  // the stock part is level 0; parts found or bought are Mk I to Mk III
    std::string name;
    std::array<int, kPartStatCount> stats{};

    [[nodiscard]] int stat(PartStat s) const { return stats[static_cast<std::size_t>(s)]; }
    int& stat(PartStat s) { return stats[static_cast<std::size_t>(s)]; }
    bool operator==(const Part&) const = default;
};

/// Everything installed, one part per slot.
struct Parts {
    std::array<Part, kPartSlots> slots;

    [[nodiscard]] const Part& at(int slot) const { return slots[static_cast<std::size_t>(slot)]; }
    Part& at(int slot) { return slots[static_cast<std::size_t>(slot)]; }
    bool operator==(const Parts&) const = default;
};

/// The part every new ship has in a slot of `kind`: nothing added.
[[nodiscard]] Part stock_part(PartKind kind);
/// A stock part in every slot.
[[nodiscard]] Parts stock_parts();

inline constexpr int kMaxMark = 3;
/// The part's picture in the atlas: its line's, or its kind's stock picture.
[[nodiscard]] std::string_view part_icon(const Part& part);
/// What the part is and does, a sentence or two in the font's characters.
[[nodiscard]] std::string_view part_description(const Part& part);
/// Every part picture the game draws.
[[nodiscard]] std::vector<std::string_view> part_icons();

/// How many lines of `kind` there are (modules come in two, the rest in one).
[[nodiscard]] int part_lines(PartKind kind);
/// A Standard part: `line` of `kind` (wrapping round), Mk `mark` (1 to kMaxMark).
[[nodiscard]] Part standard_part(PartKind kind, int line, int mark);
/// A part found `wave` waves into a run: any kind and line, a mark that tends to rise with the
/// wave, and never below `min_mark`.
[[nodiscard]] Part roll_part(Rng& rng, int wave, int min_mark = 1);

/// What a trader asks for a part, by mark (Mk 0 is stock and worth nothing).
inline constexpr std::array<std::int64_t, kMaxMark + 1> kMarkPrices{0, 80, 200, 450};
[[nodiscard]] std::int64_t part_value(const Part& part);
/// What scrapping a spare part gives back: a quarter of its price.
[[nodiscard]] std::int64_t scrap_value(const Part& part);

/// Spare parts a pilot can keep (the hold, until loot brings the cargo grid).
inline constexpr int kMaxSpares = 20;

/// What the installed parts add up to, stat by stat, capped at each stat's max.
struct ShipStats {
    std::array<int, kPartStatCount> bonus{};

    [[nodiscard]] int get(PartStat s) const { return bonus[static_cast<std::size_t>(s)]; }
    /// 1 + a percentage stat, as a multiplier.
    [[nodiscard]] float scale(PartStat s) const { return 1.0f + static_cast<float>(get(s)) / 100.0f; }
    bool operator==(const ShipStats&) const = default;
};
[[nodiscard]] ShipStats ship_stats(const Parts& parts);

/// Seconds for a lost shield layer to come back, before the recharge stat.
inline constexpr float kShieldRechargeSeconds = 12.0f;
[[nodiscard]] float shield_recharge_seconds(const ShipStats& stats);

/// The slot's key in save files: "core" ... "shield", "module1", "module2".
[[nodiscard]] std::string_view slot_key(int slot);
/// The slot's label on screen: "CORE" ... "SHIELD", "MODULE".
[[nodiscard]] std::string_view slot_label(int slot);

/// Reads one `<slot>.<field>` save line into `parts` (name, rarity, level or a stat), clamped,
/// dropping a stat the slot's kind can't carry. False if the key is no part field.
bool read_part_field(Parts& parts, std::string_view key, std::string_view value);
/// Reads one field of a part (`kind`, `name`, `rarity`, `level` or a stat) into `part`,
/// clamped. A stat the kind can't carry is dropped by fit_stats once the kind is known.
bool read_part_value(Part& part, std::string_view field, std::string_view value);
/// Clears any stat `part`'s kind can't carry.
void fit_stats(Part& part);
/// The parts as `<slot>.<field>=<value>` lines.
[[nodiscard]] std::string format_parts(const Parts& parts);
/// One part as `<prefix>.<field>=<value>` lines, its kind included when `with_kind`.
[[nodiscard]] std::string format_part(const Part& part, std::string_view prefix, bool with_kind);
[[nodiscard]] std::string_view kind_key(PartKind kind);  // "core"
/// A part name as kept: upper case, only characters the font has, at most kMaxPartName.
inline constexpr std::size_t kMaxPartName = 24;
[[nodiscard]] std::string clean_part_name(std::string_view raw);

}  // namespace shooter
