#pragma once

#include <string>
#include <string_view>

namespace shooter {

/// Player preferences kept between sessions.
struct Settings {
    bool fullscreen = false;
    bool rumble = true;
    int sound = 80;  // how loud the effects are, in percent; 0 is off
    int music = 80;

    bool operator==(const Settings&) const = default;
};

/// Reads `key=value` lines. Unknown keys, comments (#) and bad lines are skipped, so an old or
/// hand-edited file never stops the game from starting; missing keys keep their defaults.
[[nodiscard]] Settings parse_settings(std::string_view text);

[[nodiscard]] std::string format_settings(const Settings& settings);

}  // namespace shooter
