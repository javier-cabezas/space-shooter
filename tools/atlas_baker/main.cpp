// atlas_baker: packs PNG sprites into one atlas image plus a text manifest.
//
//   atlas_baker <out.png> <out.txt> <scale> <sprite.png>...
//
// Each sprite is named after its file stem. See src/assets/atlas_manifest.hpp.

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <print>
#include <span>
#include <string>
#include <vector>

#include "assets/atlas_packer.hpp"
#include "stb_image.h"
#include "stb_image_write.h"

namespace {

bool load_png(const std::filesystem::path& path, shooter::RgbaImage& out) {
    int w = 0;
    int h = 0;
    int channels = 0;
    unsigned char* data = stbi_load(path.string().c_str(), &w, &h, &channels, 4);
    if (data == nullptr) {
        std::println(stderr, "atlas_baker: cannot read {}: {}", path.string(), stbi_failure_reason());
        return false;
    }
    out.name = path.stem().string();
    out.width = w;
    out.height = h;
    out.pixels.assign(data, data + static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4U);
    stbi_image_free(data);
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    const std::span<char*> args(argv, static_cast<std::size_t>(argc));
    if (args.size() < 5) {
        std::println(stderr, "usage: atlas_baker <out.png> <out.txt> <scale> <sprite.png>...");
        return 2;
    }
    const int scale = std::stoi(args[3]);
    std::vector<shooter::RgbaImage> images;
    for (std::size_t i = 4; i < args.size(); ++i) {
        shooter::RgbaImage img;
        if (!load_png(args[i], img)) {
            return 1;
        }
        images.push_back(std::move(img));
    }
    auto packed = shooter::pack_atlas(images, scale);
    if (!packed) {
        std::println(stderr, "atlas_baker: {}", packed.error());
        return 1;
    }
    const auto& img = packed->image;
    if (stbi_write_png(args[1], img.width, img.height, 4, img.pixels.data(), img.width * 4) == 0) {
        std::println(stderr, "atlas_baker: cannot write {}", args[1]);
        return 1;
    }
    std::ofstream txt(args[2], std::ios::binary);
    txt << shooter::format_atlas_manifest(packed->manifest);
    if (!txt) {
        std::println(stderr, "atlas_baker: cannot write {}", args[2]);
        return 1;
    }
    std::println("atlas_baker: packed {} sprites into {}x{}", images.size(), img.width, img.height);
    return 0;
}
