// atlas_baker: packs PNG sprites into one atlas image plus a text manifest.
//
//   atlas_baker <out.png> <out.txt> <scale> <sprite.png>...
//
// Each sprite is named after its file stem. See src/assets/atlas_manifest.hpp.

#include <charconv>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/atlas_packer.hpp"
#include "stb_image.h"
#include "stb_image_write.h"

namespace {

// Files go through std::fstream with a native path rather than stb's fopen,
// so non-ASCII paths work on Windows.
bool load_png(const std::filesystem::path& path, shooter::RgbaImage& out) {
    std::ifstream in(path, std::ios::binary);
    const std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (!in.good() && !in.eof()) {
        std::println(stderr, "atlas_baker: cannot read {}", path.string());
        return false;
    }
    int w = 0;
    int h = 0;
    int channels = 0;
    unsigned char* data =
        stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &w, &h, &channels, 4);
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

void write_to_stream(void* context, void* data, int size) {
    static_cast<std::ofstream*>(context)->write(static_cast<const char*>(data), size);
}

}  // namespace

int main(int argc, char** argv) {
    const std::span<char*> args(argv, static_cast<std::size_t>(argc));
    if (args.size() < 5) {
        std::println(stderr, "usage: atlas_baker <out.png> <out.txt> <scale> <sprite.png>...");
        return 2;
    }
    int scale = 0;
    const std::string_view scale_arg = args[3];
    const auto [end, ec] = std::from_chars(scale_arg.data(), scale_arg.data() + scale_arg.size(), scale);
    if (ec != std::errc{} || end != scale_arg.data() + scale_arg.size() || scale <= 0) {
        std::println(stderr, "atlas_baker: scale must be a positive integer, got '{}'", scale_arg);
        return 2;
    }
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
    std::ofstream png(args[1], std::ios::binary);
    const bool encoded =
        stbi_write_png_to_func(write_to_stream, &png, img.width, img.height, 4, img.pixels.data(), img.width * 4) != 0;
    png.close();
    if (!encoded || !png) {
        std::println(stderr, "atlas_baker: cannot write {}", args[1]);
        return 1;
    }
    std::ofstream txt(args[2], std::ios::binary);
    txt << shooter::format_atlas_manifest(packed->manifest);
    txt.close();
    if (!txt) {
        std::println(stderr, "atlas_baker: cannot write {}", args[2]);
        return 1;
    }
    std::println("atlas_baker: packed {} sprites into {}x{}", images.size(), img.width, img.height);
    return 0;
}
