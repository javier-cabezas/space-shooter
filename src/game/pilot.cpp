#include "game/pilot.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "game/key_value.hpp"
#include "game/mission.hpp"
#include "game/story.hpp"

namespace shooter {

namespace {

constexpr std::array<std::string_view, 24> kCallsigns{
    "NOVA",   "RAVEN", "ORBIT", "EMBER",  "VECTOR", "HALO",   "COMET", "DRIFT",
    "PULSAR", "ASH",   "ZENITH", "QUASAR", "FLINT", "VESPER", "ION",   "KESTREL",
    "NADIR",  "SOLACE", "TALON", "WREN",   "ECHO",  "CINDER", "LYRA",  "SABLE",
};

bool name_char(char c) { return kNameChars.find(c) != std::string_view::npos; }

/// "spare<N>.<field>" (N from 1): the spare's index and the field.
std::optional<std::pair<std::size_t, std::string_view>> spare_field(std::string_view key) {
    constexpr std::string_view kPrefix = "spare";
    const auto dot = key.find('.');
    if (!key.starts_with(kPrefix) || dot == std::string_view::npos) {
        return std::nullopt;
    }
    const auto n = read_number(key.substr(kPrefix.size(), dot - kPrefix.size()));
    if (!n || *n < 1 || *n > kMaxSpares) {
        return std::nullopt;
    }
    return std::pair{static_cast<std::size_t>(*n - 1), key.substr(dot + 1)};
}

/// Reads the "mission.<id>.<field>" lines, in any order. Only a win makes a record, so the wins are
/// read first and lines for missions without one never take up room. A mission renamed since can be
/// there under both names, and then the two records are one.
MissionLog read_missions(const std::vector<std::pair<std::string, std::string>>& fields, std::int64_t version) {
    MissionLog log;
    std::size_t unknown = 0;
    const auto each = [&](auto&& use) {
        for (const auto& [field, value] : fields) {
            constexpr std::string_view kPrefix = "mission.";
            if (!field.starts_with(kPrefix)) {
                continue;
            }
            const std::string_view key = std::string_view(field).substr(kPrefix.size());
            const auto dot = key.find('.');
            const auto number = read_number(value);
            if (dot != std::string_view::npos && number && valid_mission_id(key.substr(0, dot))) {
                const std::string_view id = key.substr(0, dot);
                use(id, key.substr(dot + 1), *number, std::ranges::find(log, id, &MissionRecord::id));
            }
        }
    };
    each([&](std::string_view id, std::string_view what, std::int64_t number, MissionLog::iterator it) {
        if (what != "wins" || number <= 0) {
            return;
        }
        const int wins = static_cast<int>(std::min(number, std::int64_t{kMaxWins}));
        if (it != log.end()) {
            it->wins = wins;
        } else if (find_mission(current_mission_id(id)) != nullptr || unknown++ < kMaxRecords) {
            // A known mission always gets in, and one with no time gets the slowest.
            log.push_back({std::string(id), wins, 0, kMaxBestSeconds});
        }
    });
    each([&](std::string_view, std::string_view what, std::int64_t number, MissionLog::iterator it) {
        if (it == log.end()) {
            return;
        }
        if (what == "score") {
            it->best_score = std::min(static_cast<std::uint64_t>(std::max(number, std::int64_t{0})), kMaxBestScore);
        } else if (what == "seconds") {
            // 0 is no win from the start yet, which is written from version 8 on; before, it was damage.
            const std::int64_t least = version >= 8 ? 0 : 1;
            it->best_seconds = static_cast<int>(std::clamp(number, least, std::int64_t{kMaxBestSeconds}));
        } else if (what == "bonus") {
            it->bonus = number > 0;
        }
    });
    MissionLog merged;
    for (MissionRecord& r : log) {
        r.id = std::string(current_mission_id(r.id));
        const auto it = std::ranges::find(merged, r.id, &MissionRecord::id);
        if (it == merged.end()) {
            merged.push_back(std::move(r));
            continue;
        }
        it->wins = std::min(it->wins + r.wins, kMaxWins);
        it->best_score = std::max(it->best_score, r.best_score);
        it->best_seconds = it->best_seconds == 0 || r.best_seconds == 0 ? std::max(it->best_seconds, r.best_seconds)
                                                                        : std::min(it->best_seconds, r.best_seconds);
        it->bonus = it->bonus || r.bonus;
    }
    for (MissionRecord& r : merged) {
        r.best_score = r.best_seconds == 0 ? 0 : r.best_score;  // they come from the same wins
    }
    trim_log(merged);
    return merged;
}

/// How a pilot file spells the challenge.
constexpr std::string_view kSuperEasy = "super_easy";
constexpr std::string_view kNormal = "normal";

/// A frame's name (lance) or a class's (striker), any case.
std::optional<Hull> read_class(std::string_view text) {
    if (const auto hull = parse_hull(text)) {
        return hull;
    }
    const std::string lower = lower_ascii(text);
    for (const auto& spec : kHulls) {
        if (lower == lower_ascii(class_name(spec.hull))) {
            return spec.hull;
        }
    }
    return std::nullopt;
}

}  // namespace

std::string_view class_name(Hull hull) {
    switch (hull) {
        case Hull::Lance: return "STRIKER";
        case Hull::Aegis: return "VANGUARD";
        case Hull::Wisp: return "PHANTOM";
    }
    return "";
}

Pilot new_pilot(Hull hull, std::string_view name) {
    Pilot p;
    p.name = clean_name(name);
    p.hull = hull;
    p.outfit = stock_outfit(hull);
    return p;
}

std::string clean_name(std::string_view raw) {
    std::string out;
    for (char c : raw) {
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
        if (!name_char(c) || (c == ' ' && (out.empty() || out.back() == ' '))) {
            continue;
        }
        out += c;
    }
    if (out.size() > kMaxNameLength) {
        out.resize(kMaxNameLength);
    }
    while (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    return out;
}

std::string_view suggested_name(std::uint64_t n) { return kCallsigns[n % kCallsigns.size()]; }

std::optional<Pilot> parse_pilot(std::string_view text) {
    std::optional<Hull> hull;
    Challenge challenge = Challenge::Normal;  // also for older files, which have none
    std::string name;
    std::optional<std::int64_t> salvage;
    std::optional<std::int64_t> xp;
    std::int64_t bounty = 0;
    std::vector<std::pair<std::string, std::string>> fields;
    bool known_version = true;
    std::int64_t version = 1;  // a file with no version line is taken as the first
    for_each_key_value(text, [&](std::string_view key, std::string_view value) {
        if (key == "version") {
            // A pilot from a newer game (or a damaged number) is never read, so it is never
            // saved over: the slot is locked instead.
            const auto v = read_number(value);
            known_version = v && *v >= 1 && *v <= Pilot::kVersion;
            version = v.value_or(0);
        } else if (key == "class") {
            hull = read_class(value);
        } else if (key == "name") {
            name = clean_name(value);
        } else if (key == "challenge") {
            challenge = lower_ascii(value) == kSuperEasy ? Challenge::SuperEasy : Challenge::Normal;
        } else if (key == "salvage") {
            if (const auto v = read_number(value)) {
                salvage = std::clamp(*v, std::int64_t{0}, kMaxSalvage);
            }
        } else if (key == "xp") {
            if (const auto v = read_number(value)) {
                xp = std::clamp(*v, std::int64_t{0}, kMaxPilotXp);
            }
        } else if (key == "owed") {  // its name in the first saves that had it
            if (const auto v = read_number(value)) {
                bounty = std::clamp(*v, std::int64_t{0}, kMaxBounty);
            }
        } else {
            fields.emplace_back(std::string(key), std::string(value));  // read once the class is known
        }
    });
    if (!known_version || !hull || name.empty()) {
        return std::nullopt;
    }
    Pilot p = new_pilot(*hull, name);
    p.salvage = salvage.value_or(0);
    p.xp = xp.value_or(0);
    p.bounty = bounty;
    Upgrades levels;  // a version 1 pilot's stat levels, refunded now that parts replace them
    std::array<std::optional<Part>, kMaxSpares> spares{};
    std::array<bool, kMaxSpares> spare_kind{};  // a spare whose kind can't be read is dropped, never guessed
    for (const auto& [field, value] : fields) {
        if (read_outfit_field(p.outfit, field, value)) {
            continue;
        }
        if (field.starts_with("skill.")) {
            const std::string_view skill_key = std::string_view(field).substr(6);
            if (const auto idx = find_skill(*hull, skill_key)) {
                if (const auto r = read_number(value)) {
                    p.skills[static_cast<std::size_t>(*idx)] = static_cast<int>(std::clamp(*r, std::int64_t{0}, static_cast<std::int64_t>(kMaxSkillRank)));
                }
            }
            continue;
        }
        if (field.starts_with("mission.")) {
            continue;  // read_missions() has them
        }
        if (const auto spare = spare_field(field)) {
            auto& part = spares[spare->first];
            if (!part) {
                part.emplace();  // its kind line says what it is; lines may come in any order
            }
            const bool read = read_part_value(*part, spare->second, value);
            if (spare->second == "kind") {
                spare_kind[spare->first] = read;
            }
        } else if (version == 1) {  // only a version 1 pilot has stat levels to refund
            if (const auto number = read_number(value)) {
                read_level_field(levels, *hull, field, *number);
            }
        }
    }
    auto upgrade_v2_part = [&](Part& part) {
        if (version == 2 && part.level >= 1 && part.level <= kMaxMark) {
            part.level = kMarkLevels[static_cast<std::size_t>(part.level)];
        }
        fit_stats(part);
    };
    for (int s = 0; s < kPartSlots; ++s) {
        upgrade_v2_part(p.outfit.parts.at(s));
    }
    for (std::size_t i = 0; i < spares.size(); ++i) {
        auto& part = spares[i];
        if (part && spare_kind[i] && part->level > 0) {  // a spare is a found part, never a stock one
            upgrade_v2_part(*part);
            if (part->name.empty()) {
                part->name = standard_part(part->kind, 0, part_mark(part->level)).name;
            }
            p.spares.push_back(std::move(*part));
        }
    }
    p.missions = read_missions(fields, version);
    p.challenge = challenge;
    if (version < 7) {
        p.xp = xp_from_old_curve(p.xp);  // keeps the level, and so the skills
    }
    sanitize_skills(p.level(), p.skills);
    add_salvage(p.salvage, invested(levels));
    return p;
}

std::string format_pilot(const Pilot& pilot) {
    std::string out = std::format("# Space Shooter pilot\nversion={}\nname={}\nclass={}\nsalvage={}\nxp={}\nowed={}\n{}",
                                  Pilot::kVersion, pilot.name, lower_ascii(hull_spec(pilot.hull).name), pilot.salvage,
                                  pilot.xp, pilot.bounty, format_outfit(pilot.outfit));
    out += std::format("challenge={}\n", pilot.challenge == Challenge::SuperEasy ? kSuperEasy : kNormal);
    const auto list = class_skills(pilot.hull);
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (pilot.skills[i] > 0) {
            out += std::format("skill.{}={}\n", list[i].key, pilot.skills[i]);
        }
    }
    for (const MissionRecord& r : pilot.missions) {
        out += std::format("mission.{0}.wins={1}\nmission.{0}.score={2}\nmission.{0}.seconds={3}\n{4}", r.id, r.wins,
                           r.best_score, r.best_seconds, r.bonus ? std::format("mission.{}.bonus=1\n", r.id) : std::string());
    }
    for (std::size_t i = 0; i < pilot.spares.size() && i < static_cast<std::size_t>(kMaxSpares); ++i) {
        out += format_part(pilot.spares[i], std::format("spare{}", i + 1), true);
    }
    return out;
}

std::vector<Pilot> migrate_profile(const Profile& profile) {
    std::vector<Pilot> pilots;
    for (const auto& spec : kHulls) {
        const Outfit& look = profile.outfit(spec.hull);
        const Upgrades& levels = profile.upgrades(spec.hull);
        if (!same_look(look, stock_outfit(spec.hull)) || levels != Upgrades{}) {
            Pilot p = new_pilot(spec.hull, spec.name);
            p.outfit.paint = look.paint;
            p.outfit.trail = look.trail;
            p.salvage = invested(levels);  // the levels are gone: what they cost comes back
            pilots.push_back(std::move(p));
        }
    }
    if (pilots.empty() && profile.salvage > 0) {
        pilots.push_back(new_pilot(Hull::Lance, hull_spec(Hull::Lance).name));
    }
    if (!pilots.empty()) {
        add_salvage(pilots.front().salvage, profile.salvage);
    }
    return pilots;
}

}  // namespace shooter
