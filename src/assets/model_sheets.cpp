#include "assets/model_sheets.hpp"

#include <algorithm>
#include <cmath>
#include <format>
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
    const float level = (std::clamp(bank, -1.0f, 1.0f) + 1.0f) * 0.5f * static_cast<float>(banks - 1);
    return {.index = static_cast<int>(std::lround(level)) * headings + heading, .turn_deg = turn_deg - nearest * step};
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
        if (s.frame_w <= 0 || s.frame_h <= 0 || !(s.scale > 0.0f) || s.columns <= 0 || s.headings <= 0 ||
            !(s.sweep > 0.0f) || s.banks <= 0) {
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
