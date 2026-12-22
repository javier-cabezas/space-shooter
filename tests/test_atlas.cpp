#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "assets/atlas_manifest.hpp"
#include "assets/atlas_packer.hpp"
#include "core/utf8_path.hpp"
#include "game/combat.hpp"
#include "game/field.hpp"
#include "game/story.hpp"
#include "test_paths.hpp"

using namespace shooter;

TEST_CASE("atlas manifest round-trips") {
    AtlasManifest m;
    m.scale = 2;
    m.regions = {{"player_lance", 0, 0, 108, 124}, {"fx_orb", 110, 0, 24, 24}};
    const auto parsed = parse_atlas_manifest(format_atlas_manifest(m));
    REQUIRE(parsed);
    CHECK(parsed->scale == 2);
    REQUIRE(parsed->regions.size() == 2);
    const AtlasRegion* orb = parsed->find("fx_orb");
    REQUIRE(orb != nullptr);
    CHECK(orb->x == 110);
    CHECK(orb->w == 24);
    CHECK(parsed->find("missing") == nullptr);
}

TEST_CASE("atlas manifest rejects bad input") {
    CHECK_FALSE(parse_atlas_manifest("player 0 0 1 1\n"));          // no scale line
    CHECK_FALSE(parse_atlas_manifest("scale 2\nplayer 0 0 1\n"));   // missing field
    CHECK_FALSE(parse_atlas_manifest("scale 2\nplayer 0 0 0 4\n")); // empty region
    CHECK_FALSE(parse_atlas_manifest("scale 2\na 0 0 1 1\na 2 2 1 1\n"));  // duplicate
}

TEST_CASE("pack_atlas places every image without overlap") {
    std::vector<RgbaImage> images;
    for (int i = 0; i < 12; ++i) {
        RgbaImage img;
        img.name = "img" + std::to_string(i);
        img.width = 20 + i * 7;
        img.height = 30 + (i % 3) * 11;
        img.pixels.assign(static_cast<std::size_t>(img.width * img.height * 4), static_cast<std::uint8_t>(i + 1));
        images.push_back(std::move(img));
    }
    const auto packed = pack_atlas(images, 2);
    REQUIRE(packed);
    const auto& regions = packed->manifest.regions;
    REQUIRE(regions.size() == images.size());
    for (std::size_t i = 0; i < regions.size(); ++i) {
        CHECK(regions[i].name == images[i].name);
        CHECK(regions[i].w == images[i].width);
        CHECK(regions[i].x + regions[i].w <= packed->image.width);
        for (std::size_t j = i + 1; j < regions.size(); ++j) {
            const auto& a = regions[i];
            const auto& b = regions[j];
            const bool overlap = a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
            CHECK_FALSE(overlap);
        }
        // First pixel of each region carries that image's fill value.
        const auto& r = regions[i];
        const auto idx = (static_cast<std::size_t>(r.y) * static_cast<std::size_t>(packed->image.width) +
                          static_cast<std::size_t>(r.x)) * 4U;
        CHECK(packed->image.pixels[idx] == static_cast<std::uint8_t>(i + 1));
    }
    CHECK_FALSE(pack_atlas({}, 1));
}

TEST_CASE("atlas manifest accepts tab-separated fields") {
    const auto parsed = parse_atlas_manifest("scale\t2\nship\t1\t2\t3\t4\n");
    REQUIRE(parsed);
    const AtlasRegion* ship = parsed->find("ship");
    REQUIRE(ship != nullptr);
    CHECK(ship->h == 4);
}

TEST_CASE("pack_atlas rejects invalid images") {
    RgbaImage ok{"ok", 2, 2, std::vector<std::uint8_t>(16, 255)};
    CHECK_FALSE(pack_atlas({ok}, 0));
    CHECK_FALSE(pack_atlas({ok}, 1, -1));
    CHECK_FALSE(pack_atlas({ok, ok}, 1));  // duplicate name
    RgbaImage short_buffer{"short", 2, 2, std::vector<std::uint8_t>(15, 255)};
    CHECK_FALSE(pack_atlas({short_buffer}, 1));
    RgbaImage spaced{"has space", 2, 2, std::vector<std::uint8_t>(16, 255)};
    CHECK_FALSE(pack_atlas({spaced}, 1));
    RgbaImage comment{"#hidden", 2, 2, std::vector<std::uint8_t>(16, 255)};
    CHECK_FALSE(pack_atlas({comment}, 1));  // the manifest parser would skip it as a comment
    CHECK_FALSE(pack_atlas({ok}, 1, 1 << 30));  // padding large enough to overflow
}

