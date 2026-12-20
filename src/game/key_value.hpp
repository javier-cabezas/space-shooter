#pragma once

#include <string>
#include <string_view>

namespace shooter {

/// Calls `fn(key, value)` for each `key=value` line of a settings-style file. Keys are
/// lower-cased and both sides trimmed; comments (#), blank lines and lines without `=` are
/// skipped, and a UTF-8 byte-order mark (as Windows editors may add) is ignored.
template <typename Fn>
void for_each_key_value(std::string_view text, Fn&& fn) {
    constexpr std::string_view ws = " \t\r";
    auto trim = [&](std::string_view s) {
        const auto b = s.find_first_not_of(ws);
        return b == std::string_view::npos ? std::string_view{} : s.substr(b, s.find_last_not_of(ws) - b + 1);
    };
    if (text.starts_with("\xEF\xBB\xBF")) {
        text.remove_prefix(3);
    }
    while (!text.empty()) {
        const auto nl = text.find('\n');
        std::string_view line = text.substr(0, nl);
        line = trim(line.substr(0, line.find('#')));  // drop comments, whole-line or trailing
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        const auto eq = line.find('=');
        if (line.empty() || eq == std::string_view::npos) {
            continue;
        }
        std::string key(trim(line.substr(0, eq)));
        for (char& c : key) {
            if (c >= 'A' && c <= 'Z') {
                c = static_cast<char>(c - 'A' + 'a');
            }
        }
        fn(std::string_view(key), trim(line.substr(eq + 1)));
    }
}

}  // namespace shooter
