#pragma once

#include <charconv>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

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

/// The whole of `text` as a number, or nothing. A number too large for 64 bits reads as the
/// largest one of its sign, so it clamps like any other out-of-range value.
[[nodiscard]] inline std::optional<std::int64_t> read_number(std::string_view text) {
    std::int64_t value{};
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (end != text.data() + text.size()) {
        return std::nullopt;
    }
    if (ec == std::errc::result_out_of_range) {
        return text.starts_with('-') ? std::numeric_limits<std::int64_t>::min()
                                     : std::numeric_limits<std::int64_t>::max();
    }
    if (ec != std::errc{}) {
        return std::nullopt;
    }
    return value;
}

/// `text` in lower case (ASCII), for keys and names in files.
[[nodiscard]] inline std::string lower_ascii(std::string_view text) {
    std::string out(text);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return out;
}

}  // namespace shooter
