#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <ranges>
#include <sstream>
#include <string>
#include <string_view>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "assets/model_sheets.hpp"
#include "core/utf8_path.hpp"
#include "game/combat.hpp"
#include "game/hangar.hpp"
#include "test_paths.hpp"

using namespace shooter;
using Catch::Matchers::WithinAbs;

TEST_CASE("model sheets are read line by line") {
    const auto sheets = parse_model_sheets("# a comment\nplayer_lance 144 144 2 16 32 360 5\r\n\nshow 750 420 5 5 25 76.5 1\n");
    REQUIRE(sheets);
    REQUIRE(sheets->size() == 2);
    CHECK((*sheets)[0].name == "player_lance");
    CHECK((*sheets)[0].frames() == 160);
    CHECK((*sheets)[0].rows() == 10);
    CHECK_THAT((*sheets)[1].sweep, WithinAbs(76.5, 1e-4));
}

TEST_CASE("model sheets reject bad input") {
    CHECK_FALSE(parse_model_sheets("a 10 10 2 1 1 360\n"));                         // missing field
    CHECK_FALSE(parse_model_sheets("a 10 10 2 1 1 360 1 9\n"));                     // one too many
    CHECK_FALSE(parse_model_sheets("a 10 0 2 1 1 360 1\n"));                        // empty frame
    CHECK_FALSE(parse_model_sheets("a 10 10 inf 1 1 360 1\n"));                     // not a number a scale can be
    CHECK_FALSE(parse_model_sheets("a 10 10 2 0 1 360 1\n"));                       // no columns
    CHECK_FALSE(parse_model_sheets("a 10 10 2 1 65536 360 65536\n"));               // more frames than can be counted
    CHECK(parse_model_sheets("a 10 10 2 2 2147483647 360 1\n")->front().rows() == 1073741824);
    CHECK_FALSE(parse_model_sheets("a 9 9 2 1 1 360 1\na 9 9 2 1 1 360 1\n"));      // duplicate
}

TEST_CASE("a model sheet picks the nearest frame and leaves the rest to turn") {
    const ModelSheet sheet{.name = "a", .frame_w = 1, .frame_h = 1, .headings = 32, .banks = 5};
    constexpr int kLevel = 2 * 32;  // the middle row of banks

    CHECK(sheet.frame(0.0f).index == kLevel);
    CHECK_THAT(sheet.frame(0.0f).turn_deg, WithinAbs(0.0, 1e-4));
    CHECK(sheet.frame(90.0f).index == kLevel + 8);
    CHECK(sheet.frame(-90.0f).index == kLevel + 24);
    CHECK(sheet.frame(360.0f + 90.0f).index == kLevel + 8);
    CHECK(sheet.frame(-3.0f).index == kLevel);
    CHECK_THAT(sheet.frame(-3.0f).turn_deg, WithinAbs(-3.0, 1e-4));
    CHECK(sheet.frame(356.0f).index == kLevel);  // round to the first heading, not past the last
    CHECK_THAT(sheet.frame(356.0f).turn_deg, WithinAbs(-4.0, 1e-3));

    // What the frame shows, for placing things on the ship in it.
    CHECK_THAT(sheet.frame(356.0f).heading_deg, WithinAbs(360.0, 1e-3));
    CHECK_THAT(sheet.frame(93.0f).heading_deg, WithinAbs(90.0, 1e-3));
    CHECK_THAT(sheet.frame(0.0f).bank, WithinAbs(0.0, 1e-6));
    CHECK_THAT(sheet.frame(0.0f, 0.6f).bank, WithinAbs(0.5, 1e-6));
    CHECK_THAT(sheet.frame(0.0f, -9.0f).bank, WithinAbs(-1.0, 1e-6));

    CHECK(sheet.frame(0.0f, -1.0f).index == 0);
    CHECK(sheet.frame(0.0f, 1.0f).index == 4 * 32);
    CHECK(sheet.frame(0.0f, 0.5f).index == 3 * 32);
    CHECK(sheet.frame(0.0f, 7.0f).index == 4 * 32);  // never past the last bank
    for (float turn = -720.0f; turn <= 720.0f; turn += 1.7f) {
        const auto f = sheet.frame(turn, 0.3f);
        CHECK((f.index >= 0 && f.index < sheet.frames()));
        CHECK(std::abs(f.turn_deg) <= 360.0f / 32.0f * 0.5f + 1e-3f);
    }
}

