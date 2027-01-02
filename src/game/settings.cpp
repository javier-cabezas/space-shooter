#include "game/settings.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <string>

#include "game/key_value.hpp"

namespace shooter {

namespace {

void read_percent(std::string_view raw, int& out) {
    if (const auto percent = read_number(raw)) {
        out = static_cast<int>(std::clamp(*percent, std::int64_t{0}, std::int64_t{100}));
    }
}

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
        } else if (key == "sound") {
            read_percent(value, s.sound);
        } else if (key == "music") {
            read_percent(value, s.music);
        } else if (key == "graphics") {
            using enum Settings::Graphics;
            const std::string name = lower_ascii(value);
            s.graphics = name == "low" ? Low : name == "medium" ? Medium : name == "high" ? High : s.graphics;
        }
    });
    return s;
}

std::string format_settings(const Settings& settings) {
    using enum Settings::Graphics;
    return std::format("# Space Shooter settings\nfullscreen={}\nrumble={}\nsound={}\nmusic={}\ngraphics={}\n",
                       settings.fullscreen ? 1 : 0, settings.rumble ? 1 : 0, settings.sound, settings.music,
                       settings.graphics == Low ? "low" : settings.graphics == Medium ? "medium" : "high");
}

}  // namespace shooter
