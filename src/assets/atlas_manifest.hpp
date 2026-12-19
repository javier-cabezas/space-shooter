#pragma once

#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace shooter {

/// One packed sprite in the atlas texture, in atlas pixels.
struct AtlasRegion {
    std::string name;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

/// Text manifest written by tools/atlas_baker next to atlas.png:
///
///     scale 2
///     player_lance 0 0 108 124
///     ...
///
/// `scale` is how many atlas pixels make one game unit.
struct AtlasManifest {
    int scale = 1;
    std::vector<AtlasRegion> regions;

    [[nodiscard]] const AtlasRegion* find(std::string_view name) const;
};

[[nodiscard]] std::expected<AtlasManifest, std::string> parse_atlas_manifest(std::string_view text);

[[nodiscard]] std::string format_atlas_manifest(const AtlasManifest& manifest);

}  // namespace shooter
