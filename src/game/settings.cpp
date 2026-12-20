#include "game/settings.hpp"

#include <format>
#include <string>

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

std::string lower(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return out;
}

void read_bool(std::string_view raw, bool& out) {
    const std::string value = lower(raw);
    if (value == "1" || value == "true" || value == "on" || value == "yes") {
        out = true;
    } else if (value == "0" || value == "false" || value == "off" || value == "no") {
        out = false;
    }
}

}  // namespace

Settings parse_settings(std::string_view text) {
    Settings s;
    if (text.starts_with("\xEF\xBB\xBF")) {
        text.remove_prefix(3);  // a UTF-8 byte-order mark, as Windows editors may add
    }
    while (!text.empty()) {
        const auto nl = text.find('\n');
        std::string_view line = text.substr(0, nl);
        line = trim(line.substr(0, line.find('#')));  // drop comments, whole-line or trailing
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        if (line.empty()) {
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string_view::npos) {
            continue;
        }
        const std::string key = lower(trim(line.substr(0, eq)));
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
