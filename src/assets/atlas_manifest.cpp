#include "assets/atlas_manifest.hpp"

#include <algorithm>
#include <charconv>
#include <format>
#include <ranges>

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

bool parse_int(std::string_view s, int& out) {
    const auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc{} && ptr == s.data() + s.size();
}

std::vector<std::string_view> fields(std::string_view line) {
    std::vector<std::string_view> out;
    std::size_t pos = 0;
    while (pos < line.size()) {
        const auto start = line.find_first_not_of(" \t", pos);
        if (start == std::string_view::npos) {
            break;
        }
        const auto end = std::min(line.find_first_of(" \t", start), line.size());
        out.push_back(line.substr(start, end - start));
        pos = end;
    }
    return out;
}

}  // namespace

const AtlasRegion* AtlasManifest::find(std::string_view name) const {
    const auto it = std::ranges::find(regions, name, &AtlasRegion::name);
    return it == regions.end() ? nullptr : &*it;
}

std::expected<AtlasManifest, std::string> parse_atlas_manifest(std::string_view text) {
    AtlasManifest manifest;
    int line_no = 0;
    bool have_scale = false;
    for (auto raw : std::views::split(text, '\n')) {
        ++line_no;
        const auto line = trim(std::string_view(raw.begin(), raw.end()));
        if (line.empty() || line.front() == '#') {
            continue;
        }
        const auto f = fields(line);
        if (!have_scale) {
            if (f.size() != 2 || f[0] != "scale" || !parse_int(f[1], manifest.scale) || manifest.scale <= 0) {
                return std::unexpected(std::format("line {}: expected 'scale <n>'", line_no));
            }
            have_scale = true;
            continue;
        }
        AtlasRegion r;
        if (f.size() != 5 || !parse_int(f[1], r.x) || !parse_int(f[2], r.y) || !parse_int(f[3], r.w) ||
            !parse_int(f[4], r.h)) {
            return std::unexpected(std::format("line {}: expected '<name> <x> <y> <w> <h>'", line_no));
        }
        if (r.w <= 0 || r.h <= 0 || r.x < 0 || r.y < 0) {
            return std::unexpected(std::format("line {}: region '{}' has an invalid rectangle", line_no, f[0]));
        }
        r.name = std::string(f[0]);
        if (manifest.find(r.name) != nullptr) {
            return std::unexpected(std::format("line {}: duplicate region '{}'", line_no, r.name));
        }
        manifest.regions.push_back(std::move(r));
    }
    if (!have_scale) {
        return std::unexpected(std::string("manifest is empty"));
    }
    return manifest;
}

std::string format_atlas_manifest(const AtlasManifest& manifest) {
    std::string out = std::format("scale {}\n", manifest.scale);
    for (const auto& r : manifest.regions) {
        out += std::format("{} {} {} {} {}\n", r.name, r.x, r.y, r.w, r.h);
    }
    return out;
}

}  // namespace shooter
