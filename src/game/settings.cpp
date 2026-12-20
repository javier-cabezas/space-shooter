#include "game/settings.hpp"

#include <format>

namespace shooter {

namespace {

std::string_view trim(std::string_view s) {
    constexpr std::string_view ws = " \t\r";
    const auto b = s.find_first_not_of(ws);
    if (b == std::string_view::npos) {
        return {};
    }
    return s.substr(b, s.find_last_not_of(ws) - b + 1);
}

void read_bool(std::string_view value, bool& out) {
    if (value == "1" || value == "true" || value == "on") {
        out = true;
    } else if (value == "0" || value == "false" || value == "off") {
        out = false;
    }
}

}  // namespace

Settings parse_settings(std::string_view text) {
    Settings s;
    while (!text.empty()) {
        const auto nl = text.find('\n');
        const std::string_view line = trim(text.substr(0, nl));
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        if (line.empty() || line.front() == '#') {
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string_view::npos) {
            continue;
        }
        const std::string_view key = trim(line.substr(0, eq));
        const std::string_view value = trim(line.substr(eq + 1));
        if (key == "fullscreen") {
            read_bool(value, s.fullscreen);
        } else if (key == "rumble") {
            read_bool(value, s.rumble);
        }
    }
    return s;
}

std::string format_settings(const Settings& settings) {
    return std::format("# Space Shooter settings\nfullscreen={}\nrumble={}\n", settings.fullscreen ? 1 : 0,
                       settings.rumble ? 1 : 0);
}

}  // namespace shooter
