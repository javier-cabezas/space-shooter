#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "game/parts.hpp"
#include "game/player.hpp"

namespace shooter {

// The hangar: a ship's installed parts and how it looks. Kept between games, per pilot.

// ---- The stat levels of PR 11, replaced by parts. Kept only to read old saves and refund what
// ---- their levels cost.

/// Levels bought per stat (0: as built).
struct Upgrades {
    std::array<int, kStatCount> levels{};

    [[nodiscard]] constexpr int level(Stat s) const { return levels[static_cast<std::size_t>(s)]; }
    constexpr int& level(Stat s) { return levels[static_cast<std::size_t>(s)]; }
    bool operator==(const Upgrades&) const = default;
};

/// How far each stat could be raised, per hull, as ratings. In Hull and Stat order.
inline constexpr std::array<std::array<int, kStatCount>, 3> kStatCaps{{
    {8, 4, 6, 8},  // Lance: speed, armour, firepower, special
    {4, 8, 8, 6},  // Aegis
    {7, 5, 6, 7},  // Wisp
}};

[[nodiscard]] constexpr int stat_cap(Hull h, Stat s) {
    return kStatCaps[static_cast<std::size_t>(h)][static_cast<std::size_t>(s)];
}
/// Levels the hangar can add to a stat.
[[nodiscard]] constexpr int max_level(Hull h, Stat s) { return stat_cap(h, s) - base_rating(h, s); }

/// Salvage for each level of a stat: the first, second and third. Rising, so a fully built
/// hull takes many runs.
inline constexpr std::array<int, 3> kUpgradeCosts{100, 200, 350};
static_assert([] {
    for (int h = 0; h < 3; ++h) {
        for (int s = 0; s < kStatCount; ++s) {
            const int levels = max_level(static_cast<Hull>(h), static_cast<Stat>(s));
            if (levels < 0 || levels > static_cast<int>(kUpgradeCosts.size())) {
                return false;
            }
        }
    }
    return true;
}(), "every stat's levels need a cost");

/// What the next level of a stat costs when `level` are already bought.
[[nodiscard]] constexpr int upgrade_cost(int level) {
    return level >= 0 && level < static_cast<int>(kUpgradeCosts.size()) ? kUpgradeCosts[static_cast<std::size_t>(level)]
                                                                         : 0;
}

/// Salvage spent on levels: what they are refunded for.
[[nodiscard]] std::int64_t invested(const Upgrades& levels);
/// Reads an old `speed`, `armour`, `firepower` or `special` level into `levels`, clamped for
/// `hull`. False if `field` is none of them.
bool read_level_field(Upgrades& levels, Hull hull, std::string_view field, std::int64_t value);
[[nodiscard]] std::string_view stat_name(Stat s);

// ---- Now.

/// Paint schemes, all in the locked art style. Paint 0 is the hull's factory finish.
inline constexpr std::array<std::string_view, 4> kPaints{"FACTORY", "GRAPHITE", "SAND", "IVORY"};
/// Engine trail colours and their flame sprites.
inline constexpr std::array<std::string_view, 4> kTrails{"AMBER", "BLUE", "GREEN", "VIOLET"};
inline constexpr std::array<std::string_view, kTrails.size()> kTrailSprites{"fx_flame", "fx_flame_blue", "fx_flame_green",
                                                               "fx_flame_violet"};

/// A ship as the player has built it: its parts and its look.
struct Outfit {
    Parts parts = stock_parts();
    int paint = 0;
    int trail = 0;

