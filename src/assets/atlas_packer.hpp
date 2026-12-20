#pragma once

#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include "assets/atlas_manifest.hpp"

namespace shooter {

struct RgbaImage {
    std::string name;
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> pixels;  // width * height * 4, straight alpha
};

struct PackedAtlas {
    RgbaImage image;
    AtlasManifest manifest;
};

/// Packs images into the smallest power-of-two square atlas (up to 8192)
/// that fits them, with `padding` transparent pixels around each image.
[[nodiscard]] std::expected<PackedAtlas, std::string> pack_atlas(const std::vector<RgbaImage>& images, int scale,
                                                                 int padding = 2);

}  // namespace shooter
