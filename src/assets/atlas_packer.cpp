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
                const auto* src = img.pixels.data() + static_cast<std::size_t>(y * img.width) * 4U;
                auto* dst = out.image.pixels.data() + (static_cast<std::size_t>(y0 + y) * size + x0) * 4U;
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