    bool operator==(const Outfit&) const = default;
};

/// A hull as it leaves the factory: stock parts, its own paint and engine colour.
[[nodiscard]] inline Outfit stock_outfit(Hull h) {
    Outfit o;
    o.trail = h == Hull::Wisp ? 1 : 0;  // the Wisp has always burned blue
    return o;
}

/// Whether two outfits look the same (paint and engine colour), whatever their parts.
[[nodiscard]] inline bool same_look(const Outfit& a, const Outfit& b) { return a.paint == b.paint && a.trail == b.trail; }

/// Atlas sprites for each hull in each paint scheme, in Hull then paint order.
inline constexpr std::array<std::array<std::string_view, kPaints.size()>, kHulls.size()> kPaintSprites{{
    {"player_lance", "player_lance_p1", "player_lance_p2", "player_lance_p3"},
    {"player_aegis", "player_aegis_p1", "player_aegis_p2", "player_aegis_p3"},
    {"player_wisp", "player_wisp_p1", "player_wisp_p2", "player_wisp_p3"},
}};
static_assert([] {
    for (std::size_t h = 0; h < kPaintSprites.size(); ++h) {
        if (kPaintSprites[h][0] != hull_spec(static_cast<Hull>(h)).sprite) {
            return false;
        }
    }
    return true;
}(), "paint 0 is each hull's factory sprite");

/// Paint and trail indices clamped to the schemes there are, so a bad index never reads past them.
[[nodiscard]] constexpr std::size_t paint_index(int paint) {
    return static_cast<std::size_t>(std::clamp(paint, 0, static_cast<int>(kPaints.size()) - 1));
}
[[nodiscard]] constexpr std::size_t trail_index(int trail) {
    return static_cast<std::size_t>(std::clamp(trail, 0, static_cast<int>(kTrails.size()) - 1));
}

/// The atlas sprite for a hull in a paint scheme.
[[nodiscard]] constexpr std::string_view paint_sprite(Hull h, int paint) {
    return kPaintSprites[static_cast<std::size_t>(h)][paint_index(paint)];
}
[[nodiscard]] constexpr std::string_view trail_sprite(int trail) { return kTrailSprites[trail_index(trail)]; }
[[nodiscard]] constexpr std::string_view paint_name(int paint) { return kPaints[paint_index(paint)]; }
[[nodiscard]] constexpr std::string_view trail_name(int trail) { return kTrails[trail_index(trail)]; }

/// The most salvage the wallet holds: far beyond what upgrades cost, and it fits the screen.
inline constexpr std::int64_t kMaxSalvage = 999'999'999;

/// The hangar as PR 11 saved it (hangar.cfg): one wallet, and per hull a look and stat levels.
/// Read only to turn it into pilots (see migrate_profile in pilot.hpp).
struct Profile {
    std::int64_t salvage = 0;  // one wallet for all three hulls
    std::array<Outfit, 3> hulls{stock_outfit(Hull::Lance), stock_outfit(Hull::Aegis), stock_outfit(Hull::Wisp)};
    std::array<Upgrades, 3> levels{};

    [[nodiscard]] const Outfit& outfit(Hull h) const { return hulls[static_cast<std::size_t>(h)]; }
    Outfit& outfit(Hull h) { return hulls[static_cast<std::size_t>(h)]; }
    [[nodiscard]] const Upgrades& upgrades(Hull h) const { return levels[static_cast<std::size_t>(h)]; }
    Upgrades& upgrades(Hull h) { return levels[static_cast<std::size_t>(h)]; }
    bool operator==(const Profile&) const = default;
};

/// Adds (or with a negative `delta`, takes) salvage, keeping `wallet` within [0, kMaxSalvage].
void add_salvage(std::int64_t& wallet, std::int64_t delta);
/// Installs spare `index` in `slot` and keeps the part it replaces as a spare (a stock part is
/// simply taken out). False, and nothing changes, if there is no such spare or it doesn't fit.
bool install_spare(Outfit& outfit, std::vector<Part>& spares, int slot, std::size_t index);
/// Scraps spare `index` for its scrap value. False if there is no such spare.
bool scrap_spare(std::vector<Part>& spares, std::int64_t& wallet, std::size_t index);
/// How many spares of `rarity` are in cargo and the salvage dismantling them would pay.
[[nodiscard]] std::pair<int, std::int64_t> preview_dismantle_by_rarity(const std::vector<Part>& spares,
                                                                       Rarity rarity);
/// Dismantles every spare of `rarity`, banking the salvage into `wallet`. Returns how many
/// parts were dismantled (and stores the salvage paid in `gained` if given).
int dismantle_by_rarity(std::vector<Part>& spares, std::int64_t& wallet, Rarity rarity,
                        std::int64_t* gained = nullptr);
/// Puts `found` into `spares` while there is room (kMaxSpares); returns how many went in.
int stow_parts(std::vector<Part>& spares, const std::vector<Part>& found);

/// Reads a hangar.cfg. Unknown keys and bad lines are skipped and out-of-range values are
/// clamped, so a damaged or hand-edited file never stops the game.
[[nodiscard]] Profile parse_profile(std::string_view text);
/// Reads one outfit field (`paint`, `trail` or a part's `<slot>.<field>`) into `outfit`,
/// clamped. False if `field` is none of them.
bool read_outfit_field(Outfit& outfit, std::string_view field, std::string_view value);
/// The outfit as `<field>=<value>` lines.
[[nodiscard]] std::string format_outfit(const Outfit& outfit);

}  // namespace shooter
