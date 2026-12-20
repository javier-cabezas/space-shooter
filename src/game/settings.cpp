#include "game/settings.hpp"

#include <format>
#include <string>

#include "game/key_value.hpp"

namespace shooter {

namespace {

void read_bool(std::string_view raw, bool& out) {
    std::string value(raw);
    for (char& c : value) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    if (value == "1" || value == "true" || value == "on" || value == "yes") {
        out = true;
    } else if (value == "0" || value == "false" || value == "off" || value == "no") {
        out = false;
    }
}

}  // namespace

Settings parse_settings(std::string_view text) {
    Settings s;
    for_each_key_value(text, [&](std::string_view key, std::string_view value) {
        if (key == "fullscreen") {
            read_bool(value, s.fullscreen);
        } else if (key == "rumble") {
            read_bool(value, s.rumble);
        }
    });
    return s;
}

std::string format_settings(const Settings& settings) {
    return std::format("# Space Shooter settings\nfullscreen={}\nrumble={}\n", settings.fullscreen ? 1 : 0,
                       settings.rumble ? 1 : 0);
}

}  // namespace shooter
