#include "game/hangar.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>

#include "game/key_value.hpp"

namespace shooter {

namespace {

std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return out;
}

/// The whole of `text` as a number, or nothing. A number too large for 64 bits reads as the
/// largest one of its sign, so it clamps like any other out-of-range value.
std::optional<std::int64_t> read_number(std::string_view text) {
    std::int64_t value{};
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (end != text.data() + text.size()) {
        return std::nullopt;
    }
    if (ec == std::errc::result_out_of_range) {
        return text.starts_with('-') ? std::numeric_limits<std::int64_t>::min()
                                     : std::numeric_limits<std::int64_t>::max();
    }
    if (ec != std::errc{}) {
        return std::nullopt;
    }
    return value;
}

constexpr std::array<Stat, kStatCount> kStats{Stat::Speed, Stat::Armour, Stat::Firepower, Stat::Special};

}  // namespace

std::string_view stat_name(Stat s) {
    switch (s) {
        case Stat::Speed: return "SPEED";
        case Stat::Armour: return "ARMOUR";
        case Stat::Firepower: return "FIREPOWER";
        case Stat::Special: return "SPECIAL";
    }
    return "";
}

void add_salvage(Profile& profile, std::int64_t delta) {
    // Both terms are clamped to [-kMaxSalvage, kMaxSalvage] first, so the sum can't overflow
    // whatever the profile was built with.
    const std::int64_t current = std::clamp(profile.salvage, std::int64_t{0}, kMaxSalvage);
    delta = std::clamp(delta, -kMaxSalvage, kMaxSalvage);
    profile.salvage = std::clamp(current + delta, std::int64_t{0}, kMaxSalvage);
}

bool buy_upgrade(Profile& profile, Hull hull, Stat stat) {
    int& level = profile.outfit(hull).upgrades.level(stat);
    if (level >= max_level(hull, stat)) {
        return false;
    }
    const int cost = upgrade_cost(level);
    if (profile.salvage < cost) {
        return false;
    }
    add_salvage(profile, -cost);
    ++level;
    return true;
}

bool refund_upgrade(Profile& profile, Hull hull, Stat stat) {
    int& level = profile.outfit(hull).upgrades.level(stat);
    if (level <= 0) {
        return false;
    }
    --level;
    add_salvage(profile, upgrade_cost(level));
    return true;
}

std::int64_t invested(const Outfit& outfit) {
    std::int64_t total = 0;
    for (const int level : outfit.upgrades.levels) {
        for (int l = 0; l < level; ++l) {
            total += upgrade_cost(l);
        }
    }
    return total;
}

Profile parse_profile(std::string_view text) {
    Profile p;
    for_each_key_value(text, [&](std::string_view key, std::string_view value) {
        if (key == "salvage") {
            if (const auto v = read_number(value)) {
                p.salvage = std::clamp(*v, std::int64_t{0}, kMaxSalvage);
            }
            return;
        }
        // "<hull>.<field>", for example "lance.speed" or "wisp.paint".
        const auto dot = key.find('.');
        if (dot == std::string_view::npos) {
            return;  // "version" and anything unknown
        }
        const auto hull = parse_hull(key.substr(0, dot));
        const auto number = read_number(value);
        if (!hull || !number) {
            return;
        }
        // Every field is a small count: clamp in 64 bits so a huge value clamps like a small one.
        const auto clamped = [&](int hi) { return static_cast<int>(std::clamp<std::int64_t>(*number, 0, hi)); };
        Outfit& o = p.outfit(*hull);
        const std::string_view field = key.substr(dot + 1);
        if (field == "paint") {
            o.paint = clamped(static_cast<int>(kPaints.size()) - 1);
        } else if (field == "trail") {
            o.trail = clamped(static_cast<int>(kTrails.size()) - 1);
        } else {
            for (const Stat s : kStats) {
                if (field == lower(stat_name(s))) {
                    o.upgrades.level(s) = clamped(max_level(*hull, s));
                }
            }
        }
    });
    return p;
}

std::string format_profile(const Profile& profile) {
    std::string out = std::format("# Space Shooter hangar\nversion={}\nsalvage={}\n", Profile::kVersion, profile.salvage);
    for (const auto& spec : kHulls) {
        const Outfit& o = profile.outfit(spec.hull);
        const std::string name = lower(spec.name);
        for (const Stat s : kStats) {
            out += std::format("{}.{}={}\n", name, lower(stat_name(s)), o.upgrades.level(s));
        }
        out += std::format("{}.paint={}\n{}.trail={}\n", name, o.paint, name, o.trail);
    }
    return out;
}

}  // namespace shooter
