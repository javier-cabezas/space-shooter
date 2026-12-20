#include "game/hangar.hpp"

#include <algorithm>
#include <charconv>
#include <format>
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

/// The whole of `text` as a number, or nothing.
template <typename T>
std::optional<T> read_number(std::string_view text) {
    T value{};
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec != std::errc{} || end != text.data() + text.size()) {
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

std::string paint_sprite(Hull h, int paint) {
    const std::string_view base = hull_spec(h).sprite;
    if (paint <= 0 || paint >= static_cast<int>(kPaints.size())) {
        return std::string(base);
    }
    return std::format("{}_p{}", base, paint);
}

std::string_view trail_sprite(int trail) {
    return kTrailSprites[static_cast<std::size_t>(std::clamp(trail, 0, static_cast<int>(kTrailSprites.size()) - 1))];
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
    profile.salvage -= cost;
    ++level;
    return true;
}

bool refund_upgrade(Profile& profile, Hull hull, Stat stat) {
    int& level = profile.outfit(hull).upgrades.level(stat);
    if (level <= 0) {
        return false;
    }
    --level;
    profile.salvage += upgrade_cost(level);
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
            if (const auto v = read_number<std::int64_t>(value)) {
                p.salvage = std::max<std::int64_t>(*v, 0);
            }
            return;
        }
        // "<hull>.<field>", for example "lance.speed" or "wisp.paint".
        const auto dot = key.find('.');
        if (dot == std::string_view::npos) {
            return;  // "version" and anything unknown
        }
        const auto hull = parse_hull(key.substr(0, dot));
        const auto n = read_number<int>(value);
        if (!hull || !n) {
            return;
        }
        Outfit& o = p.outfit(*hull);
        const std::string_view field = key.substr(dot + 1);
        if (field == "paint") {
            o.paint = std::clamp(*n, 0, static_cast<int>(kPaints.size()) - 1);
        } else if (field == "trail") {
            o.trail = std::clamp(*n, 0, static_cast<int>(kTrails.size()) - 1);
        } else {
            for (const Stat s : kStats) {
                if (field == lower(stat_name(s))) {
                    o.upgrades.level(s) = std::clamp(*n, 0, max_level(*hull, s));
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