TEST_CASE("a model sheet with one frame, or one quarter turn, still points where it should") {
    const ModelSheet one{.name = "a", .frame_w = 1, .frame_h = 1};
    CHECK(one.frame(170.0f, -1.0f).index == 0);
    CHECK_THAT(one.frame(170.0f).turn_deg, WithinAbs(170.0, 1e-3));
    CHECK(one.frame(0.0f, -9.0f).index == 0);
    CHECK(one.frame(0.0f, -9.0f).bank == 0.0f);

    // The fuel ring's collar: 18 frames that cover a quarter turn, after which it looks the same again.
    const ModelSheet quarter{.name = "b", .frame_w = 1, .frame_h = 1, .headings = 18, .sweep = 90.0f};
    CHECK(quarter.frame(45.0f).index == 9);
    CHECK(quarter.frame(89.0f).index == 0);
    CHECK_THAT(quarter.frame(89.0f).turn_deg, WithinAbs(-1.0, 1e-3));
    CHECK(quarter.frame(270.0f + 10.0f).index == 2);
}

TEST_CASE("points of a model follow it as it turns and banks") {
    constexpr float kRight = 3.14159265f / 2.0f;
    const Vec2 tail{0.0f, 20.0f};
    // Nose up: the tail is below, drawn a little closer by the leaning camera.
    CHECK_THAT(model_point(tail, 0.0f, 0.0f, kModelTilt).y, WithinAbs(20.0 * std::cos(kModelTilt), 1e-3));
    // Nose to the right: the tail is to the left, at its full length.
    CHECK_THAT(model_point(tail, kRight, 0.0f, kModelTilt).x, WithinAbs(-20.0, 1e-3));
    // Banked to its right, the right wing drops, which shows as lower on the screen, and the left one rises.
    CHECK(model_point({20.0f, 0.0f}, 0.0f, 0.5f, kModelTilt).y > 4.0f);
    CHECK(model_point({-20.0f, 0.0f}, 0.0f, 0.5f, kModelTilt).y < -4.0f);
    // A heading corrected for the lean puts the tail exactly opposite to where the nose should point.
    for (const float turn : {0.4f, 0.8f, 2.0f, -1.1f}) {
        const Vec2 at = model_point(tail, model_heading(turn, kModelTilt), 0.0f, kModelTilt).normalized();
        CHECK_THAT(at.x, WithinAbs(-std::sin(turn), 1e-3));
        CHECK_THAT(at.y, WithinAbs(std::cos(turn), 1e-3));
    }
}

TEST_CASE("the turntable's camera shows a point where it finds it") {
    const TurntableCamera camera{.tilt = 1.0f, .distance = 290.0f};
    for (const float heading : {0.0f, 0.7f, 2.5f, 4.0f}) {
        const Vec2 wing{22.0f, 9.0f};
        for (const float height : {0.0f, 8.0f, -3.0f}) {
            const Vec2 back = camera.find(camera.show(wing, height, heading), height, heading);
            CHECK_THAT(back.x, WithinAbs(wing.x, 1e-3));
            CHECK_THAT(back.y, WithinAbs(wing.y, 1e-3));
        }
    }
    CHECK(camera.show({}, 8.0f, 0.0f).y < camera.show({}, 0.0f, 0.0f).y);  // what stands up shows further up
    // What is nearer the camera, down the screen, looks bigger.
    const Vec2 nose{0.0f, -30.0f};
    CHECK(camera.show(nose, 0.0f, 3.14159265f).y > -camera.show(nose, 0.0f, 0.0f).y);
}

