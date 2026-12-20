#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace shooter {

// SDL3 speaks UTF-8 everywhere, but std::filesystem::path's narrow-string
// constructor and .string() use the ANSI code page on Windows. Convert
// explicitly at the SDL boundary so non-ASCII folders (C:\Users\José) work.

[[nodiscard]] inline std::filesystem::path path_from_utf8(std::string_view utf8) {
    return {std::u8string(utf8.begin(), utf8.end())};
}

[[nodiscard]] inline std::string path_to_utf8(const std::filesystem::path& path) {
    const std::u8string u8 = path.u8string();
    return {u8.begin(), u8.end()};
}

}  // namespace shooter
