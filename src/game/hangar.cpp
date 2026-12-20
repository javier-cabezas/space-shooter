#include "game/hangar.hpp"

#include <algorithm>
#include <cstdint>
#include <format>

#include "game/key_value.hpp"

namespace shooter {

namespace {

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

void add_salvage(std::int64_t& wallet, std::int64_t delta) {
    // Both terms are clamped to [-kMaxSalvage, kMaxSalvage] first, so the sum can't overflow
    // whatever the wallet held.
    const std::int64_t current = std::clamp(wallet, std::int64_t{0}, kMaxSalvage);
    delta = std::clamp(delta, -kMaxSalvage, kMaxSalvage);
    wallet = std::clamp(current + delta, std::int64_t{0}, kMaxSalvage);
}

bool buy_upgrade(Outfit& outfit, std::int64_t& wallet, Hull hull, Stat stat) {
    int& level = outfit.upgrades.level(stat);
    if (level >= max_level(hull, stat)) {
        return false;
    }
    const int cost = upgrade_cost(level);
    if (wallet < cost) {
        return false;
    }
    add_salvage(wallet, -cost);
    ++level;
    return true;
}

bool refund_upgrade(Outfit& outfit, std::int64_t& wallet, Stat stat) {
    int& level = outfit.upgrades.level(stat);
    if (level <= 0) {
        return false;
    }
    --level;
    add_salvage(wallet, upgrade_cost(level));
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

bool read_outfit_field(Outfit& outfit, Hull hull, std::string_view field, std::int64_t value) {
    // Every field is a small count: clamp in 64 bits so a huge value clamps like a small one.
    const auto clamped = [&](int hi) { return static_cast<int>(std::clamp<std::int64_t>(value, 0, hi)); };
    if (field == "paint") {
        outfit.paint = clamped(static_cast<int>(kPaints.size()) - 1);
        return true;
    }
    if (field == "trail") {
        outfit.trail = clamped(static_cast<int>(kTrails.size()) - 1);
        return true;
    }
    for (const Stat s : kStats) {
        if (field == lower_ascii(stat_name(s))) {
            outfit.upgrades.level(s) = clamped(max_level(hull, s));
            return true;
        }
    }
    return false;
}

std::string format_outfit(const Outfit& outfit, std::string_view prefix) {
    std::string out;
    for (const Stat s : kStats) {
        out += std::format("{}{}={}\n", prefix, lower_ascii(stat_name(s)), outfit.upgrades.level(s));
    }
    out += std::format("{}paint={}\n{}trail={}\n", prefix, outfit.paint, prefix, outfit.trail);
    return out;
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
        if (hull && number) {
            read_outfit_field(p.outfit(*hull), *hull, key.substr(dot + 1), *number);
        }
    });
    return p;
}

}  // namespace shooter