TEST_CASE("the baked atlas has the star chart's markers and the glyph of every kind of mission") {
    std::ifstream in(path_from_utf8(test::kSourceDir) / "assets" / "baked" / "atlas.txt");
    REQUIRE(in);
    std::stringstream text;
    text << in.rdbuf();
    const auto atlas = parse_atlas_manifest(text.str());
    REQUIRE(atlas);
    const auto check = [&](std::string_view name, int units) {
        INFO(name);
        const AtlasRegion* region = atlas->find(name);
        REQUIRE(region != nullptr);
        CHECK(region->w == units * atlas->scale);
        CHECK(region->h == units * atlas->scale);
    };
    for (const std::string_view name : {"map_open", "map_beaten", "map_locked"}) {
        check(name, 52);
    }
    for (const std::string_view name :
         {"kind_waves", "kind_defend", "kind_catch", "kind_hold", "kind_race", "kind_boss"}) {
        check(name, 28);
    }
}

TEST_CASE("the baked atlas has what the missions put on the field, and nothing of the first story's") {
    std::ifstream in(path_from_utf8(test::kSourceDir) / "assets" / "baked" / "atlas.txt");
    REQUIRE(in);
    std::stringstream text;
    text << in.rdbuf();
    const auto atlas = parse_atlas_manifest(text.str());
    REQUIRE(atlas);
    for (const auto& [name, w, h] : {std::tuple{"station_perch", 360, 72}, {"parcel", 30, 30}, {"gift", 30, 30}}) {
        INFO(name);
        const AtlasRegion* region = atlas->find(name);
        REQUIRE(region != nullptr);
        CHECK(region->w == w * atlas->scale);
        CHECK(region->h == h * atlas->scale);
    }
    for (const char* name : {"station_halfway", "tab", "bill"}) {
        INFO(name);
        CHECK(atlas->find(name) == nullptr);
    }
}

TEST_CASE("the baked atlas has a portrait of everybody who talks") {
    std::ifstream in(path_from_utf8(test::kSourceDir) / "assets" / "baked" / "atlas.txt");
    REQUIRE(in);
    std::stringstream text;
    text << in.rdbuf();
    const auto atlas = parse_atlas_manifest(text.str());
    REQUIRE(atlas);
    using enum Speaker;
    for (const Speaker who : {Hale, Tanaka, Bear, Wren, Dov, Finch, Kane}) {
        INFO(speaker_name(who));
        const AtlasRegion* face = atlas->find(speaker_face(who));
        REQUIRE(face != nullptr);
        CHECK(face->w == 200 * atlas->scale);
        CHECK(face->h == 240 * atlas->scale);
    }
    CHECK(std::ranges::count_if(atlas->regions, [](const AtlasRegion& r) { return r.name.starts_with("face_"); }) == 7);
}

TEST_CASE("the baked atlas has every power-up icon and animation frame, and no others") {
    std::ifstream in(path_from_utf8(test::kSourceDir) / "assets" / "baked" / "atlas.txt");
    REQUIRE(in);
    std::stringstream text;
    text << in.rdbuf();
    const auto atlas = parse_atlas_manifest(text.str());
    REQUIRE(atlas);
    constexpr int kIconUnits = 30;   // the still HUD icon
    constexpr int kFrameUnits = 56;  // one animation frame
    for (const auto& spec : kPowerUps) {
        const AtlasRegion* icon = atlas->find(spec.sprite);
        INFO(spec.sprite);
        REQUIRE(icon != nullptr);
        CHECK(icon->w == kIconUnits * atlas->scale);
        CHECK(icon->h == kIconUnits * atlas->scale);
        for (int f = 0; f < kPowerUpFrames; ++f) {
            const std::string frame = std::format("{}_{:02}", spec.sprite, f);
            INFO(frame);
            const AtlasRegion* region = atlas->find(frame);
            REQUIRE(region != nullptr);
            CHECK(region->w == kFrameUnits * atlas->scale);
            CHECK(region->h == kFrameUnits * atlas->scale);
        }
    }
    const auto power_up_regions = std::ranges::count_if(
        atlas->regions, [](const AtlasRegion& r) { return r.name.starts_with("pu_"); });
    CHECK(power_up_regions == static_cast<std::ptrdiff_t>(kPowerUps.size() * (kPowerUpFrames + 1)));
}

