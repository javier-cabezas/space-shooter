#include "assets/model_sheets.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <locale>
#include <ranges>
#include <sstream>

namespace shooter {

ModelSheet::Frame ModelSheet::frame(float turn_deg, float bank) const {
    const float step = sweep / static_cast<float>(headings);
    const float nearest = std::round(turn_deg / step);
    int heading = static_cast<int>(nearest) % headings;
    if (heading < 0) {
        heading += headings;
    }
    const float steps = static_cast<float>(banks - 1);
    const float level = std::round((std::clamp(bank, -1.0f, 1.0f) + 1.0f) * 0.5f * steps);
    return {.index = static_cast<int>(level) * headings + heading,
            .turn_deg = turn_deg - nearest * step,
            .heading_deg = nearest * step,
            .bank = banks > 1 ? 2.0f * level / steps - 1.0f : 0.0f};
}

float model_heading(float turn, float tilt) { return std::atan2(std::sin(turn) * std::cos(tilt), std::cos(turn)); }

Vec2 model_point(Vec2 on_ship, float heading, float bank, float tilt) {
    // As kit.py poses a model: rolled about its length, then turned, then seen by the leaning camera.
    const float x = on_ship.x * std::cos(bank);
    const float up = -on_ship.x * std::sin(bank);
    const Vec2 ground = rotated({x, on_ship.y}, heading);
    return {ground.x, ground.y * std::cos(tilt) - up * std::sin(tilt)};
}

Vec2 TurntableCamera::show(Vec2 on_ship, float height, float heading) const {
    const float c = std::cos(tilt);
    const float s = std::sin(tilt);
    const Vec2 ground = rotated(on_ship, heading);
    const float away = distance - ground.y * s - height * c;  // down the screen, and up from the ship, is nearer
    return Vec2{ground.x, ground.y * c - height * s} * (distance / away);
}

Vec2 TurntableCamera::find(Vec2 at, float height, float heading) const {
    const float c = std::cos(tilt);
    const float s = std::sin(tilt);
    const float y = (at.y * (distance - height * c) + distance * height * s) / (distance * c + at.y * s);
    const float x = at.x * (distance - y * s - height * c) / distance;
    return rotated({x, y}, -heading);
}

std::expected<std::vector<ModelSheet>, std::string> parse_model_sheets(std::string_view text) {
    std::vector<ModelSheet> sheets;
    int line_no = 0;
    for (auto raw : std::views::split(text, '\n')) {
        ++line_no;
        std::istringstream line{std::string(raw.begin(), raw.end())};
        line.imbue(std::locale::classic());
        ModelSheet s;
        if (!(line >> s.name) || s.name.front() == '#') {
            continue;
        }
        std::string extra;
        if (!(line >> s.frame_w >> s.frame_h >> s.scale >> s.columns >> s.headings >> s.sweep >> s.banks) || line >> extra) {
            return std::unexpected(std::format(
                "line {}: expected '<name> <width> <height> <scale> <columns> <headings> <sweep> <banks>'", line_no));
        }
        if (s.frame_w <= 0 || s.frame_h <= 0 || !(s.scale > 0.0f) || !std::isfinite(s.scale) || s.columns <= 0 || s.headings <= 0 ||
            !(s.sweep > 0.0f) || !std::isfinite(s.sweep) || s.banks <= 0 || s.headings > std::numeric_limits<int>::max() / s.banks) {
            return std::unexpected(std::format("line {}: sheet '{}' has an invalid size", line_no, s.name));
        }
        if (std::ranges::contains(sheets, s.name, &ModelSheet::name)) {
            return std::unexpected(std::format("line {}: duplicate sheet '{}'", line_no, s.name));
        }
        sheets.push_back(std::move(s));
    }
    return sheets;
}

}  // namespace shooter
