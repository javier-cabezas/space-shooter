#include "game/parts.hpp"

#include <algorithm>
#include <format>
#include <optional>

#include "game/key_value.hpp"

namespace shooter {

namespace {

using enum PartStat;

/// The stats each kind can carry (the design doc's "main stats" and "can also roll" for the
/// stats the game has so far).
bool kind_carries(PartKind kind, PartStat stat) {
    switch (kind) {
        case PartKind::Core: return stat == Damage || stat == FireRate;
        case PartKind::Wings: return stat == Handling || stat == Speed;
        case PartKind::Engine: return stat == Speed || stat == Handling;
        case PartKind::Plating: return stat == HullPoints;
        case PartKind::Reactor: return stat == SpecialCharge || stat == Bombs;
        case PartKind::Shield: return stat == Shield || stat == ShieldRecharge;
        case PartKind::Module: return stat == PickupRange || stat == SalvageFind;
    }
    return false;
}

/// One line of parts found in flight or sold by traders: its name and what each mark carries.
struct Line {
    PartKind kind;
    std::string_view name;
    std::array<std::pair<PartStat, std::array<int, kMaxMark>>, 2> stats;
    std::string_view icon;  // its picture in the atlas
    std::string_view description;  // in the font's characters: no commas or apostrophes
};

constexpr std::array<Line, 8> kLines{{
    {PartKind::Core, "PLASMA CORE", {{{Damage, {10, 20, 30}}, {FireRate, {0, 5, 10}}}}, "part_plasma_core",
     "A SEALED PLASMA CHAMBER THAT FEEDS THE GUNS. EACH MARK HITS HARDER. FROM MK II IT FIRES FASTER TOO."},
    {PartKind::Wings, "SWEPT WINGS", {{{Handling, {15, 30, 45}}, {Speed, {0, 3, 6}}}}, "part_swept_wings",
     "SWEPT CONTROL SURFACES THAT BITE INTO A TURN. THE SHIP ANSWERS THE STICK SOONER. FROM MK II THEY ADD SOME TOP SPEED."},
    {PartKind::Engine, "ION ENGINE", {{{Speed, {6, 12, 18}}, {Handling, {0, 0, 10}}}}, "part_ion_engine",
     "A HIGH-THRUST ION DRIVE THAT RAISES TOP SPEED. THE MK III ALSO SHARPENS HANDLING."},
    {PartKind::Plating, "ALLOY PLATING", {{{HullPoints, {1, 2, 3}}, {HullPoints, {0, 0, 0}}}}, "part_alloy_plating",
     "LAYERED ARMOUR BOLTED OVER THE HULL. EACH MARK ADDS A HULL POINT."},
    {PartKind::Reactor, "FUSION REACTOR", {{{SpecialCharge, {15, 30, 45}}, {Bombs, {0, 0, 1}}}}, "part_fusion_reactor",
     "A COMPACT FUSION BOTTLE THAT FEEDS THE SPECIAL SO IT CHARGES FASTER. THE MK III ALSO CARRIES AN EXTRA BOMB."},
    {PartKind::Shield, "SHIELD EMITTER", {{{Shield, {1, 1, 2}}, {ShieldRecharge, {0, 25, 25}}}}, "part_shield_emitter",
     "PROJECTS A SHIELD LAYER THAT TAKES A HIT FOR THE HULL AND COMES BACK. FROM MK II IT RECHARGES FASTER. THE MK III HOLDS TWO LAYERS."},
    {PartKind::Module, "TRACTOR MODULE", {{{PickupRange, {40, 80, 120}}, {PickupRange, {0, 0, 0}}}}, "part_tractor_module",
     "A TRACTOR BEAM THAT DRAWS IN POWER-UPS AND PART CRATES FROM FURTHER AWAY. EACH MARK REACHES FURTHER."},
    {PartKind::Module, "SALVAGE SCANNER", {{{SalvageFind, {10, 20, 30}}, {SalvageFind, {0, 0, 0}}}}, "part_salvage_scanner",
     "SCANS EVERY WRECK FOR USABLE SALVAGE. KILLS AND BOSSES PAY MORE."},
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

/// The line a found or bought part comes from, by its name; the kind's first if none matches.
const Line* line_of(const Part& part) {
    if (part.level <= 0) {
        return nullptr;
    }
    const Line* first = nullptr;
    for (const Line& l : kLines) {
        if (l.kind != part.kind) {
            continue;
        }
        if (first == nullptr) {
            first = &l;
        }
        if (part.name.starts_with(l.name)) {
            return &l;
        }
    }
    return first;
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

Part stock_part(PartKind kind) {
    Part p;
    p.kind = kind;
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
    const int lines = part_lines(kind);
    const int pick = ((line % lines) + lines) % lines;
    mark = std::clamp(mark, 1, kMaxMark);
    int seen = 0;
    for (const Line& l : kLines) {
        if (l.kind != kind || seen++ != pick) {
            continue;
        }
        Part p;
        p.kind = kind;
        p.level = mark;
        p.name = std::format("{} {}", l.name, kMarks[static_cast<std::size_t>(mark - 1)]);
        for (const auto& [stat, values] : l.stats) {
            p.stat(stat) = std::max(p.stat(stat), values[static_cast<std::size_t>(mark - 1)]);
        }
        return p;
    }
    return stock_part(kind);
}

Part roll_part(Rng& rng, int wave, int min_mark) {
    const auto kind = static_cast<PartKind>(
        std::min(static_cast<int>(rng.unit() * static_cast<float>(kPartKinds)), kPartKinds - 1));
    const int lines = part_lines(kind);
    const int line = std::min(static_cast<int>(rng.unit() * static_cast<float>(lines)), lines - 1);
    // Mk II grows likelier from the first wave, Mk III from the seventh.
    const auto depth = static_cast<float>(std::max(wave, 1) - 1);
    const float mk3 = std::clamp((depth - 5.0f) * 0.04f, 0.0f, 0.3f);
    const float mk2 = std::clamp(0.15f + depth * 0.05f, 0.0f, 0.6f);
    const float roll = rng.unit();
    const int mark = roll < mk3 ? 3 : (roll < mk3 + mk2 ? 2 : 1);
    return standard_part(kind, line, std::max(mark, min_mark));
}

std::int64_t part_value(const Part& part) {
    return kMarkPrices[static_cast<std::size_t>(std::clamp(part.level, 0, kMaxMark))];
}

std::int64_t scrap_value(const Part& part) { return part_value(part) / 4; }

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
            part.level = static_cast<int>(std::clamp<std::int64_t>(*number, 0, kMaxMark));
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
