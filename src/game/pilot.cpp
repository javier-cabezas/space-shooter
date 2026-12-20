#include "game/pilot.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "game/key_value.hpp"

namespace shooter {

namespace {

constexpr std::array<std::string_view, 24> kCallsigns{
    "NOVA",   "RAVEN", "ORBIT", "EMBER",  "VECTOR", "HALO",   "COMET", "DRIFT",
    "PULSAR", "ASH",   "ZENITH", "QUASAR", "FLINT", "VESPER", "ION",   "KESTREL",
    "NADIR",  "SOLACE", "TALON", "WREN",   "ECHO",  "CINDER", "LYRA",  "SABLE",
};

bool name_char(char c) { return kNameChars.find(c) != std::string_view::npos; }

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
    std::string name;
    std::optional<std::int64_t> salvage;
    std::vector<std::pair<std::string, std::int64_t>> fields;
    bool known_version = true;
    for_each_key_value(text, [&](std::string_view key, std::string_view value) {
        if (key == "version") {
            // A pilot from a newer game (or a damaged number) is never read, so it is never
            // saved over: the slot is locked instead.
            const auto v = read_number(value);
            known_version = v && *v >= 1 && *v <= Pilot::kVersion;
        } else if (key == "class") {
            hull = read_class(value);
        } else if (key == "name") {
            name = clean_name(value);
        } else if (key == "salvage") {
            if (const auto v = read_number(value)) {
                salvage = std::clamp(*v, std::int64_t{0}, kMaxSalvage);
            }
        } else if (const auto v = read_number(value)) {
            fields.emplace_back(std::string(key), *v);  // outfit fields, read once the class is known
        }
    });
    if (!known_version || !hull || name.empty()) {
        return std::nullopt;
    }
    Pilot p = new_pilot(*hull, name);
    p.salvage = salvage.value_or(0);
    for (const auto& [field, value] : fields) {
        read_outfit_field(p.outfit, *hull, field, value);
    }
    return p;
}

std::string format_pilot(const Pilot& pilot) {
    return std::format("# Space Shooter pilot\nversion={}\nname={}\nclass={}\nsalvage={}\n{}", Pilot::kVersion,
                       pilot.name, lower_ascii(hull_spec(pilot.hull).name), pilot.salvage,
                       format_outfit(pilot.outfit, ""));
}

std::vector<Pilot> migrate_profile(const Profile& profile) {
    std::vector<Pilot> pilots;
    for (const auto& spec : kHulls) {
        const Outfit& o = profile.outfit(spec.hull);
        if (o != stock_outfit(spec.hull)) {
            Pilot p = new_pilot(spec.hull, spec.name);
            p.outfit = o;
            pilots.push_back(std::move(p));
        }
    }
    if (pilots.empty() && profile.salvage > 0) {
        pilots.push_back(new_pilot(Hull::Lance, hull_spec(Hull::Lance).name));
    }
    if (!pilots.empty()) {
        pilots.front().salvage = std::clamp(profile.salvage, std::int64_t{0}, kMaxSalvage);
    }
    return pilots;
}

}  // namespace shooter
