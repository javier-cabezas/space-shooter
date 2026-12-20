#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "game/player.hpp"

namespace shooter {

// The hangar: what each hull has been built up to, and how it looks. Kept between games.

/// How far each stat can be raised, per hull (as ratings: the frame decides how far it grows,
/// so a Lance can become very fast but never very tough). In Hull and Stat order.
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

// What a level does in play (speed is in Player::kSpeedPerUpgrade, armour is a hull point).
inline constexpr float kFirepowerPerUpgrade = 0.1f;  // primary weapon damage
inline constexpr float kSpecialPerUpgrade = 0.15f;   // how fast the special meter fills

/// Paint schemes, all in the locked art style. Paint 0 is the hull's factory finish.
inline constexpr std::array<std::string_view, 4> kPaints{"FACTORY", "GRAPHITE", "SAND", "IVORY"};
/// Engine trail colours and their flame sprites.
inline constexpr std::array<std::string_view, 4> kTrails{"AMBER", "BLUE", "GREEN", "VIOLET"};
inline constexpr std::array<std::string_view, kTrails.size()> kTrailSprites{"fx_flame", "fx_flame_blue", "fx_flame_green",
                                                               "fx_flame_violet"};

/// One hull as the player has built it.
struct Outfit {
    Upgrades upgrades;
    int paint = 0;
    int trail = 0;

    [[nodiscard]] int rating(Hull h, Stat s) const { return base_rating(h, s) + upgrades.level(s); }
    bool operator==(const Outfit&) const = default;
};

/// A hull as it leaves the factory: no upgrades, its own paint and engine colour.
[[nodiscard]] constexpr Outfit stock_outfit(Hull h) {
    Outfit o;
    o.trail = h == Hull::Wisp ? 1 : 0;  // the Wisp has always burned blue
    return o;
}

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

/// Everything the hangar keeps between games.
struct Profile {
    static constexpr int kVersion = 1;
    std::int64_t salvage = 0;  // one wallet for all three hulls
    std::array<Outfit, 3> hulls{stock_outfit(Hull::Lance), stock_outfit(Hull::Aegis), stock_outfit(Hull::Wisp)};

    [[nodiscard]] const Outfit& outfit(Hull h) const { return hulls[static_cast<std::size_t>(h)]; }
    Outfit& outfit(Hull h) { return hulls[static_cast<std::size_t>(h)]; }
    bool operator==(const Profile&) const = default;
};

/// Adds (or with a negative `delta`, takes) salvage, kept within [0, kMaxSalvage].
void add_salvage(Profile& profile, std::int64_t delta);
/// Buys the next level of `stat` for `hull` if it is below the cap and affordable.
bool buy_upgrade(Profile& profile, Hull hull, Stat stat);
/// Sells the top level of `stat` back for what it cost, so a hull can be rebuilt freely.
bool refund_upgrade(Profile& profile, Hull hull, Stat stat);
/// Salvage spent on a hull's upgrades so far.
[[nodiscard]] std::int64_t invested(const Outfit& outfit);

/// Reads `key=value` lines like the settings file. Unknown keys and bad lines are skipped and
/// out-of-range values are clamped, so a damaged or hand-edited file never stops the game.
[[nodiscard]] Profile parse_profile(std::string_view text);
[[nodiscard]] std::string format_profile(const Profile& profile);

[[nodiscard]] std::string_view stat_name(Stat s);

}  // namespace shooter
