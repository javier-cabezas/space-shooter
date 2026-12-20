#include "assets/atlas_packer.hpp"

#include <algorithm>
#include <cstring>
#include <format>

#include "stb_rect_pack.h"

namespace shooter {

std::expected<PackedAtlas, std::string> pack_atlas(const std::vector<RgbaImage>& images, int scale, int padding) {
    if (images.empty()) {
        return std::unexpected(std::string("no images to pack"));
    }
    if (scale <= 0 || padding < 0 || padding > 64) {
        return std::unexpected(std::format("invalid scale {} or padding {}", scale, padding));
    }
    for (std::size_t i = 0; i < images.size(); ++i) {
        const auto& img = images[i];
        if (img.name.empty() || img.name.front() == '#' || img.name.find_first_of(" \t\r\n") != std::string::npos) {
            return std::unexpected(std::format("image {} has an empty name, a leading # or whitespace", i));
        }
        if (img.width <= 0 || img.height <= 0 || img.width > 8192 || img.height > 8192) {
            return std::unexpected(std::format("{}: bad size {}x{}", img.name, img.width, img.height));
        }
        if (img.pixels.size() != static_cast<std::size_t>(img.width) * static_cast<std::size_t>(img.height) * 4U) {
            return std::unexpected(std::format("{}: pixel buffer does not match {}x{} RGBA", img.name, img.width,
                                               img.height));
        }
        for (std::size_t j = 0; j < i; ++j) {
            if (images[j].name == img.name) {
                return std::unexpected(std::format("duplicate image name {}", img.name));
            }
        }
    }
    std::vector<stbrp_rect> rects(images.size());
    for (std::size_t i = 0; i < images.size(); ++i) {
        rects[i].id = static_cast<int>(i);
        rects[i].w = images[i].width + padding * 2;
        rects[i].h = images[i].height + padding * 2;
    }
    for (int size = 256; size <= 8192; size *= 2) {
        std::vector<stbrp_node> nodes(static_cast<std::size_t>(size));
        stbrp_context ctx{};
        stbrp_init_target(&ctx, size, size, nodes.data(), static_cast<int>(nodes.size()));
        for (auto& r : rects) {
            r.was_packed = 0;
        }
        if (stbrp_pack_rects(&ctx, rects.data(), static_cast<int>(rects.size())) == 0) {
            continue;
        }
        PackedAtlas out;
        out.image.name = "atlas";
        out.image.width = size;
        out.image.height = size;
        out.image.pixels.assign(static_cast<std::size_t>(size) * static_cast<std::size_t>(size) * 4U, 0);
        out.manifest.scale = scale;
        // Keep the manifest in the input order so it diffs cleanly.
        for (const auto& r : rects) {
            const auto& img = images[static_cast<std::size_t>(r.id)];
            const int x0 = r.x + padding;
            const int y0 = r.y + padding;
            for (int y = 0; y < img.height; ++y) {
                const auto* src = img.pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(img.width) * 4U;
                auto* dst = out.image.pixels.data() + (static_cast<std::size_t>(y0 + y) * static_cast<std::size_t>(size) + static_cast<std::size_t>(x0)) * 4U;
                std::memcpy(dst, src, static_cast<std::size_t>(img.width) * 4U);
            }
        }
        for (std::size_t i = 0; i < images.size(); ++i) {
            const auto it = std::ranges::find(rects, static_cast<int>(i), &stbrp_rect::id);
            out.manifest.regions.push_back(
                {images[i].name, it->x + padding, it->y + padding, images[i].width, images[i].height});
        }
        return out;
    }
    return std::unexpected(std::format("{} images do not fit in an 8192x8192 atlas", images.size()));
}

}  // namespace shooter
