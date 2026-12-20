// atlas_baker: packs PNG sprites into one atlas image plus a text manifest.
//
//   atlas_baker <out.png> <out.txt> <scale> <sprite.png>...
//
// Each sprite is named after its file stem. See src/assets/atlas_manifest.hpp.
//
// Paths: on Windows (MSVC or clang-cl; MinGW is not supported) the executable embeds a UTF-8 active-code-page manifest
// (utf8.manifest), so argv arrives as UTF-8 there too. Every path goes through
// path_from_utf8/path_to_utf8 and std::fstream, never stb's narrow fopen.

#include <charconv>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/atlas_packer.hpp"
#include "core/utf8_path.hpp"
#include "stb_image.h"
#include "stb_image_write.h"

namespace {

using shooter::path_from_utf8;
using shooter::path_to_utf8;

bool read_file(const std::filesystem::path& path, std::vector<unsigned char>& bytes) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
        return false;
    }
    const auto size = std::filesystem::file_size(path, ec);
    if (ec || size == 0 || size > static_cast<std::uintmax_t>(std::numeric_limits<int>::max())) {
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }
    bytes.resize(static_cast<std::size_t>(size));
    in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return static_cast<std::size_t>(in.gcount()) == bytes.size() && !in.bad();
}

bool load_png(const std::filesystem::path& path, shooter::RgbaImage& out) {
    std::vector<unsigned char> bytes;
    if (!read_file(path, bytes)) {
        std::println(stderr, "atlas_baker: cannot read {}", path_to_utf8(path));
        return false;
    }
    int w = 0;
    int h = 0;
    int channels = 0;
    unsigned char* data =
        stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &w, &h, &channels, 4);
    if (data == nullptr) {
        std::println(stderr, "atlas_baker: cannot decode {}: {}", path_to_utf8(path), stbi_failure_reason());
        return false;
    }
    out.name = path_to_utf8(path.stem());
    out.width = w;
    out.height = h;
    out.pixels.assign(data, data + static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4U);
    stbi_image_free(data);
    return true;
}

void write_to_stream(void* context, void* data, int size) {
    if (size > 0) {
        static_cast<std::ofstream*>(context)->write(static_cast<const char*>(data), size);
    }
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
    const std::filesystem::path png_path = path_from_utf8(args[1]);
    const std::filesystem::path txt_path = path_from_utf8(args[2]);

    std::vector<shooter::RgbaImage> images;
    for (std::size_t i = 4; i < args.size(); ++i) {
        shooter::RgbaImage img;
        if (!load_png(path_from_utf8(args[i]), img)) {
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

    std::ofstream png(png_path, std::ios::binary);
    if (!png) {
        std::println(stderr, "atlas_baker: cannot open {}", path_to_utf8(png_path));
        return 1;
    }
    const bool encoded =
        stbi_write_png_to_func(write_to_stream, &png, img.width, img.height, 4, img.pixels.data(), img.width * 4) != 0;
    png.close();
    if (!encoded || !png) {
        std::println(stderr, "atlas_baker: cannot write {}", path_to_utf8(png_path));
        return 1;
    }

    std::ofstream txt(txt_path, std::ios::binary);
    txt << shooter::format_atlas_manifest(packed->manifest);
    txt.close();
    if (!txt) {
        std::println(stderr, "atlas_baker: cannot write {}", path_to_utf8(txt_path));
        return 1;
    }
    std::println("atlas_baker: packed {} sprites into {}x{}", images.size(), img.width, img.height);
    return 0;
}
