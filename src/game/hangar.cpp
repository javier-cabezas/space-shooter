#include "game/hangar.hpp"

#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <format>
#include <utility>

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

bool install_spare(Outfit& outfit, std::vector<Part>& spares, int slot, std::size_t index) {
    if (slot < 0 || slot >= kPartSlots || index >= spares.size() || spares[index].kind != slot_kind(slot)) {
        return false;
    }
    Part& installed = outfit.parts.at(slot);
    if (installed.level > 0) {
        std::swap(installed, spares[index]);
    } else {
        installed = std::move(spares[index]);  // a stock part isn't worth keeping
        spares.erase(spares.begin() + static_cast<std::ptrdiff_t>(index));
    }
    return true;
}

bool scrap_spare(std::vector<Part>& spares, std::int64_t& wallet, std::size_t index) {
    if (index >= spares.size()) {
        return false;
    }
    add_salvage(wallet, scrap_value(spares[index]));
    spares.erase(spares.begin() + static_cast<std::ptrdiff_t>(index));
    return true;
}

std::pair<int, std::int64_t> preview_dismantle_by_rarity(const std::vector<Part>& spares, Rarity rarity) {
    int count = 0;
    std::int64_t total = 0;
    for (const Part& part : spares) {
        if (part.rarity == rarity) {
            ++count;
            total += scrap_value(part);
        }
    }
    return {count, total};
}

int dismantle_by_rarity(std::vector<Part>& spares, std::int64_t& wallet, Rarity rarity, std::int64_t* gained) {
    int removed = 0;
    std::int64_t total = 0;
    std::erase_if(spares, [&](const Part& part) {
        if (part.rarity != rarity) {
            return false;
        }
        ++removed;
        total += scrap_value(part);
        return true;
    });
    if (total > 0) {
        add_salvage(wallet, total);
    }
    if (gained != nullptr) {
        *gained = total;
    }
    return removed;
}

int stow_parts(std::vector<Part>& spares, const std::vector<Part>& found) {
    int stowed = 0;
    for (const Part& part : found) {
        if (spares.size() >= static_cast<std::size_t>(kMaxSpares)) {
            break;
        }
        spares.push_back(part);
        ++stowed;
    }
    return stowed;
}

std::int64_t invested(const Upgrades& levels) {
    std::int64_t total = 0;
    for (const int level : levels.levels) {
        for (int l = 0; l < level; ++l) {
            total += upgrade_cost(l);
        }
    }
    return total;
}

bool read_level_field(Upgrades& levels, Hull hull, std::string_view field, std::int64_t value) {
    for (const Stat s : kStats) {
        if (field == lower_ascii(stat_name(s))) {
            levels.level(s) = static_cast<int>(std::clamp<std::int64_t>(value, 0, max_level(hull, s)));
            return true;
        }
    }
    return false;
}

bool read_outfit_field(Outfit& outfit, std::string_view field, std::string_view value) {
    if (field == "paint" || field == "trail") {
        const auto number = read_number(value);
        if (!number) {
            return true;  // a damaged number keeps the default
        }
        const int count = static_cast<int>(field == "paint" ? kPaints.size() : kTrails.size());
        // Clamp in 64 bits so a huge value clamps like a small one.
        (field == "paint" ? outfit.paint : outfit.trail) =
            static_cast<int>(std::clamp<std::int64_t>(*number, 0, count - 1));
        return true;
    }
    return read_part_field(outfit.parts, field, value);
}

std::string format_outfit(const Outfit& outfit) {
    return std::format("paint={}\ntrail={}\n{}", outfit.paint, outfit.trail, format_parts(outfit.parts));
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
        if (!hull) {
            return;
        }
        const std::string_view field = key.substr(dot + 1);
        if (field == "paint" || field == "trail") {
            read_outfit_field(p.outfit(*hull), field, value);
        } else if (const auto number = read_number(value)) {
            read_level_field(p.upgrades(*hull), *hull, field, *number);
        }
    });
    return p;
}

}  // namespace shooter
