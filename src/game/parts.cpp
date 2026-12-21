#include "game/parts.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <utility>

#include "game/key_value.hpp"

namespace shooter {

namespace {

using enum PartStat;

/// The stats each kind can carry (main stats plus affix stats from docs/design/RPG.md).
/// Every kind carries 5 distinct stats so a Prototype can always roll 3 to 5 unique affixes.
bool kind_carries(PartKind kind, PartStat stat) {
    switch (kind) {
        case PartKind::Core:
            return stat == Damage || stat == FireRate || stat == CritChance || stat == CritDamage ||
                   stat == SpecialCharge;
        case PartKind::Wings:
            return stat == Handling || stat == Speed || stat == GrazeRadius || stat == Dodge || stat == PickupRange;
        case PartKind::Engine:
            return stat == Speed || stat == Handling || stat == Dodge || stat == SpecialCharge || stat == PickupRange;
        case PartKind::Plating:
            return stat == HullPoints || stat == DamageReduction || stat == ShieldRecharge || stat == Handling ||
                   stat == SalvageFind;
        case PartKind::Reactor:
            return stat == SpecialCharge || stat == Bombs || stat == Damage || stat == FireRate || stat == ItemFind;
        case PartKind::Shield:
            return stat == Shield || stat == ShieldRecharge || stat == HullPoints || stat == DamageReduction ||
                   stat == PickupRange;
        case PartKind::Module:
            return stat == PickupRange || stat == SalvageFind || stat == ItemFind || stat == SpecialCharge ||
                   stat == Speed;
    }
    return false;
}

/// One line of parts found in flight or sold by traders: its saved key, name and mark stats.
struct Line {
    PartKind kind;
    std::string_view key;
    std::string_view name;
    std::array<std::pair<PartStat, std::array<int, kMaxMark>>, 2> stats;
    std::string_view icon;         // its picture in the atlas
    std::string_view description;  // in the font's characters: no commas or apostrophes
};

constexpr std::array<Line, 8> kLines{{
    {PartKind::Core, "plasma_core", "PLASMA CORE", {{{Damage, {10, 20, 30}}, {FireRate, {0, 5, 10}}}},
     "part_plasma_core",
     "A SEALED PLASMA CHAMBER THAT FEEDS THE GUNS. EACH MARK HITS HARDER. FROM MK II IT FIRES FASTER TOO."},
    {PartKind::Wings, "swept_wings", "SWEPT WINGS", {{{Handling, {15, 30, 45}}, {Speed, {0, 3, 6}}}},
     "part_swept_wings",
     "SWEPT CONTROL SURFACES THAT BITE INTO A TURN. THE SHIP ANSWERS THE STICK SOONER. FROM MK II THEY ADD SOME TOP SPEED."},
    {PartKind::Engine, "ion_engine", "ION ENGINE", {{{Speed, {6, 12, 18}}, {Handling, {0, 0, 10}}}}, "part_ion_engine",
     "A HIGH-THRUST ION DRIVE THAT RAISES TOP SPEED. THE MK III ALSO SHARPENS HANDLING."},
    {PartKind::Plating, "alloy_plating", "ALLOY PLATING", {{{HullPoints, {1, 2, 3}}, {HullPoints, {0, 0, 0}}}},
     "part_alloy_plating", "LAYERED ARMOUR BOLTED OVER THE HULL. EACH MARK ADDS A HULL POINT."},
    {PartKind::Reactor, "fusion_reactor", "FUSION REACTOR", {{{SpecialCharge, {15, 30, 45}}, {Bombs, {0, 0, 1}}}},
     "part_fusion_reactor",
     "A COMPACT FUSION BOTTLE THAT FEEDS THE SPECIAL SO IT CHARGES FASTER. THE MK III ALSO CARRIES AN EXTRA BOMB."},
    {PartKind::Shield, "shield_emitter", "SHIELD EMITTER", {{{Shield, {1, 1, 2}}, {ShieldRecharge, {0, 25, 25}}}},
     "part_shield_emitter",
     "PROJECTS A SHIELD LAYER THAT TAKES A HIT FOR THE HULL AND COMES BACK. FROM MK II IT RECHARGES FASTER. THE MK III HOLDS TWO LAYERS."},
    {PartKind::Module, "tractor_module", "TRACTOR MODULE", {{{PickupRange, {40, 80, 120}}, {PickupRange, {0, 0, 0}}}},
     "part_tractor_module",
     "A TRACTOR BEAM THAT DRAWS IN POWER-UPS AND PART CRATES FROM FURTHER AWAY. EACH MARK REACHES FURTHER."},
    {PartKind::Module, "salvage_scanner", "SALVAGE SCANNER", {{{SalvageFind, {10, 20, 30}}, {SalvageFind, {0, 0, 0}}}},
     "part_salvage_scanner", "SCANS EVERY WRECK FOR USABLE SALVAGE. KILLS AND BOSSES PAY MORE."},
}};

/// The stock part of each kind: its picture and what it is.
constexpr std::array<std::string_view, kPartKinds> kStockIcons{"part_stock_core",    "part_stock_wings",
                                                               "part_stock_engine",  "part_stock_plating",
                                                               "part_stock_reactor", "part_stock_shield",
                                                               "part_stock_module"};
constexpr std::array<std::string_view, kPartKinds> kStockDescriptions{
    "THE FACTORY WEAPON CORE. IT ADDS NOTHING.",
    "THE FACTORY WINGS. THEY ADD NOTHING.",
    "THE FACTORY ENGINE. IT ADDS NOTHING.",
    "THE FACTORY HULL PLATES. THEY ADD NOTHING.",
    "THE FACTORY REACTOR. IT ADDS NOTHING.",
    "NO SHIELD EMITTER IS FITTED. FIND OR BUY ONE TO FLY WITH A SHIELD.",
    "AN EMPTY MODULE BAY. A TRACTOR MODULE OR SALVAGE SCANNER FITS HERE.",
};

/// One affix in the prefix/suffix pool: a label, the stat it boosts, and its bonus across
/// 4 item-level tiers (lv 1..5, 6..12, 13..20, 21..30).
struct Affix {
    std::string_view label;
    PartStat stat;
    std::array<int, 4> tiers;
};

constexpr std::array<Affix, 9> kPrefixes{{
    {"CHARGED", Damage, {6, 12, 18, 26}},
    {"OVERCLOCKED", FireRate, {4, 8, 12, 16}},
    {"RAZOR", CritChance, {6, 10, 15, 22}},
    {"NIMBLE", Handling, {8, 15, 22, 30}},
    {"SURGE", Speed, {3, 6, 9, 12}},
    {"REINFORCED", HullPoints, {1, 1, 2, 2}},
    {"HARDENED", DamageReduction, {6, 10, 15, 20}},
    {"FLUX", SpecialCharge, {8, 15, 22, 30}},
    {"PHASED", ShieldRecharge, {10, 18, 25, 35}},
}};

constexpr std::array<Affix, 9> kSuffixes{{
    {"OF PRECISION", CritDamage, {15, 30, 45, 65}},
    {"OF THE COMET", Speed, {3, 6, 9, 12}},
    {"OF EVASION", Dodge, {4, 7, 11, 15}},
    {"OF THE EDGE", GrazeRadius, {4, 8, 12, 16}},
    {"OF ORDNANCE", Bombs, {1, 1, 1, 2}},
    {"OF AEGIS", Shield, {1, 1, 1, 1}},
    {"OF REACH", PickupRange, {15, 25, 40, 55}},
    {"OF SALVAGE", SalvageFind, {8, 14, 22, 30}},
    {"OF FORTUNE", ItemFind, {10, 18, 28, 40}},
}};

constexpr std::array<std::string_view, 6> kScrapPrefixes{"DENTED", "WORN", "CRACKED", "SCORCHED", "RUSTED", "BENT"};

constexpr std::array<std::string_view, 16> kProtoFirst{
    "EMBER", "COBALT", "SOLAR", "IRON", "VOID",   "APEX",   "NOVA",   "ASTRAL",
    "PULSE", "VORTEX", "ION",   "STAR", "CYNDER", "PRISM",  "VECTOR", "ZENITH",
};
constexpr std::array<std::string_view, 16> kProtoSecond{
    "LATTICE", "VANGUARD", "TEMPEST", "SPIRE", "MATRIX", "HALO",   "EDGE",   "CORE",
    "AEGIS",   "BEACON",   "PINION",  "COIL",  "MANTLE", "VECTOR", "CREST",  "DRIVE",
};

const Line* line_by_key(PartKind kind, std::string_view key) {
    if (key.empty()) {
        return nullptr;
    }
    const std::string lower = lower_ascii(key);
    for (const Line& l : kLines) {
        if (l.kind == kind && l.key == lower) {
            return &l;
        }
    }
    return nullptr;
}

/// The line a found or bought part comes from: its saved key first, then its name (for v2
/// saves before line keys existed), else the kind's first line.
const Line* line_of(const Part& part) {
    if (part.level <= 0) {
        return nullptr;
    }
    if (const Line* by_key = line_by_key(part.kind, part.line)) {
        return by_key;
    }
    const Line* first = nullptr;
    for (const Line& l : kLines) {
        if (l.kind != part.kind) {
            continue;
        }
        if (first == nullptr) {
            first = &l;
        }
        if (part.name.find(l.name) != std::string::npos) {
            return &l;
        }
    }
    return first;
}

const Line* line_by_index(PartKind kind, int line) {
    const int lines = part_lines(kind);
    const int pick = ((line % lines) + lines) % lines;
    int seen = 0;
    for (const Line& l : kLines) {
        if (l.kind == kind && seen++ == pick) {
            return &l;
        }
    }
    return nullptr;
}

int affix_tier(int item_level) {
    if (item_level >= 21) {
        return 3;
    }
    if (item_level >= 13) {
        return 2;
    }
    if (item_level >= 6) {
        return 1;
    }
    return 0;
}

int pick_index(Rng& rng, std::size_t n) {
    return std::min(static_cast<int>(rng.unit() * static_cast<float>(n)), static_cast<int>(n) - 1);
}

std::int64_t base_level_price(int item_level) {
    const int lv = std::clamp(item_level, 1, kMaxItemLevel);
    if (lv <= 6) {
        return 80 + static_cast<std::int64_t>(lv - 1) * 24;  // lv 1 -> 80, lv 6 -> 200
    }
    if (lv <= 13) {
        return 200 + static_cast<std::int64_t>(lv - 6) * 35 + (lv == 13 ? 5 : 0);  // lv 13 -> 450
    }
    return 450 + static_cast<std::int64_t>(lv - 13) * 35;  // lv 30 -> 1045
}

constexpr std::array<std::string_view, kMaxMark> kMarks{"MK I", "MK II", "MK III"};

constexpr std::array<std::string_view, kPartSlots> kSlotKeys{"core",    "wings",  "engine",  "plating",
                                                             "reactor", "shield", "module1", "module2"};
constexpr std::array<std::string_view, kPartSlots> kSlotLabels{"CORE",    "WINGS",  "ENGINE", "PLATING",
                                                               "REACTOR", "SHIELD", "MODULE", "MODULE"};
constexpr std::array<std::string_view, kPartKinds> kStockNames{"STOCK CORE",    "STOCK WINGS",   "STOCK ENGINE",
                                                               "STOCK PLATING", "STOCK REACTOR", "NO EMITTER",
                                                               "EMPTY BAY"};
constexpr std::array<std::string_view, kRarities> kRarityKeys{"scrap", "standard", "tuned", "prototype", "fleet_set",
                                                              "relic"};
constexpr std::array<std::string_view, kRarities> kRarityLabels{"SCRAP",     "STANDARD",  "TUNED",
                                                                "PROTOTYPE", "FLEET SET", "RELIC"};
constexpr std::array<std::array<std::uint8_t, 3>, kRarities> kRarityRgb{{
    {155, 160, 170},  // Scrap (grey)
    {235, 232, 224},  // Standard (white)
    {90, 185, 255},   // Tuned (blue)
    {255, 210, 75},   // Prototype (yellow)
    {90, 230, 130},   // Fleet set (green)
    {255, 145, 55},   // Relic (orange)
}};

/// The characters the bitmap font draws, for part names.
constexpr std::string_view kPartNameChars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -:.";

constexpr std::array<std::string_view, kPartKinds> kKindKeys{"core",    "wings",  "engine", "plating",
                                                             "reactor", "shield", "module"};

std::optional<int> slot_of(std::string_view key) {
    for (std::size_t i = 0; i < kSlotKeys.size(); ++i) {
        if (kSlotKeys[i] == key) {
            return static_cast<int>(i);
        }
    }
    return std::nullopt;
}

/// Applies one affix bonus to `part`, clamped to the stat's cap.
void add_stat(Part& part, PartStat stat, int bonus) {
    if (!carries(part.kind, stat) || bonus <= 0) {
        return;
    }
    int& cur = part.stat(stat);
    cur = std::min(cur + bonus, stat_spec(stat).max);
}

/// Collects all affixes from `pool` valid for `kind` whose stat is not yet in `used`.
template <std::size_t N>
std::vector<const Affix*> candidate_affixes(const std::array<Affix, N>& pool, PartKind kind,
                                            const std::array<bool, kPartStatCount>& used) {
    std::vector<const Affix*> out;
    for (const Affix& a : pool) {
        if (carries(kind, a.stat) && !used[static_cast<std::size_t>(a.stat)]) {
            out.push_back(&a);
        }
    }
    return out;
}

}  // namespace

bool carries(PartKind kind, PartStat stat) { return kind_carries(kind, stat); }

std::vector<PartStat> kind_stats(PartKind kind) {
    std::vector<PartStat> out;
    for (const auto& spec : kPartStats) {
        if (carries(kind, spec.stat)) {
            out.push_back(spec.stat);
        }
    }
    return out;
}

std::string_view rarity_key(Rarity r) { return kRarityKeys[static_cast<std::size_t>(r)]; }
std::string_view rarity_label(Rarity r) { return kRarityLabels[static_cast<std::size_t>(r)]; }
std::array<std::uint8_t, 3> rarity_rgb(Rarity r) { return kRarityRgb[static_cast<std::size_t>(r)]; }

Part stock_part(PartKind kind) {
    Part p;
    p.kind = kind;
    p.rarity = Rarity::Standard;
    p.name = std::string(kStockNames[static_cast<std::size_t>(kind)]);
    return p;
}

Parts stock_parts() {
    Parts parts;
    for (int i = 0; i < kPartSlots; ++i) {
        parts.at(i) = stock_part(slot_kind(i));
    }
    return parts;
}

std::string_view part_icon(const Part& part) {
    const Line* l = line_of(part);
    return l != nullptr ? l->icon : kStockIcons[static_cast<std::size_t>(part.kind)];
}

std::string_view part_description(const Part& part) {
    const Line* l = line_of(part);
    return l != nullptr ? l->description : kStockDescriptions[static_cast<std::size_t>(part.kind)];
}

std::string_view part_line_key(const Part& part) {
    const Line* l = line_of(part);
    return l != nullptr ? l->key : std::string_view{};
}

std::vector<std::string_view> part_icons() {
    std::vector<std::string_view> out(kStockIcons.begin(), kStockIcons.end());
    for (const Line& l : kLines) {
        out.push_back(l.icon);
    }
    return out;
}

int part_lines(PartKind kind) {
    return static_cast<int>(std::ranges::count_if(kLines, [&](const Line& l) { return l.kind == kind; }));
}

Part standard_part(PartKind kind, int line, int mark) {
    mark = std::clamp(mark, 1, kMaxMark);
    const Line* l = line_by_index(kind, line);
    if (l == nullptr) {
        return stock_part(kind);
    }
    Part p;
    p.kind = kind;
    p.rarity = Rarity::Standard;
    p.level = kMarkLevels[static_cast<std::size_t>(mark)];
    p.line = std::string(l->key);
    p.name = std::format("{} {}", l->name, kMarks[static_cast<std::size_t>(mark - 1)]);
    for (const auto& [stat, values] : l->stats) {
        p.stat(stat) = std::max(p.stat(stat), values[static_cast<std::size_t>(mark - 1)]);
    }
    return p;
}

Part roll_part_with_rarity(Rng& rng, PartKind kind, int line, int item_level, Rarity rarity) {
    item_level = std::clamp(item_level, 1, kMaxItemLevel);
    const int mark = part_mark(item_level);
    const Line* l = line_by_index(kind, line);
    if (l == nullptr) {
        return stock_part(kind);
    }
    // Clamp Step 6 rarities down to Prototype until relics and sets are built.
    if (rarity == Rarity::FleetSet || rarity == Rarity::Relic) {
        rarity = Rarity::Prototype;
    }

    Part p = standard_part(kind, line, mark);
    p.level = item_level;
    p.rarity = rarity;

    if (rarity == Rarity::Scrap) {
        // Lower base stats (~70% for percentages/units, -1 down to min 1 for small integers).
        for (const PartStat stat : kind_stats(kind)) {
            int& v = p.stat(stat);
            if (v <= 0) {
                continue;
            }
            if (stat_spec(stat).percent || v >= 10) {
                v = std::max(1, static_cast<int>(std::lround(static_cast<float>(v) * 0.7f)));
            } else {
                v = std::max(1, v - 1);
            }
        }
        const std::string_view prefix = kScrapPrefixes[static_cast<std::size_t>(pick_index(rng, kScrapPrefixes.size()))];
        p.name = clean_part_name(std::format("{} {}", prefix, l->name));
        return p;
    }

    if (rarity == Rarity::Standard) {
        return p;
    }

    const int tier = affix_tier(item_level);
    std::array<bool, kPartStatCount> used{};
    if (rarity == Rarity::Tuned) {
        // 1 to 2 affixes: prefix only, suffix only, or prefix + suffix.
        const auto prefixes = candidate_affixes(kPrefixes, kind, used);
        const auto suffixes = candidate_affixes(kSuffixes, kind, used);
        const float mode = rng.unit();
        const bool want_pre = !prefixes.empty() && (mode < 0.75f || suffixes.empty());
        const bool want_suf = !suffixes.empty() && (mode >= 0.35f || !want_pre);

        const Affix* pre = nullptr;
        const Affix* suf = nullptr;
        if (want_pre) {
            pre = prefixes[static_cast<std::size_t>(pick_index(rng, prefixes.size()))];
            used[static_cast<std::size_t>(pre->stat)] = true;
            add_stat(p, pre->stat, pre->tiers[static_cast<std::size_t>(tier)]);
        }
        if (want_suf) {
            const auto suf_pool = candidate_affixes(kSuffixes, kind, used);
            if (!suf_pool.empty()) {
                suf = suf_pool[static_cast<std::size_t>(pick_index(rng, suf_pool.size()))];
                used[static_cast<std::size_t>(suf->stat)] = true;
                add_stat(p, suf->stat, suf->tiers[static_cast<std::size_t>(tier)]);
            }
        }
        std::string full;
        if (pre != nullptr) {
            full += pre->label;
            full += ' ';
        }
        full += l->name;
        if (suf != nullptr) {
            full += ' ';
            full += suf->label;
        }
        p.name = clean_part_name(full);
        return p;
    }

    // Prototype: 3 to 5 distinct affixes drawn across prefix and suffix pools, with a two-word name.
    const int wanted = 3 + pick_index(rng, 3);  // 3, 4 or 5
    std::vector<const Affix*> combined;
    for (const Affix& a : kPrefixes) {
        if (carries(kind, a.stat)) {
            combined.push_back(&a);
        }
    }
    for (const Affix& a : kSuffixes) {
        if (carries(kind, a.stat)) {
            combined.push_back(&a);
        }
    }
    int added = 0;
    while (added < wanted) {
        std::vector<const Affix*> avail;
        for (const Affix* a : combined) {
            if (!used[static_cast<std::size_t>(a->stat)]) {
                avail.push_back(a);
            }
        }
        if (avail.empty()) {
            break;
        }
        const Affix* pick = avail[static_cast<std::size_t>(pick_index(rng, avail.size()))];
        used[static_cast<std::size_t>(pick->stat)] = true;
        const int base_bonus = pick->tiers[static_cast<std::size_t>(tier)];
        const int boosted = stat_spec(pick->stat).percent
                                ? static_cast<int>(std::lround(static_cast<float>(base_bonus) * 1.15f))
                                : base_bonus;
        add_stat(p, pick->stat, std::max(base_bonus, boosted));
        ++added;
    }
    const std::string_view first = kProtoFirst[static_cast<std::size_t>(pick_index(rng, kProtoFirst.size()))];
    const std::string_view second = kProtoSecond[static_cast<std::size_t>(pick_index(rng, kProtoSecond.size()))];
    p.name = clean_part_name(std::format("{} {}", first, second));
    return p;
}

Part roll_part(Rng& rng, int wave, int min_level, Rarity min_rarity, int item_find) {
    const auto kind = static_cast<PartKind>(pick_index(rng, static_cast<std::size_t>(kPartKinds)));
    const int line = pick_index(rng, static_cast<std::size_t>(part_lines(kind)));
    // Item level tracks wave depth with +/-1 jitter, clamped to [min_level, kMaxItemLevel].
    const int jitter = pick_index(rng, 3) - 1;  // -1, 0, +1
    const int level = std::clamp(std::max(wave, 1) + jitter, std::clamp(min_level, 1, kMaxItemLevel), kMaxItemLevel);

    // Rarity weights rise with wave depth and item find (%).
    const float depth = static_cast<float>(std::max(wave, 1) - 1);
    const float mf = 1.0f + static_cast<float>(std::clamp(item_find, 0, 100)) / 100.0f;
    const float w_proto = std::clamp((0.05f + depth * 0.008f) * mf, 0.05f, 0.28f);
    const float w_tuned = std::clamp((0.23f + depth * 0.012f) * mf, 0.23f, 0.48f);
    const float w_scrap = std::clamp(0.22f - depth * 0.008f, 0.06f, 0.22f);
    const float roll = rng.unit();
    Rarity rarity = Rarity::Standard;
    if (roll < w_proto) {
        rarity = Rarity::Prototype;
    } else if (roll < w_proto + w_tuned) {
        rarity = Rarity::Tuned;
    } else if (roll >= 1.0f - w_scrap) {
        rarity = Rarity::Scrap;
    }
    if (static_cast<int>(rarity) < static_cast<int>(min_rarity)) {
        rarity = min_rarity;
    }
    return roll_part_with_rarity(rng, kind, line, level, rarity);
}

std::int64_t part_value(const Part& part) {
    if (part.level <= 0) {
        return 0;
    }
    const std::int64_t base = base_level_price(part.level);
    switch (part.rarity) {
        case Rarity::Scrap: return base / 2;
        case Rarity::Standard: return base;
        case Rarity::Tuned: return (base * 7) / 4;
        case Rarity::Prototype: return base * 3;
        case Rarity::FleetSet: return base * 4;
        case Rarity::Relic: return base * 5;
    }
    return base;
}

std::int64_t scrap_value(const Part& part) {
    if (part.level <= 0) {
        return 0;
    }
    const std::int64_t val = part_value(part);
    switch (part.rarity) {
        case Rarity::Scrap: return std::max<std::int64_t>(val / 5, 10);
        case Rarity::Standard: return val / 4;
        case Rarity::Tuned: return (val * 35) / 100;
        case Rarity::Prototype: return val / 2;
        case Rarity::FleetSet: return (val * 55) / 100;
        case Rarity::Relic: return (val * 60) / 100;
    }
    return val / 4;
}

ShipStats ship_stats(const Parts& parts) {
    ShipStats s;
    for (const Part& part : parts.slots) {
        for (const auto& spec : kPartStats) {
            if (carries(part.kind, spec.stat)) {
                int& total = s.bonus[static_cast<std::size_t>(spec.stat)];
                total = std::min(total + std::clamp(part.stat(spec.stat), 0, spec.max), spec.max);
            }
        }
    }
    return s;
}

float shield_recharge_seconds(const ShipStats& stats) {
    return kShieldRechargeSeconds / stats.scale(PartStat::ShieldRecharge);
}

std::string_view slot_key(int slot) { return kSlotKeys[static_cast<std::size_t>(std::clamp(slot, 0, kPartSlots - 1))]; }
std::string_view slot_label(int slot) {
    return kSlotLabels[static_cast<std::size_t>(std::clamp(slot, 0, kPartSlots - 1))];
}

std::string clean_part_name(std::string_view raw) {
    std::string out;
    for (char c : raw) {
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
        if (kPartNameChars.find(c) == std::string_view::npos || (c == ' ' && (out.empty() || out.back() == ' '))) {
            continue;
        }
        out += c;
    }
    if (out.size() > kMaxPartName) {
        out.resize(kMaxPartName);
    }
    while (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    return out;
}

std::string_view kind_key(PartKind kind) { return kKindKeys[static_cast<std::size_t>(kind)]; }

bool read_part_value(Part& part, std::string_view field, std::string_view value) {
    if (field == "kind") {
        const std::string lower = lower_ascii(value);
        for (std::size_t k = 0; k < kKindKeys.size(); ++k) {
            if (kKindKeys[k] == lower) {
                part.kind = static_cast<PartKind>(k);
                return true;
            }
        }
        return false;  // an unknown kind: the part stays as it was
    }
    if (field == "line") {
        part.line = lower_ascii(value);
        return true;
    }
    if (field == "name") {
        if (std::string name = clean_part_name(value); !name.empty()) {
            part.name = std::move(name);
        }
        return true;
    }
    if (field == "rarity") {
        const std::string lower = lower_ascii(value);
        for (std::size_t r = 0; r < kRarityKeys.size(); ++r) {
            if (kRarityKeys[r] == lower) {
                part.rarity = static_cast<Rarity>(r);
            }
        }
        return true;
    }
    const auto number = read_number(value);
    if (field == "level") {
        if (number) {
            part.level = static_cast<int>(std::clamp<std::int64_t>(*number, 0, kMaxItemLevel));
        }
        return true;
    }
    for (const auto& spec : kPartStats) {
        if (field == spec.key) {
            if (number) {
                part.stat(spec.stat) = static_cast<int>(std::clamp<std::int64_t>(*number, 0, spec.max));
            }
            return true;
        }
    }
    return false;
}

void fit_stats(Part& part) {
    for (const auto& spec : kPartStats) {
        if (!carries(part.kind, spec.stat)) {
            part.stat(spec.stat) = 0;
        }
    }
    if (part.level <= 0) {
        part.line.clear();
    } else if (const Line* l = line_of(part)) {
        part.line = std::string(l->key);
    } else {
        part.line.clear();
    }
}

bool read_part_field(Parts& parts, std::string_view key, std::string_view value) {
    const auto dot = key.find('.');
    if (dot == std::string_view::npos) {
        return false;
    }
    const auto slot = slot_of(key.substr(0, dot));
    const std::string_view field = key.substr(dot + 1);
    if (!slot || field == "kind") {
        return false;  // a slot's kind is the slot's
    }
    Part& part = parts.at(*slot);
    if (!read_part_value(part, field, value)) {
        return false;
    }
    fit_stats(part);
    return true;
}

std::string format_part(const Part& p, std::string_view key, bool with_kind) {
    std::string out;
    if (with_kind) {
        out += std::format("{}.kind={}\n", key, kind_key(p.kind));
    }
    if (const std::string_view lk = part_line_key(p); !lk.empty()) {
        out += std::format("{}.line={}\n", key, lk);
    }
    out += std::format("{}.name={}\n{}.rarity={}\n{}.level={}\n", key, p.name, key, rarity_key(p.rarity), key, p.level);
    for (const auto& spec : kPartStats) {
        if (carries(p.kind, spec.stat) && p.stat(spec.stat) != 0) {
            out += std::format("{}.{}={}\n", key, spec.key, p.stat(spec.stat));
        }
    }
    return out;
}

std::string format_parts(const Parts& parts) {
    std::string out;
    for (int i = 0; i < kPartSlots; ++i) {
        out += format_part(parts.at(i), slot_key(i), false);
    }
    return out;
}

}  // namespace shooter