TEST_CASE("the baked models have every ship in every paint, every enemy and every boss, and their sheets are the size they say") {
    const auto dir = path_from_utf8(test::kSourceDir) / "assets" / "baked" / "models";
    std::ifstream in(dir / "models.txt");
    REQUIRE(in);
    std::stringstream text;
    text << in.rdbuf();
    const auto sheets = parse_model_sheets(text.str());
    REQUIRE(sheets);
    const auto has = [&](std::string_view name) { return std::ranges::contains(*sheets, name, &ModelSheet::name); };
    for (const auto& paints : kPaintSprites) {
        for (const std::string_view ship : paints) {
            INFO(ship);
            CHECK(has(ship));
            const std::string_view look = ship.substr(std::string_view("player_").size());
            const auto show = std::ranges::find(*sheets, std::format("show_{}", look), &ModelSheet::name);
            REQUIRE(show != sheets->end());
            CHECK(show->sweep == 360.0f);  // it goes all the way round
            CHECK(show->banks == 1);
            CHECK(has(std::format("top_{}", look)));
        }
    }
    for (const std::string_view name : {"station_perch", "perch_gun", "perch_gun_wreck", "van", "hauler", "ring", "ring_amber", "ring_green", "ring_collar", "comet", "supernova", "planet_gas",
                                       "planet_gas_ring", "planet_terran", "planet_terran_glow", "planet_terran_clouds", "planet_ice",
                                       "planet_volcanic", "planet_volcanic_glow", "planet_moon"}) {
        INFO(name);
        CHECK(has(name));
    }
    const auto sheet = [&](std::string_view name) { return *std::ranges::find(*sheets, name, &ModelSheet::name); };
    for (const EnemySpec& e : kEnemySpecs) {
        INFO(e.sprite);
        REQUIRE(has(e.sprite));
        CHECK(sheet(e.sprite).sweep == 360.0f);
        CHECK((e.kind == EnemyKind::Mine || sheet(e.sprite).headings == 32));  // a mine doesn't turn
    }
    for (const std::string_view hull : {"lance", "aegis", "wisp"}) {
        INFO(hull);
        const std::string relief = std::format("relief_{}", hull);
        REQUIRE(has(relief));
        CHECK(sheet(relief).headings == sheet(std::format("show_{}", hull)).headings);  // a grid of heights for each picture
        CHECK(sheet(relief).sweep == 360.0f);
        CHECK(sheet(relief).banks == 1);
        CHECK(std::min(sheet(relief).frame_w, sheet(relief).frame_h) >= 2);
    }
    for (const std::string_view rock : {"asteroid_a", "asteroid_b"}) {
        INFO(rock);
        REQUIRE(has(rock));
        CHECK(sheet(rock).sweep == 360.0f);
        CHECK(sheet(rock).headings >= 24);  // few enough degrees apart to be turned in between
    }
    for (const VariantSpec& v : kVariants) {
        INFO(v.sprite);
        REQUIRE(has(v.sprite));
        CHECK(sheet(v.sprite).headings == 32);
    }
    for (const std::string_view boss : {"boss_dreadnought", "boss_victory"}) {
        for (const std::string_view guns_lost : {"", "_0", "_1", "_01"}) {
            const std::string name = std::format("{}{}", boss, guns_lost);
            INFO(name);
            REQUIRE(has(name));
            CHECK(sheet(name).headings == 1);
            CHECK(sheet(name).banks == 5);
        }
    }
    for (const ModelSheet& s : *sheets) {
        INFO(s.name);
        std::ifstream png(dir / std::format("{}.png", s.name), std::ios::binary);
        REQUIRE(png);
        std::array<char, 24> head{};
        REQUIRE(png.read(head.data(), head.size()));
        const auto size_at = [&](std::size_t at) {
            int v = 0;
            for (std::size_t i = 0; i < 4; ++i) {
                v = v * 256 + static_cast<unsigned char>(head[at + i]);
            }
            return v;
        };
        CHECK(size_at(16) == s.frame_w * s.columns);
        CHECK(size_at(20) == s.frame_h * s.rows());
    }
}