namespace {

/// Width and height from a PNG's header, or {0, 0} if the file can't be read as one.
std::pair<std::uint32_t, std::uint32_t> png_size(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::array<unsigned char, 24> head{};
    if (!in.read(reinterpret_cast<char*>(head.data()), static_cast<std::streamsize>(head.size()))) {
        return {0, 0};
    }
    constexpr std::array<unsigned char, 8> kSignature{0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    constexpr std::array<unsigned char, 4> kIhdr{'I', 'H', 'D', 'R'};
    if (!std::equal(kSignature.begin(), kSignature.end(), head.begin()) ||
        !std::equal(kIhdr.begin(), kIhdr.end(), head.begin() + 12)) {
        return {0, 0};
    }
    auto be32 = [&](std::size_t at) {
        return (std::uint32_t{head[at]} << 24) | (std::uint32_t{head[at + 1]} << 16) |
               (std::uint32_t{head[at + 2]} << 8) | std::uint32_t{head[at + 3]};
    };
    return {be32(16), be32(20)};  // IHDR follows the signature and the chunk's length and type
}

}  // namespace

TEST_CASE("the baked background layers cover exactly one field") {
    const auto baked = path_from_utf8(test::kSourceDir) / "assets" / "baked";
    std::ifstream in(baked / "atlas.txt");
    REQUIRE(in);
    std::stringstream text;
    text << in.rdbuf();
    const auto manifest = parse_atlas_manifest(text.str());
    REQUIRE(manifest);
    const auto want_w = static_cast<std::uint32_t>(kFieldWidth) * static_cast<std::uint32_t>(manifest->scale);
    const auto want_h = static_cast<std::uint32_t>(kFieldHeight) * static_cast<std::uint32_t>(manifest->scale);
    for (const char* layer : {"backdrop.png", "stars_far.png", "stars_near.png"}) {
        INFO(layer);
        const auto [w, h] = png_size(baked / layer);
        CHECK(w == want_w);
        CHECK(h == want_h);
    }
}

TEST_CASE("the baked app icons have expected PNG sizes and a valid multi-resolution ICO") {
    const auto baked = path_from_utf8(test::kSourceDir) / "assets" / "baked";
    constexpr std::array<std::pair<const char*, std::uint32_t>, 4> kRuntimeIcons{{
        {"icon.png", 256},
        {"icon_64.png", 64},
        {"icon_32.png", 32},
        {"icon_16.png", 16},
    }};
    for (const auto& [file, dim] : kRuntimeIcons) {
        INFO(file);
        const auto [w, h] = png_size(baked / file);
        CHECK(w == dim);
        CHECK(h == dim);
    }

    std::ifstream in(baked / "icon.ico", std::ios::binary);
    REQUIRE(in);
    const std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    REQUIRE(bytes.size() >= 6);
    auto le16 = [&](std::size_t at) {
        return static_cast<std::uint16_t>(std::uint16_t{bytes[at]} | (std::uint16_t{bytes[at + 1]} << 8));
    };
    auto le32 = [&](std::size_t at) {
        return std::uint32_t{bytes[at]} | (std::uint32_t{bytes[at + 1]} << 8) |
               (std::uint32_t{bytes[at + 2]} << 16) | (std::uint32_t{bytes[at + 3]} << 24);
    };
    auto be32 = [&](std::size_t at) {
        return (std::uint32_t{bytes[at]} << 24) | (std::uint32_t{bytes[at + 1]} << 16) |
               (std::uint32_t{bytes[at + 2]} << 8) | std::uint32_t{bytes[at + 3]};
    };
    CHECK(le16(0) == 0);  // reserved
    CHECK(le16(2) == 1);  // icon type
    constexpr std::array<std::uint32_t, 7> kExpectedSizes{16, 24, 32, 48, 64, 128, 256};
    const std::uint16_t count = le16(4);
    REQUIRE(count == kExpectedSizes.size());
    REQUIRE(bytes.size() >= 6 + std::size_t{count} * 16);

    constexpr std::array<unsigned char, 8> kPngSig{0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t dir = 6 + i * 16;
        const std::uint32_t dim = bytes[dir] == 0 ? 256U : std::uint32_t{bytes[dir]};
        const std::uint32_t height = bytes[dir + 1] == 0 ? 256U : std::uint32_t{bytes[dir + 1]};
        CHECK(dim == kExpectedSizes[i]);
        CHECK(height == kExpectedSizes[i]);
        CHECK(le16(dir + 4) == 1);   // colour planes
        CHECK(le16(dir + 6) == 32);  // bits per pixel
        const std::uint32_t len = le32(dir + 8);
        const std::uint32_t off = le32(dir + 12);
        REQUIRE(len >= 24);
        REQUIRE(static_cast<std::size_t>(off) + static_cast<std::size_t>(len) <= bytes.size());
        CHECK(std::equal(kPngSig.begin(), kPngSig.end(), bytes.begin() + static_cast<std::ptrdiff_t>(off)));
        CHECK(be32(off + 16) == dim);
        CHECK(be32(off + 20) == dim);
    }
}
