// What the missions and the endless run add to a flight: stations, rings, couriers, lanes, recorders, the yard, crates
// and the dock. The rules and numbers are the game's; this only says where its models and marks go.

#include "flight.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <numbers>

#include "draw.hpp"

using namespace godot;
using namespace shooter;

namespace {

constexpr Tint kDark{0.05f, 0.05f, 0.07f};

/// Each squadron's paint, as in roll_call.cpp of the game.
constexpr std::array<Tint, RollCall::kSquadrons> kPaint{{{1.0f, 0.45f, 0.40f}, {1.0f, 0.70f, 0.32f}, {1.0f, 0.93f, 0.42f},
                                                         {0.58f, 0.92f, 0.42f}, {0.36f, 0.88f, 0.74f}, {0.42f, 0.74f, 1.0f},
                                                         {0.66f, 0.58f, 1.0f}, {1.0f, 0.58f, 0.88f}, {0.96f, 0.95f, 0.90f}}};
constexpr std::array<std::string_view, 4> kRecorders{"recorder_box", "recorder_drum", "recorder_ball", "recorder_kane"};
constexpr std::array<std::string_view, LoosePart::kKinds> kParts{"yard_part_spar", "yard_part_rib", "yard_part_tank", "yard_part_flap", "yard_part_gun"};

Tint grey(float k) { return {k, k, k}; }

}  // namespace

// ---------------------------------------------------------------- helpers

void ShooterFlight::ship_bar(Vec2 at, float width, float left) {
    left = std::clamp(left, 0.0f, 1.0f);
    gauge({at.x, at.y + 2.0f}, {width, 4.0f}, left, left > 0.5f ? kGood : left > 0.25f ? kWarn : kBad);
}

void ShooterFlight::gauge(Vec2 centre, Vec2 size, float left, Tint tint) {
    box(1, centre, size + Vec2{2.0f, 2.0f}, 0.0f, {0.03f, 0.03f, 0.05f}, 0.82f);
    box(1, centre - Vec2{size.x * 0.5f * (1.0f - left), 0.0f}, {size.x * left, size.y}, 0.0f, tint, 1.0f);
}

void ShooterFlight::streak(int layer, Vec2 centre, Vec2 size, Tint tint, float alpha, float height) {
    if (const Picture* p = picture("fx_laser"); p != nullptr) {
        draw(layer, "fx_laser", centre, {.scale = {size.x / p->w, size.y / p->h}, .tint = tint, .alpha = alpha, .height = height});
    }
}

void ShooterFlight::disc(int layer, Vec2 at, float r, Tint tint, float alpha) {
    draw(layer, "disc", at, {.scale = both(r / 32.0f), .tint = tint, .alpha = alpha, .light = false});
}

void ShooterFlight::cone(int layer, Vec2 from, Vec2 to, float half, Tint tint, float alpha) {
    const Vec2 way = to - from;
    if (const Picture* p = picture("cone"); p != nullptr && way.length() > half) {
        draw(layer, "cone", (from + to) * 0.5f, {.scale = {2.0f * half / p->w, way.length() / p->h}, .angle = heading_of(way) + kPi, .tint = tint, .alpha = alpha, .light = false});
    }
}

void ShooterFlight::write(int layer, std::string_view words, Vec2 centre, float pixel, Tint tint, float alpha) {
    const float wide = (static_cast<float>(words.size()) * 6.0f - 1.0f) * pixel;
    for (const float shift : {pixel * 0.6f, 0.0f}) {
        float x = centre.x - wide * 0.5f + 2.5f * pixel + shift;
        for (const char c : words) {
            if (c != ' ') {
                draw(layer, std::format("letter_{}", static_cast<int>(c)), {x, centre.y + shift},
                     {.scale = both(pixel), .tint = shift > 0.0f ? Tint{0, 0, 0} : tint, .alpha = shift > 0.0f ? 0.63f * alpha : alpha, .light = false, .facing = true});
            }
            x += 6.0f * pixel;
        }
    }
}

void ShooterFlight::jet(const Transform3D& ship, Vec2 at, float wide, float length, Tint tint, float strength) {
    model("flame", ship * Transform3D(Basis().scaled(Vector3(wide, wide, length)), Vector3(at.x * kUnit, 0.06f, at.y * kUnit)), 0.0f, tint, strength);
}

Transform3D ShooterFlight::tumbling(Vec2 at, float turns, float scale, float height, std::uint32_t own) const {
    // About an axis of its own.
    const Vector3 axis = Vector3(scatter(own) - 0.5f, scatter(own + 1) - 0.3f, scatter(own + 2) - 0.5f).normalized();
    return {Basis(axis, turns * 2.0f * kPi).scaled_local(Vector3(scale, scale, scale)), place(at, height)};
}

// ---------------------------------------------------------------- the endless run

void ShooterFlight::paint_star_rush(float burn) {
    // It builds up as the ship goes, and is gone again by the time the result is on the screen.
    constexpr float kSeconds = MissionState::kWonSeconds - MissionState::kBurnAt;
    const float strength = std::clamp(burn / 0.7f, 0.0f, 1.0f) * std::clamp((kSeconds - burn) / 0.4f, 0.0f, 1.0f);
    for (int i = 0; i < 70; ++i) {
        const float n = static_cast<float>(i);
        const float depth = 0.35f + 0.65f * wrap(n * 0.754878f, 1.0f);  // the nearer, the faster, longer and brighter
        const float length = 260.0f * depth * strength;
        const float span = World::kHeight + 300.0f;
        const float y = wrap(n * 0.569840f * span + (300.0f * burn + 1300.0f * burn * burn) * depth, span) - 300.0f;
        streak(0, {(wrap(n * 0.618034f, 1.0f) * 1.4f - 0.2f) * World::kWidth, y + length * 0.5f}, {4.0f * depth, length}, {0.62f, 0.78f, 1.0f}, 0.85f * depth * strength,
               -160.0f + 200.0f * depth);
    }
}

void ShooterFlight::paint_crates() {
    const World& w = *world();
    const bool full = w.cargo_full();
    for (const auto& c : w.crates()) {
        const Vec2 at = c.pos + Vec2{0.0f, std::sin(c.age * 2.4f) * 2.0f};
        const float pulse = 0.85f + 0.15f * std::sin(c.age * 5.0f);
        const auto rgb = rarity_rgb(c.part.rarity);
        const Tint tint = full ? grey(0.5f) : Tint{static_cast<float>(rgb[0]) / 255.0f, static_cast<float>(rgb[1]) / 255.0f, static_cast<float>(rgb[2]) / 255.0f};
        if (!full) {
            glow(0, at, 24.0f * (c.part.rarity == Rarity::Prototype ? 3.8f : 3.2f) * pulse, tint, 0.48f);
            shine(at, 16.0f, tint, 1.6f * pulse, 90.0f);
        }
        circle(0, at, 22.0f + 2.0f * pulse, 1.6f, tint, full ? 0.35f : 0.67f, 4, c.age * 1.6f);
        // It rocks, so that its sides show.
        const Basis rock = Basis(Vector3(1, 0, 0), 0.30f * std::sin(c.age * 1.3f)) * Basis(Vector3(0, 0, 1), 0.30f * std::cos(c.age * 1.1f));
        model("crate", {rock, place(at)}, 0.0f, tint);
        write(1, std::format("L{}", std::clamp(c.part.level, 1, kMaxItemLevel)), at + Vec2{0.0f, 27.0f}, 1.7f, tint, 1.0f);
    }
}

void ShooterFlight::paint_dock() {
    const auto& dock = world()->dock_beacon();
    if (!dock) {
        return;
    }
    const World::DockBeacon& b = *dock;
    const Vec2 at = b.pos + Vec2{0.0f, std::sin(b.age * 2.2f) * 2.0f};
    const float pulse = 0.88f + 0.12f * std::sin(b.age * 4.2f);
    const Tint accent = b.after_boss ? Tint{0.455f, 0.949f, 0.651f} : Tint{0.329f, 0.878f, 0.831f};
    glow(0, at, 115.0f * pulse, accent, 0.28f);
    model("dock", pose(at, 0.0f, 0.06f * std::sin(b.age * 0.9f), 0.06f * std::cos(b.age * 0.7f), 1.0f, 0.0f), 0.0f, accent);
    glow(1, at, 35.0f * pulse, accent, 0.34f);
    shine(at, 20.0f, accent, 2.2f * pulse, 130.0f);
    constexpr std::array<Vec2, 4> kPylons{{{0.0f, -36.2f}, {36.2f, 0.0f}, {0.0f, 36.2f}, {-36.2f, 0.0f}}};
    for (std::size_t i = 0; i < kPylons.size(); ++i) {
        const float wave = 0.5f + 0.5f * std::sin(b.age * 3.0f - static_cast<float>(i) * kPi * 0.5f);
        glow(1, at + kPylons[i], 17.0f + 17.0f * wave * wave, {1.0f, 0.80f, 0.36f}, 0.25f + 0.45f * wave * wave);
    }
    const auto sign = [&](std::string_view words, float y, float pixel, Tint tint) {
        const Vec2 size{(static_cast<float>(words.size()) * 6.0f - 1.0f) * pixel + 16.0f, 7.0f * pixel + 8.0f};
        box(1, {at.x, y}, size + Vec2{2.0f, 2.0f}, 0.0f, accent, 0.7f);
        box(1, {at.x, y}, size, 0.0f, {0.03f, 0.055f, 0.085f}, 1.0f);
        write(1, words, {at.x, y}, pixel, tint, 1.0f);
    };
    sign("TRADER DOCK", at.y - 58.0f, 1.4f, {1.0f, 0.87f, 0.57f});
    sign(b.after_boss ? "EXTRACT" : "FLY IN", at.y + 55.0f, 1.15f, accent);
}

// ---------------------------------------------------------------- under the ships

void ShooterFlight::paint_mission_ground() {
    const MissionState& m = *world()->mission();
    const auto time = static_cast<float>(clock_);
    if (m.spec->show) {
        paint_show(m);
    }
    if (m.spec->overdrive.points > 0) {
        // The depot's racks, dark enough that nobody takes them for something to shoot at.
        constexpr float kEvery = 250.0f;
        const float down = m.overdrive.age * 34.0f + 160.0f;
        const int newest = static_cast<int>(std::floor(down / kEvery));
        for (int i = newest; i > newest - 6 && i >= 0; --i) {
            const Vec2 at{i % 2 == 0 ? 92.0f : World::kWidth - 92.0f, down - static_cast<float>(i) * kEvery - 110.0f};
            const float turn = (i % 3 == 0 ? -5.0f : (i % 3 == 1 ? 4.0f : 1.5f)) + 1.2f * std::sin(m.overdrive.age * 0.6f + static_cast<float>(i));
            model("depot_rack", pose(at, turn * kDegToRad, 0.0f, 0.0f, 0.86f, -70.0f), 0.0f, shade(0.5f), 0.25f);
        }
    }
    if (m.roll_plan() != nullptr) {
        paint_wrecks(m);
    }
    if (m.weld_plan() != nullptr) {
        paint_yard(m);
        paint_welder(m);
    } else if (m.spec->kind == MissionKind::Defend) {
        const bool stands = m.station.hp > 0;
        const float flash = stands && m.station.flash > 0.0f ? 0.55f * m.station.flash / Station::kFlashSeconds : 0.0f;
        model("station_perch", pose({World::kWidth * 0.5f, World::kHeight - 36.0f}, 0.0f, 0.0f, 0.0f, 1.0f, -8.0f), flash, stands ? Tint{} : shade(0.32f), stands ? 1.0f : 0.0f);
        paint_station_guns(m);
    }
    if (m.spec->kind == MissionKind::Race) {
        paint_lane(m);
    }
    for (const HoldRing& ring : m.rings) {
        if (ring.towed && m.hauler) {
            const Vec2 hook = m.hauler->hook();
            const Vec2 end = ring.pos - (ring.pos - hook).normalized() * 70.0f;
            line(0, hook, end, 5.0f, kDark, 1.0f);
            line(0, hook, end, 2.4f, {0.55f, 0.56f, 0.6f}, 1.0f);
        }
        const float filled = ring.full ? 1.0f : std::clamp(ring.held / ring.need, 0.0f, 1.0f);
        const Tint light = ring.full ? Tint{0.4f, 0.95f, 0.55f} : Tint{1.0f, 0.66f, 0.3f};
        const float pulse = 0.5f + 0.5f * std::sin(time * 3.0f);
        glow(0, ring.pos, 130.0f, light, ring.full ? 0.2f : (ring.occupied ? 0.28f : 0.08f + 0.06f * pulse));
        // It rolls a little, like something afloat, and the collar with the fuel arms turns in it.
        const float roll = 0.07f * std::sin(ring.age * 0.9f);
        const float pitch = 0.07f * std::cos(ring.age * 0.7f);
        model("ring", pose(ring.pos, 0.0f, roll, pitch, 1.0f, 0.0f), 0.0f, {}, 1.0f, ring.full ? 2.0f : filled);
        model("ring_collar", pose(ring.pos, 0.0f, roll, pitch, 1.0f, 0.0f) * Transform3D(Basis(Vector3(0, 1, 0), -ring.turned * kDegToRad), Vector3()));
        if (ring.occupied || ring.full) {
            shine(ring.pos, 20.0f, light, ring.full ? 1.4f : 1.0f + pulse, 120.0f);
        }
    }
    if (m.hauler) {
        const Hauler& h = *m.hauler;
        const float flicker = 0.85f + 0.15f * std::sin(time * 37.0f);
        const Transform3D at = pose(h.pos, h.heading * kDegToRad, 0.0f, 0.0f, 1.0f, 0.0f);
        model("hauler", at, h.flash > 0.0f ? 0.55f * h.flash / Hauler::kFlashSeconds : 0.0f);
        for (const float x : {-23.0f, -7.0f, 7.0f, 23.0f}) {
            jet(at, {x, 74.0f}, 0.32f, 2.4f * flicker, {0.4f, 0.75f, 1.0f});
        }
        shine(h.pos - from_angle(h.heading * kDegToRad, 92.0f), 4.0f, {0.4f, 0.75f, 1.0f}, 2.0f, 110.0f);
        if (m.spec->kind == MissionKind::Catch) {
            ship_bar(h.pos + Vec2{0.0f, 46.0f}, 110.0f, static_cast<float>(h.hp) / static_cast<float>(Hauler::kHp));
        }
    }
}

void ShooterFlight::paint_station_guns(const MissionState& m) {
    const auto time = static_cast<float>(clock_);
    const bool dark = m.station.hp <= 0;
    const Station::Gun* const next = m.act > 0 && !dark ? m.station.mending() : nullptr;
    const auto breaker = [](const Enemy& e) { return e.kind == EnemyKind::Breaker && !e.dead; };
    const auto& enemies = world()->enemies();
    const bool lanes = !dark && std::ranges::any_of(enemies, breaker);
    for (const Station::Gun& gun : m.station.guns) {
        if (dark || (!gun.on() && gun.mended < 0.5f)) {
            model("perch_gun_wreck", pose(gun.pos, 0.0f, 0.0f, 0.0f, 1.0f, 8.0f), 0.0f, dark ? shade(0.35f) : Tint{});
        } else {
            const float lit = gun.on() ? 1.0f : 0.45f;  // whole again well before it has power
            model("perch_gun", pose(gun.pos, gun.facing, 0.0f, 0.0f, 1.0f, 8.0f), 0.0f, shade(lit), gun.on() ? 1.0f : 0.1f);
        }
        if (gun.on() && !dark) {
            glow(1, gun.pos, 17.0f, {0.3f, 1.0f, 0.55f}, 0.3f);
            if (gun.flash > 0.0f) {
                const float left = std::min(gun.flash / 0.1f, 1.0f);
                const Vec2 muzzle = gun.pos + from_angle(gun.facing, 24.0f);
                glow(1, muzzle, 38.0f, {1.0f, 0.8f, 0.4f}, left);
                shine(muzzle, 14.0f, {1.0f, 0.8f, 0.4f}, 3.0f * left, 80.0f);
            }
        }
        if (lanes && gun.on() && !gun.held) {
            // Where to lead a breaker: chevrons running up from each gun that works, bright while it has one in its sights.
            const bool caught = std::ranges::any_of(enemies, [&](const Enemy& e) { return breaker(e) && e.targetable() && std::abs(e.pos.x - gun.pos.x) <= Station::Gun::kBreakerLane; });
            const float bottom = gun.pos.y - 40.0f;
            const float top = World::kBreakerLine + 60.0f;
            for (float up = wrap(time * 90.0f, 56.0f); up < bottom - top; up += 56.0f) {
                chevron(0, {gun.pos.x, bottom - up}, {0.0f, -1.0f}, 12.0f, 9.0f, 3.0f, {0.4f, 1.0f, 0.6f},
                        std::min({up / 60.0f, (bottom - top - up) / 60.0f, 1.0f}) * (caught ? 0.55f : 0.2f));
            }
        }
        if (&gun == next) {
            // Wren at work: the flicker of the welding, and how far along it is.
            if (!gun.held) {
                weld(gun.pos + Vec2{7.0f, -4.0f}, 1.0f);
            }
            gauge(gun.pos + Vec2{0.0f, 20.0f}, {42.0f, 4.0f}, gun.mended, gun.held ? kBad : Tint{0.47f, 0.84f, 1.0f});
        }
    }
}

void ShooterFlight::weld(Vec2 at, float size) {
    const auto time = static_cast<float>(clock_);
    const float flicker = std::max(std::sin(time * 61.0f) * std::sin(time * 23.0f), 0.0f);
    glow(1, at, (20.0f + 20.0f * flicker) * size, {0.55f, 0.82f, 1.0f}, 0.4f + 0.6f * flicker);
    glow(1, at, 11.0f * size, {}, 0.5f + 0.5f * flicker);
    shine(at, 12.0f, {0.6f, 0.85f, 1.0f}, (1.0f + 5.0f * flicker) * size, 90.0f);
}

void ShooterFlight::chevron(int layer, Vec2 tip, Vec2 way, float half, float deep, float width, Tint tint, float alpha) {
    const Vec2 across{-way.y, way.x};
    line(layer, tip - way * deep + across * half, tip, width, tint, alpha);
    line(layer, tip - way * deep - across * half, tip, width, tint, alpha);
}

void ShooterFlight::paint_show(const MissionState& m) {
    const auto time = static_cast<float>(clock_);
    constexpr float kScale = 0.86f;
    constexpr float kLong = 150.0f * kScale;
    const float scroll = wrap(m.show_time * 46.0f, kLong);
    for (float y = scroll - kLong; y < World::kHeight + kLong; y += kLong) {
        const Vec2 at{84.0f * kScale * 0.5f - 6.0f, y + kLong * 0.5f};
        model("lap_stand_left", pose(at, 0.0f, 0.0f, 0.0f, kScale, -14.0f), 0.0f, shade(0.6f), 0.5f);
        model("lap_stand_right", pose({World::kWidth - at.x, at.y}, 0.0f, 0.0f, 0.0f, kScale, -14.0f), 0.0f, shade(0.6f), 0.5f);
    }
    for (int i = 0; i < 12; ++i) {  // cameras going off in the crowd
        const float n = static_cast<float>(i);
        const float beat = time * 0.9f + n * 0.37f;
        if (const float glint = 1.0f - wrap(beat, 1.0f) * 6.0f; glint > 0.0f) {
            const float x = 8.0f + 46.0f * wrap(std::floor(beat) * 0.7548f + n * 0.11f, 1.0f);
            glow(1, {i % 2 == 0 ? x : World::kWidth - x, wrap(std::floor(beat) * 0.618034f + n * 0.3819f, 1.0f) * World::kHeight}, 22.0f, {}, 0.8f * glint);
        }
    }
    if (const auto at = m.flyby()) {
        // Kane going by, far enough below that nothing reaches him.
        glow(0, *at, 210.0f, {1.0f, 0.75f, 0.35f}, 0.25f);
        model("boss_victory", pose(*at, kPi, 0.25f * std::sin(m.show_time * 5.0f), 0.0f, 1.0f, -90.0f), 0.0f, shade(0.85f));
    }
}

void ShooterFlight::paint_show_lights(const MissionState& m) {
    const auto time = static_cast<float>(clock_);
    for (const ShowLight& light : m.lights) {
        if (light.lit()) {
            const float k = std::clamp(light.held / ShowLight::kHoldSeconds, 0.0f, 1.0f);
            const Tint c{1.0f, 0.86f - 0.55f * k, 0.5f - 0.3f * k};
            cone(0, light.pos, light.pool, ShowLight::kPool * 0.94f, c, 0.30f);
            disc(0, light.pool, ShowLight::kPool, c, 0.10f + 0.14f * k);
            circle(0, light.pool, ShowLight::kPool, 2.0f, c, 0.55f + 0.4f * k);
            if (k > 0.0f) {  // it closes in on the middle for as long as the ship is in it
                circle(0, light.pool, ShowLight::kPool * std::clamp(1.0f - k, 0.03f, 1.0f), 2.5f, {1.0f, 0.9f, 0.8f}, 0.9f);
            }
            shine(light.pool, 60.0f, c, 4.0f, 130.0f);
        }
        const float dim = light.lit() || light.leaving || !light.there() ? 1.0f : 0.5f;
        model("lap_light", pose(light.pos, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f), light.flash > 0.0f ? 0.7f * light.flash / ShowLight::kFlashSeconds : 0.0f, shade(dim), dim);
        if (dim == 1.0f) {
            glow(1, light.pos + Vec2{0.0f, -4.0f}, 58.0f + 5.0f * std::sin(time * 9.0f + light.home.y), {1.0f, 0.86f, 0.55f}, 0.7f);
        }
        if (!light.leaving && light.age >= ShowLight::kArriveSeconds * 0.6f) {
            ship_bar(light.pos + Vec2{0.0f, 30.0f}, 44.0f, light.hp / std::max(light.max_hp, 1.0f));
        }
    }
}

// ---------------------------------------------------------------- the lane

void ShooterFlight::paint_lane(const MissionState& m) {
    const auto time = static_cast<float>(clock_);
    const Lane& lane = m.lane;
    // Dust going by, near and far: the faster the lane, the longer and brighter.
    const float fast = std::clamp((lane.speed - Lane::kSlowest) / (Lane::kFastest - Lane::kSlowest), 0.0f, 1.0f) * (1.0f - std::min(lane.drag / Lane::kCrashSeconds, 1.0f));
    for (int i = 0; i < 60; ++i) {
        const float n = static_cast<float>(i);
        const float depth = 0.4f + 0.6f * wrap(n * 0.754878f, 1.0f);
        const float length = (30.0f + 150.0f * fast) * depth;
        const float span = World::kHeight + 400.0f;
        const float y = wrap(n * 0.569840f * span + lane.travelled * 1.5f * depth, span) - 300.0f;
        streak(0, {(wrap(n * 0.618034f, 1.0f) * 1.3f - 0.15f) * World::kWidth, y + length * 0.5f}, {3.0f * depth, length}, {0.72f, 0.74f, 0.9f}, (0.16f + 0.5f * fast) * depth,
               -130.0f + 150.0f * depth);
    }
    if (m.last_leg() && m.heat() != nullptr) {
        if (const float y = lane.mast_y(m.spec->lane.back()); y >= -90.0f) {
            const float lit = m.outcome == MissionState::Outcome::Won ? 0.42f : 0.8f;  // dark once it is won
            model("mast", pose({World::kWidth * 0.5f, y}, 0.0f, 0.0f, 0.0f, 1.0f, -10.0f), 0.0f, shade(lit), lit > 0.5f ? 1.0f : 0.1f);
        }
    }
    for (const LaneThing& t : lane.things) {
        if (!t.gone) {
            paint_lane_thing(t);
        }
    }
    if (m.heat() != nullptr && m.outcome == MissionState::Outcome::Flying) {
        if (const Wingman* tanaka = m.wingman(Wing::Tanaka); tanaka != nullptr && m.lane.pace() > 0.2f) {
            // Her wake, for as far as there is something to be had from it.
            for (int i = 0; i < 9; ++i) {
                const float down = wrap(static_cast<float>(i) / 9.0f + time * 1.5f, 1.0f);
                const float a = (0.34f + 0.5f * lane.wake) * (1.0f - down) * std::min(down * 6.0f, 1.0f);
                const Vec2 at = tanaka->pos + Vec2{0.0f, BeaconRace::kWakeNear + (BeaconRace::kWakeFar - BeaconRace::kWakeNear) * down};
                const float half = 11.0f + (BeaconRace::kWakeHalf - 11.0f) * down;
                line(0, at + Vec2{-half, 9.0f}, at + Vec2{-half * 0.45f, 0.0f}, 2.4f, {0.5f, 0.9f, 1.0f}, a);
                line(0, at + Vec2{half, 9.0f}, at + Vec2{half * 0.45f, 0.0f}, 2.4f, {0.5f, 0.9f, 1.0f}, a);
            }
        }
        if (m.race.warning > 0.0f && std::fmod(time * 6.0f, 1.0f) < 0.6f) {  // a messenger is about to come by from below
            const Vec2 at{m.race.runner_x, World::kHeight - 74.0f};
            glow(1, at, 58.0f, {1.0f, 0.35f, 0.2f}, 0.6f);
            for (const float y : {0.0f, 11.0f}) {
                chevron(1, at + Vec2{0.0f, y - 6.0f}, {0.0f, -1.0f}, 12.0f, 12.0f, 4.0f, {1.0f, 0.4f, 0.25f}, 1.0f);
            }
        }
    }
    if (m.doors()) {
        if (const float y = lane.door_y(m.spec->lane.back()); y > -60.0f) {
            // Shut behind the ship once it is through.
            const float after = std::clamp((m.won_age() - 0.85f) / 0.35f, 0.0f, 1.0f);
            const float half = lane.door_gap(m.clock) * 0.5f * (1.0f - after);
            const Vec2 middle{World::kWidth * 0.5f, y};
            model("lane_door_left", pose(middle - Vec2{half + 160.0f, 0.0f}, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f));
            model("lane_door_right", pose(middle + Vec2{half + 160.0f, 0.0f}, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f));
            const float blink = 0.5f + 0.5f * std::sin(time * 9.0f);
            for (const float side : {-1.0f, 1.0f}) {
                const Vec2 lamp = middle + Vec2{side * (half + 21.0f), 0.0f};
                glow(1, lamp, 62.0f, {1.0f, 0.35f, 0.15f}, 0.7f * blink);
                shine(lamp, 16.0f, {1.0f, 0.35f, 0.15f}, 3.0f * blink, 120.0f);
            }
        }
    }
    for (const Lane::Note& n : lane.notes) {
        write(1, std::format("{:+}", n.seconds), n.pos, (n.hers ? 1.7f : 2.6f) * 1.25f, n.seconds < 0 ? Tint{1.0f, 0.43f, 0.35f} : n.hers ? Tint{1.0f, 0.84f, 0.39f} : Tint{0.59f, 1.0f, 0.71f},
              std::clamp((Lane::Note::kSeconds - n.age) / 0.4f, 0.0f, 1.0f));
    }
}

void ShooterFlight::paint_lane_thing(const LaneThing& t) {
    const auto time = static_cast<float>(clock_);
    const float flash = t.flash > 0.0f ? 0.7f * t.flash / LaneThing::kFlashSeconds : 0.0f;
    const Transform3D flat = pose(t.pos, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
    switch (t.kind) {
        case LaneThing::Kind::Gate: {
            const Tint light = t.passed ? Tint{0.35f, 1.0f, 0.55f} : (t.missed ? Tint{0.9f, 0.2f, 0.15f} : Tint{1.0f, 0.75f, 0.25f});
            const Vec2 left = t.pos - Vec2{LaneThing::kGateHalf, 0.0f};
            const Vec2 right = t.pos + Vec2{LaneThing::kGateHalf, 0.0f};
            const float on = t.missed ? 0.25f : 0.75f + 0.25f * std::sin(time * 6.0f);
            line(0, left, right, 9.0f, light, 0.16f * on);
            line(0, left, right, 2.2f, light, 0.7f * on);
            if (!t.passed && !t.missed) {
                for (const float side : {-1.0f, 1.0f}) {
                    for (int i = 0; i < 3; ++i) {  // they run towards the middle
                        const float along = wrap(time * 0.9f + static_cast<float>(i) / 3.0f, 1.0f);
                        chevron(0, t.pos + Vec2{side * (LaneThing::kGateHalf - 18.0f - 44.0f * along), 0.0f}, {-side, 0.0f}, 7.0f, 6.0f, 2.6f, light, 0.9f * (1.0f - along));
                    }
                }
            }
            for (const Vec2 post : {left, right}) {
                model("lane_post", pose(post, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f));
                glow(1, post, 36.0f, light, 0.8f * on);
                shine(post, 16.0f, light, 2.0f * on, 80.0f);
            }
            return;
        }
        case LaneThing::Kind::Beacon: {
            // It calls: rings go out from it, and its lamp goes round.
            const float beat = wrap(time * 0.8f + t.anchor_x * 0.013f, 1.0f);
            circle(0, t.pos, 18.0f + 34.0f * beat, 2.0f, {1.0f, 0.42f, 0.28f}, 0.55f * (1.0f - beat));
            model("beacon", pose(t.pos, time * 0.8f, 0.12f * std::sin(time * 1.3f + t.anchor_x), 0.12f * std::cos(time + t.anchor_x), 1.0f, 0.0f), flash);
            const float blink = 0.55f + 0.45f * std::sin(time * 8.0f + t.anchor_x);
            glow(1, t.pos, 62.0f + 19.0f * blink, {1.0f, 0.32f, 0.2f}, 0.35f + 0.3f * blink);
            shine(t.pos, 20.0f, {1.0f, 0.32f, 0.2f}, 2.5f * blink, 90.0f);
            if (t.hp < LaneThing::kBeaconHp) {
                ship_bar(t.pos + Vec2{0.0f, 32.0f}, 38.0f, t.hp / LaneThing::kBeaconHp);
            }
            return;
        }
        case LaneThing::Kind::Lamp:
            model(t.open() ? "mast_lamp_open" : "mast_lamp_shut", flat, flash);
            if (t.open()) {
                const float pulse = 0.5f + 0.5f * std::sin(time * 7.0f + t.anchor_x);
                glow(1, t.pos, 100.0f, {1.0f, 0.72f, 0.34f}, 0.45f + 0.15f * pulse);
                circle(1, t.pos, 30.0f + 2.0f * pulse, 2.0f, {1.0f, 0.85f, 0.5f}, 0.8f);
                shine(t.pos, 24.0f, {1.0f, 0.72f, 0.34f}, 3.0f, 120.0f);
            }
            ship_bar(t.pos + Vec2{0.0f, 36.0f}, 44.0f, t.hp / LaneThing::kLampHp);
            return;
        case LaneThing::Kind::Runner: {
            const float flicker = 0.85f + 0.15f * std::sin(time * 51.0f);
            const Transform3D at = pose(t.pos, 0.0f, std::clamp(t.angle / 26.0f, -1.0f, 1.0f) * 0.75f, 0.0f, 1.0f, 0.0f);
            model("runner", at, flash);
            jet(at, {0.0f, 24.0f}, 0.34f, 3.2f * flicker, {1.0f, 0.6f, 0.25f}, 1.3f);
            shine(t.pos + Vec2{0.0f, 34.0f}, 5.0f, {1.0f, 0.55f, 0.25f}, 2.2f, 80.0f);
            glow(1, t.pos + Vec2{0.0f, 13.0f}, 38.0f, {1.0f, 0.25f, 0.2f}, std::fmod(time * 4.0f, 1.0f) < 0.5f ? 1.0f : 0.25f);
            ship_bar(t.pos + Vec2{0.0f, -34.0f}, 42.0f, t.hp / LaneThing::kRunnerHp);
            return;
        }
        case LaneThing::Kind::Barrier: model("lane_barrier", pose(t.pos, t.angle * kDegToRad, 0.0f, 0.0f, 1.0f, 0.0f), flash); return;
        case LaneThing::Kind::Poster: model("lane_poster", pose(t.pos, t.angle * kDegToRad, 0.0f, 0.0f, 1.0f, 0.0f), flash); return;
        case LaneThing::Kind::Wreck: {
            const std::string_view name = t.radius > 40.0f ? "lane_wreck_a" : (t.radius > 25.0f ? "lane_wreck_b" : "lane_wreck_c");
            Transform3D at = pose(t.pos, t.angle * kDegToRad, 0.0f, 0.0f, 1.0f, 0.0f);
            at.basis = Basis(Vector3(1, 0, 0), 0.5f * std::sin(time * 0.7f + t.anchor_x)) * at.basis;
            model(name, at, flash);
            return;
        }
    }
}

// ---------------------------------------------------------------- Roll Call

void ShooterFlight::paint_wrecks(const MissionState& m) {
    // What the recorders came out of: one wreck after another drifts by, far below.
    constexpr float kEvery = 190.0f;
    constexpr std::array<std::string_view, 5> kWrecks{"lane_wreck_b", "lane_wreck_c", "lane_wreck_a", "lane_wreck_c", "lane_wreck_b"};
    const float down = m.roll.age * 30.0f + 620.0f;
    const int newest = static_cast<int>(std::floor(down / kEvery));
    for (int i = newest; i > newest - 7 && i >= 0; --i) {
        const float n = static_cast<float>(i);
        const Vec2 at{60.0f + wrap(n * 0.618034f + 0.2f, 1.0f) * (World::kWidth - 120.0f), down - n * kEvery - 130.0f};
        const float turns = n * 0.37f + m.roll.age * (0.018f + 0.006f * static_cast<float>(i % 3)) * (i % 2 == 0 ? 1.0f : -1.0f);
        const Tint paint = kPaint[static_cast<std::size_t>(i % RollCall::kSquadrons)];
        model(kWrecks[static_cast<std::size_t>(i) % kWrecks.size()], tumbling(at, turns, 1.1f, -140.0f, static_cast<std::uint32_t>(i) * 7U), 0.0f,
              {0.10f + 0.10f * paint.r, 0.10f + 0.10f * paint.g, 0.12f + 0.10f * paint.b}, 0.0f);
    }
    if (!m.roll.scow) {
        return;
    }
    const Scow& s = *m.roll.scow;
    if (s.pos.y < -80.0f) {
        return;
    }
    const auto time = static_cast<float>(clock_);
    const float rattle = s.flash > 0.0f ? 1.5f * std::sin(time * 90.0f) : 0.0f;
    const Transform3D at = pose(s.pos + Vec2{rattle, 0.0f}, kPi, 0.0f, 0.0f, 1.0f, 0.0f);
    model("scow", at, s.flash > 0.0f ? 0.3f * s.flash / Scow::kFlashSeconds : 0.0f);
    for (const float x : {-34.0f, 34.0f}) {
        jet(at, {x, 38.0f}, 0.42f, 2.2f * (0.85f + 0.15f * std::sin(time * 37.0f)), {1.0f, 0.55f, 0.2f});
    }
    shine(s.pos + Vec2{0.0f, -52.0f}, 6.0f, {1.0f, 0.55f, 0.2f}, 1.8f, 110.0f);
}

void ShooterFlight::recorder(RecorderKind kind, int squadron, Vec2 at, float turns, float scale, float pale, std::uint32_t own) {
    const Tint paint = kind == RecorderKind::Kane ? Tint{0.85f, 0.95f, 1.0f} : kPaint[static_cast<std::size_t>(squadron)];
    const auto toned = [&](float c) { return pale < 0.0f ? c * (1.0f + pale) : c + (1.0f - c) * pale; };
    const Tint tint{toned(paint.r), toned(paint.g), toned(paint.b)};
    model(kRecorders[static_cast<std::size_t>(kind)], tumbling(at, turns, scale, 0.0f, own), 0.0f, {shade(tint.r).r, shade(tint.g).r, shade(tint.b).r});
}

void ShooterFlight::paint_recorders(const MissionState& m) {
    const auto time = static_cast<float>(clock_);
    std::uint32_t own = 0;
    for (const Recorder& d : m.roll.recorders) {
        own = static_cast<std::uint32_t>(std::abs(d.anchor_x) * 97.0f) + static_cast<std::uint32_t>(d.squadron) * 13U;
        const Tint paint = kPaint[static_cast<std::size_t>(d.squadron)];
        if (d.pieces > 1) {
            // One in the middle and the others round it, twisted to and fro until the strap gives.
            const bool about_to = d.age > Recorder::kStrapSeconds * 0.62f;
            const float warn = about_to ? 0.5f + 0.5f * std::sin(time * 26.0f) : 0.0f;
            glow(0, d.pos, 94.0f, about_to ? Tint{1.0f, 0.5f, 0.3f} : paint, 0.35f + 0.35f * warn);
            const float out = 15.0f + 2.5f * d.age / Recorder::kStrapSeconds;
            const float turn = d.age * 22.0f + d.strain() * 1.6f;
            for (int i = 1; i <= d.pieces; ++i) {
                const bool middle = i == d.pieces && d.pieces > 2;  // two of them hang side by side
                const float at = (turn + 360.0f * static_cast<float>(i) / static_cast<float>(d.pieces > 2 ? d.pieces - 1 : 2)) * kDegToRad;
                recorder(static_cast<RecorderKind>(i % 3), d.squadron, middle ? d.pos : d.pos + rotated({0.0f, -out}, at), at / (2.0f * kPi) + 0.12f * static_cast<float>(i), 1.05f,
                         i % 2 == 1 ? 0.35f : 0.0f, own + static_cast<std::uint32_t>(i));
            }
            circle(1, d.pos, out + 8.0f, 2.2f, about_to ? Tint{1.0f, 0.75f - 0.4f * warn, 0.4f} : Tint{0.62f, 0.64f, 0.70f}, 0.88f);  // the strap
            continue;
        }
        const bool last = d.kind == RecorderKind::Kane;
        const bool ninth = d.squadron == RollCall::kSquadrons - 1;
        const float pulse = 0.8f + 0.2f * std::sin(time * 7.0f + d.anchor_x);
        glow(0, d.pos, last ? 100.0f * pulse : 60.0f, last ? Tint{1.0f, 0.85f, 0.5f} : paint, last ? 0.6f : (ninth ? 0.5f : 0.34f));
        recorder(d.kind, d.squadron, d.pos, d.age * (last ? 0.12f : 0.55f) + d.spin * d.age / 720.0f, last ? 1.45f : 1.2f, d.cracked ? -0.35f : 0.0f, own);
        shine(d.pos, 14.0f, last ? Tint{1.0f, 0.85f, 0.5f} : paint, last ? 2.5f : 1.0f, 60.0f);
    }
    for (const Parcel& t : m.parcels) {
        const float tick = 0.5f + 0.5f * std::sin(time * 11.0f);
        glow(0, t.pos, 62.0f, {1.0f, 0.3f, 0.2f}, 0.25f + 0.4f * tick);
        model("scrap_mine", tumbling(t.pos, t.age * 0.16f, 1.0f, 0.0f, static_cast<std::uint32_t>(std::abs(t.anchor_x) * 31.0f)));
        shine(t.pos, 14.0f, {1.0f, 0.3f, 0.2f}, 1.5f * tick, 60.0f);
    }
}

// ---------------------------------------------------------------- among the ships

void ShooterFlight::paint_traffic() {
    const World& w = *world();
    const MissionState& m = *w.mission();
    const auto time = static_cast<float>(clock_);
    paint_patches(m, false);
    if (const Overdrive& a = m.overdrive; a.burn > 0.0f && w.player().alive()) {
        // Sparks off the hot barrels, blown back past the ship.
        const float fade = std::min(a.burn / 0.8f, 1.0f) * a.sweep;
        for (int i = 0; i < 26; ++i) {
            const float n = static_cast<float>(i);
            const float life = 0.35f + 0.35f * wrap(n * 0.618034f, 1.0f);
            const float t = wrap(a.lit / life + wrap(n * 0.754878f, 1.0f), 1.0f);
            const float side = i % 2 == 0 ? 1.0f : -1.0f;
            const Vec2 local{side * (10.0f + (14.0f + 40.0f * wrap(n * 0.569840f, 1.0f)) * t), -20.0f + 95.0f * t * t + 20.0f * t};
            const Vec2 at = w.player().position();
            const float facing = w.player().facing();
            line(1, at + rotated(local, facing), at + rotated(local + Vec2{side * 2.0f, 9.0f + 8.0f * t}, facing), 2.2f * (1.0f - 0.6f * t), {1.0f, 0.85f - 0.45f * t, 0.45f - 0.35f * t},
                 0.9f * fade * (1.0f - t));
        }
        glow(1, w.player().position(), 86.0f + 10.0f * std::sin(time * 18.0f), {1.0f, 0.78f, 0.3f}, 0.4f * std::min(a.burn / 0.5f, 1.0f) * a.sweep);
        shine(w.player().position(), 20.0f, {1.0f, 0.7f, 0.3f}, 2.5f * fade, 110.0f);
    }
    if (m.weld_plan() != nullptr) {
        paint_loose_parts(m);
    }
    for (const Courier& r : m.couriers) {
        const Transform3D at = pose(r.pos, r.direction > 0.0f ? kPi * 0.5f : -kPi * 0.5f, 0.10f * std::sin(time * 2.0f + r.pos.y), 0.0f, 1.0f, 0.0f);
        model("van", at, r.flash > 0.0f ? 0.6f * r.flash / Courier::kFlashSeconds : 0.0f);
        for (const float side : {-5.0f, 5.0f}) {
            jet(at, {side, 25.0f}, 0.2f, 1.7f * (0.85f + 0.15f * std::sin(time * 37.0f + r.pos.y)), {0.4f, 0.75f, 1.0f});
        }
        if (r.hp < Courier::kHp) {
            ship_bar(r.pos + Vec2{0.0f, 26.0f}, 44.0f, static_cast<float>(r.hp) / static_cast<float>(Courier::kHp));
        }
    }
    if (m.roll_plan() != nullptr) {
        paint_recorders(m);
        return;
    }
    for (const Parcel& t : m.parcels) {
        const auto own = static_cast<std::uint32_t>(std::abs(t.anchor_x) * 31.0f);
        if (t.gift) {
            model("gift", pose(t.pos, std::sin(t.age * 3.0f) * 0.3f, 0.35f * std::sin(t.age * 2.1f), 0.35f * std::cos(t.age * 1.7f), 1.15f, 0.0f));
            glow(0, t.pos, 52.0f, {1.0f, 0.35f, 0.3f}, 0.25f + 0.15f * std::sin(t.age * 6.0f));
            continue;
        }
        model("parcel", tumbling(t.pos, t.age * 0.39f, 1.15f, 0.0f, own));
        glow(0, t.pos, 42.0f, {1.0f, 0.8f, 0.45f}, 0.22f);
        if (t.fuse > 0.0f) {
            // On fire, and more so as it burns down.
            const float left = t.fuse / Parcel::kBurnSeconds;
            const float lick = 0.8f + 0.2f * std::sin(time * 31.0f + t.anchor_x);
            glow(1, t.pos + Vec2{0.0f, -6.0f}, 24.0f * (2.2f - 0.8f * left) * lick, {1.0f, 0.45f, 0.1f}, 0.95f - 0.35f * left);
            glow(1, t.pos + Vec2{0.0f, -16.0f}, 26.0f * lick, {1.0f, 0.75f, 0.3f}, 0.7f);
            shine(t.pos, 12.0f, {1.0f, 0.5f, 0.15f}, 2.5f * lick, 80.0f);
        }
    }
}

void ShooterFlight::paint_patches(const MissionState& m, bool stuck) {
    for (const Patch& p : m.patches) {
        if ((p.stuck > 0.0f) != stuck) {
            continue;
        }
        const float grow = std::min(0.4f + p.age * 3.0f, 1.0f);
        // In the air it wobbles like a tossed plate; on the nose it lies over the ship.
        const float wobble = stuck ? 0.0f : 0.5f;
        const Transform3D at = pose(p.pos, p.turn * kDegToRad, wobble * std::sin(p.age * 4.0f), wobble * std::cos(p.age * 3.1f), grow, stuck ? 9.0f : 0.0f);
        model("armour_patch", at, p.flash > 0.0f ? 0.5f : 0.0f);
        static constexpr std::array<Vec2, 6> kHoles{Vec2{12.0f, -17.0f}, Vec2{-14.0f, 4.0f}, Vec2{4.0f, 9.0f}, Vec2{-8.0f, -18.0f}, Vec2{16.0f, 2.0f}, Vec2{-1.0f, -6.0f}};
        const int holes = std::min(static_cast<int>((1.0f - p.hp / p.max_hp) * static_cast<float>(kHoles.size() + 1)), static_cast<int>(kHoles.size()));
        for (int i = 0; i < holes; ++i) {  // the more, the less is left of it
            const Vec2 hole = p.pos + rotated(kHoles[static_cast<std::size_t>(i)] * grow, p.turn * kDegToRad);
            disc(1, hole, 5.6f * grow, {0.35f, 0.16f, 0.05f}, 1.0f);
            disc(1, hole, 3.8f * grow, {0.02f, 0.02f, 0.04f}, 1.0f);
        }
    }
}

void ShooterFlight::paint_sentries() {
    const auto time = static_cast<float>(clock_);
    const auto& enemies = world()->enemies();
    for (const Enemy& e : enemies) {
        if (e.kind != EnemyKind::Sentry || e.dead) {
            continue;
        }
        const bool red = e.phase < 0.0f;
        if (e.pos.y + 50.0f >= 217.0f) {  // under it: over it are its life bar and the radio
            write(1, red ? "SENTRY 1" : "SENTRY 2", e.pos + Vec2{0.0f, 56.0f}, 1.6f, red ? Tint{1.0f, 0.59f, 0.55f} : Tint{0.59f, 0.75f, 1.0f}, 0.92f);
        }
        if (e.quarrel == Enemy::Quarrel::None) {
            continue;
        }
        for (const Enemy& other : enemies) {
            if (other.kind != EnemyKind::Sentry || other.dead || other.phase == e.phase) {
                continue;
            }
            // What is about to be shot along, in dashes that run towards whoever it is meant for.
            const Vec2 way = other.pos - e.pos;
            const float length = way.length();
            const Vec2 along = way * (1.0f / std::max(length, 1.0f));
            for (float s = 34.0f + wrap(time * 160.0f, 26.0f); s < length - 30.0f; s += 26.0f) {
                line(0, e.pos + along * s, e.pos + along * std::min(s + 13.0f, length - 28.0f), 3.5f, {1.0f, 0.4f, 0.2f}, e.quarrel == Enemy::Quarrel::Firing ? 0.35f : 0.85f);
            }
        }
    }
}

// ---------------------------------------------------------------- Both Wings

void ShooterFlight::paint_yard(const MissionState& m) {
    const Welder& w = m.yard.wren;
    const auto time = static_cast<float>(clock_);
    const bool won = m.outcome == MissionState::Outcome::Won;
    const bool lost = m.outcome == MissionState::Outcome::Lost;
    // Won, the fifth ship lifts off: up the screen, not quite straight.
    const float t = won ? std::max(m.won_age() - 0.35f, 0.0f) : 0.0f;
    const float swing = std::min(t, 1.0f);
    const Vec2 at = Frame::kPos + Vec2{26.0f * std::sin(t * 3.1f) * swing, -165.0f * t * t};
    const float lean = won ? 5.0f * std::cos(t * 3.1f) * swing * kDegToRad : 0.0f;
    const float lit = won ? 0.95f : (lost ? 0.45f : 0.8f);
    const float lamps = lost ? 0.1f : 1.0f;
    model("station_perch", pose({World::kWidth * 0.5f, World::kHeight - 34.0f}, 0.0f, 0.0f, 0.0f, 1.0f, -60.0f), 0.0f, shade(lit * 0.7f), 0.5f * lamps);
    for (const float x : {-118.0f, 118.0f}) {  // the masts of the stand on its roof
        const Vec2 foot{Frame::kPos.x + x * 0.86f, World::kHeight - 58.0f};
        const Vec2 top{Frame::kPos.x + x, Frame::kPos.y + 92.0f};
        line(0, foot, top, 9.0f, kDark, 1.0f);
        line(0, foot, top, 5.5f, {0.30f * lit, 0.31f * lit, 0.36f * lit}, 1.0f);
        line(0, foot + Vec2{-1.2f, 0.0f}, top + Vec2{-1.2f, 0.0f}, 1.4f, {0.55f * lit, 0.56f * lit, 0.62f * lit}, 1.0f);
    }
    model("yard_stand", pose(Frame::kPos, 0.0f, 0.0f, 0.0f, 1.0f, -34.0f), 0.0f, shade(lit * 0.85f), lamps);
    const float up = won ? std::min(t * 30.0f, 12.0f) - 20.0f : -20.0f;  // below all that flies until then
    const Transform3D ship = pose(at, lean, lean * 1.5f, 0.0f, 1.0f, up);
    const float along = (static_cast<float>(w.seam) + w.welded) / static_cast<float>(Frame::kWing);
    for (const int side : {-1, 1}) {
        const float skin = std::clamp(side < 0 ? along : along - 1.0f, 0.0f, 1.0f);
        const bool left = side < 0;
        model(left ? "yard_ribs_left" : "yard_ribs_right", ship, 0.0f, shade(lit));
        if (skin > 0.0f) {
            // From the root out to where the torch is.
            const float out = Frame::kRoot + (Frame::kTip - Frame::kRoot) * skin;
            model(left ? "yard_wing_left" : "yard_wing_right", ship, 0.0f, shade(lit), 1.0f, skin < 1.0f ? out * kUnit : 1000.0f);
            if (skin < 1.0f) {  // the edge of the skin is still hot
                const Vec2 edge{at.x + out * static_cast<float>(side), at.y + 2.0f + (out - Frame::kRoot) * 0.12f};
                line(1, edge - Vec2{0.0f, 24.0f}, edge + Vec2{0.0f, 24.0f}, 2.0f, {1.0f, 0.6f, 0.25f}, 0.5f);
            }
        }
    }
    model("yard_hull", ship, 0.0f, shade(lit), lamps);
    if (won) {
        if (t > 0.0f) {
            const float flicker = 0.8f + 0.2f * std::sin(time * 47.0f);
            for (const float x : {-13.5f, 13.5f}) {
                jet(ship, {x, 80.0f}, 0.75f, 7.5f * flicker * std::min(t * 3.0f, 1.0f), {0.45f, 0.75f, 1.0f}, 1.5f);
                glow(0, at + Vec2{x, 92.0f}, 77.0f * flicker, {0.45f, 0.75f, 1.0f}, std::min(t * 3.0f, 0.95f));
            }
            shine(at + Vec2{0.0f, 100.0f}, 4.0f, {0.45f, 0.75f, 1.0f}, 7.0f * std::min(t * 3.0f, 1.0f), 220.0f);
        }
        return;
    }
    for (int i = 0; i < w.seam; ++i) {  // each finished seam keeps a lamp
        glow(0, Frame::seam(i), 11.0f, {0.35f, 1.0f, 0.6f}, 0.5f);
    }
    for (const Station::Gun& gun : m.station.guns) {
        if (gun.on() && gun.flash > 0.0f && !lost) {
            glow(1, gun.pos + from_angle(gun.facing, 30.0f), 36.0f, {1.0f, 0.8f, 0.4f}, std::min(gun.flash / 0.1f, 1.0f));
            shine(gun.pos + from_angle(gun.facing, 30.0f), 12.0f, {1.0f, 0.8f, 0.4f}, 3.0f, 80.0f);
        }
    }
}

void ShooterFlight::paint_welder(const MissionState& m) {
    if (m.outcome == MissionState::Outcome::Lost) {
        return;
    }
    const Welder& w = m.yard.wren;
    const auto time = static_cast<float>(clock_);
    const bool won = m.outcome == MissionState::Outcome::Won;
    // Down on the stand once it flies, waving.
    const Vec2 stands{Frame::kPos.x + 44.0f, World::kHeight - 190.0f};
    const float away = won ? std::clamp(m.won_age() / 0.8f, 0.0f, 1.0f) : 0.0f;
    const Vec2 at = w.pos + (stands - w.pos) * away + Vec2{0.0f, w.hide > 0.0f ? 9.0f : 1.5f * std::sin(time * 2.3f)};
    // Her line, which sags to the winch.
    const Vec2 rope = Vec2{Frame::kPos.x, Frame::kPos.y + 74.0f} - at;
    const Vec2 sag{rope.y * 0.10f, 16.0f};
    constexpr int kSteps = 10;
    const auto on_line = [&](float t) { return at + rope * t + sag * (4.0f * t * (1.0f - t)); };
    const Tint c = w.flash > 0.0f ? Tint{1.0f, 0.5f, 0.35f} : Tint{0.95f, 0.78f, 0.35f};
    for (int i = 0; i < kSteps; ++i) {
        const Vec2 a = on_line(static_cast<float>(i) / kSteps);
        const Vec2 b = on_line(static_cast<float>(i + 1) / kSteps);
        line(1, a, b, 3.4f, kDark, 0.8f);
        line(1, a, b, 1.6f, c, 0.92f);
    }
    if (won) {
        model("yard_wren", pose(at, 14.0f * std::sin(time * 11.0f) * kDegToRad, 0.0f, 0.0f, 1.0f, 12.0f));
        return;
    }
    const bool hiding = w.hide > 0.0f;
    if (!hiding) {  // so that she is easy to find under everything else
        glow(0, at, 72.0f, {0.4f, 0.8f, 1.0f}, 0.30f);
        circle(1, at, 25.0f, 1.6f, {0.55f, 0.9f, 1.0f}, 0.42f + 0.12f * std::sin(time * 4.0f));
    }
    const float turn = w.working ? 5.0f * std::sin(time * 1.7f) * kDegToRad : 0.0f;
    model("yard_wren", pose(at, turn, 0.2f * std::sin(time * 1.1f), 0.0f, 1.0f, hiding ? -14.0f : 12.0f), w.flash > 0.0f ? w.flash / 0.25f : 0.0f, shade(hiding ? 0.38f : 1.0f));
    if (w.working) {
        weld(at + Vec2{8.0f, -19.0f}, 1.0f);
    }
    gauge(at + Vec2{0.0f, 32.0f}, {42.0f, 4.0f}, std::clamp(w.welded, 0.0f, 1.0f), m.yard.cut ? kBad : hiding ? Tint{0.59f, 0.59f, 0.63f} : Tint{0.47f, 0.84f, 1.0f});
}

void ShooterFlight::paint_loose_parts(const MissionState& m) {
    const World& w = *world();
    const auto time = static_cast<float>(clock_);
    const auto part = [&](int kind, Vec2 at, float turn, float bright) {
        glow(0, at, 65.0f, {1.0f, 0.68f, 0.28f}, bright);
        model(kParts[static_cast<std::size_t>(kind)], pose(at, turn * kDegToRad, 0.4f * std::sin(time * 1.9f + static_cast<float>(kind)), 0.4f * std::cos(time * 1.5f), 1.15f, 0.0f));
    };
    for (const LoosePart& p : m.yard.loose) {
        part(p.kind, p.pos, p.spin * p.age, 0.42f + 0.18f * std::sin(time * 5.0f));
        if (p.free <= 0.0f && !m.yard.carried) {
            circle(1, p.pos, 25.0f + 2.0f * std::sin(time * 5.0f), 1.8f, {1.0f, 0.75f, 0.35f}, 0.65f);
        }
    }
    for (const Enemy& e : w.enemies()) {
        if (e.loot >= 0 && !e.dead) {
            const Vec2 under = e.pos + Vec2{3.0f * std::sin(time * 3.0f), 34.0f};
            line(0, e.pos, under, 2.0f, {0.75f, 0.75f, 0.8f}, 0.9f);
            part(e.loot, under, 12.0f * std::sin(time * 3.0f), 0.4f);
        }
    }
    if (m.yard.carried && w.player().alive()) {
        const LoosePart& p = *m.yard.carried;
        const Vec2 from = w.player().position();
        line(0, from + Vec2{0.0f, 14.0f}, p.pos, 3.4f, kDark, 0.9f);
        line(0, from + Vec2{0.0f, 14.0f}, p.pos, 1.6f, {0.8f, 0.82f, 0.88f}, 1.0f);
        part(p.kind, p.pos, 10.0f * std::sin(time * 2.0f), 0.3f);
        const Vec2 way = m.yard.wren.pos - from;  // which way to take it
        const float far = way.length();
        for (float d = 46.0f + wrap(time * 60.0f, 26.0f); d < far - 34.0f; d += 26.0f) {
            disc(1, from + way * (d / far), 2.6f, {0.55f, 0.9f, 1.0f}, 0.75f);
        }
    }
}

// ---------------------------------------------------------------- the bosses

void ShooterFlight::paint_boss_marks(const Boss& boss) {
    constexpr Tint kRed{1.0f, 0.3f, 0.2f};
    constexpr Tint kAmber{1.0f, 0.82f, 0.4f};
    const auto time = static_cast<float>(clock_);
    const auto fill = [&](float x, float y, float w, float h, Tint c, float a) { box(0, {x + w * 0.5f, y + h * 0.5f}, {w, h}, 0.0f, c, a); };
    if (boss.doing(BossMove::Lap)) {
        // The band its hull will sweep, and lamps running the way it is going to go.
        const float fade = boss.leg == 0 ? std::clamp(boss.step_time / 0.3f, 0.0f, 1.0f) : 0.5f;
        constexpr float kHalf = Boss::kHalfWidth;
        constexpr float kLeft = Boss::kLapMargin - kHalf;
        constexpr float kTop = Boss::kStationY - 72.0f;
        constexpr float kWide = World::kWidth - 2.0f * kLeft;
        constexpr float kTall = Boss::kLapBottom + 72.0f - kTop;
        fill(kLeft, kTop, kWide, 144.0f, kAmber, 0.09f * fade);
        fill(kLeft, kTop + kTall - 144.0f, kWide, 144.0f, kAmber, 0.09f * fade);
        fill(kLeft, kTop + 144.0f, 2.0f * kHalf, kTall - 288.0f, kAmber, 0.09f * fade);
        fill(kLeft + kWide - 2.0f * kHalf, kTop + 144.0f, 2.0f * kHalf, kTall - 288.0f, kAmber, 0.09f * fade);
        Vec2 from = boss.lap_point(Boss::kLapPoints);
        int lamp = 0;
        for (int leg = 1; leg <= Boss::kLapPoints; ++leg) {
            const Vec2 to = boss.lap_point(leg);
            const Vec2 way = (to - from).normalized();
            const float length = (to - from).length();
            for (float d = 0.0f; d < length; d += 36.0f, ++lamp) {
                if (leg >= boss.leg) {  // not flown yet
                    const float run = wrap(static_cast<float>(lamp) * 0.125f - time * 1.6f, 1.0f);
                    glow(0, from + way * d, 13.0f + 18.0f * run, {1.0f, 0.8f, 0.35f}, (0.25f + 0.75f * run) * fade);
                }
            }
            from = to;
        }
    }
    if (boss.dive_warning()) {
        const bool still = boss.step_time >= Boss::kDiveTrackSeconds;
        const Tint c = still ? kRed : kAmber;
        const float blink = still && std::fmod(boss.step_time, 0.16f) > 0.08f ? 0.6f : 1.0f;
        const float top = Boss::kStationY;
        fill(boss.dive_x - Boss::kHalfWidth, top, 2.0f * Boss::kHalfWidth, World::kHeight - top, c, (still ? 0.2f : 0.1f) * blink);
        for (const float x : {boss.dive_x - Boss::kHalfWidth, boss.dive_x + Boss::kHalfWidth}) {
            line(0, {x, top}, {x, World::kHeight}, 2.5f, c, 0.8f * blink);
        }
        for (float y = top + 90.0f + wrap(time * 260.0f, 130.0f); y < World::kHeight; y += 130.0f) {
            chevron(0, {boss.dive_x, y}, {0.0f, 1.0f}, 34.0f, 22.0f, 6.0f, c, 0.6f * blink);
        }
    }
    for (const Spotlight& s : boss.spotlights) {
        if (!s.lit()) {
            continue;
        }
        const float fade = std::clamp(s.age / 0.2f, 0.0f, 1.0f);
        const Tint c = s.locked() ? kRed : kAmber;
        cone(0, boss.pos + Vec2{0.0f, 40.0f}, s.pos, Spotlight::kRadius * 0.94f, c, 0.34f * fade);
        disc(0, s.pos, Spotlight::kRadius, c, (s.locked() ? 0.26f : 0.16f) * fade);
        circle(0, s.pos, Spotlight::kRadius, 3.0f, c, 0.9f * fade);
        shine(s.pos, 60.0f, c, 5.0f * fade, 150.0f);
        if (s.locked()) {  // a second ring closes in on the middle: the volley lands as it gets there
            const float k = (Spotlight::kStrikeSeconds - s.age) / (Spotlight::kStrikeSeconds - Spotlight::kFollowSeconds);
            circle(0, s.pos, Spotlight::kRadius * std::clamp(k, 0.02f, 1.0f), 2.5f, {1.0f, 0.9f, 0.8f}, 0.95f);
        }
    }
}

void ShooterFlight::paint_boss(const Boss& b) {
    const auto time = static_cast<float>(clock_);
    const bool dying = b.state == Boss::State::Dying;
    const float amp = dying ? 4.0f : b.state == Boss::State::Transition ? 2.5f : 0.0f;
    const Vec2 pos = b.pos + Vec2{std::sin(time * 71.0f), std::sin(time * 53.0f)} * amp;
    const float left = dying ? std::clamp((Boss::kDyingSeconds - b.state_time) / 0.6f, 0.0f, 1.0f) : 1.0f;
    // Moving to the right of the screen it leans that way, which is its own left.
    const Transform3D at = pose(pos, kPi, -std::clamp(b.lean, -1.0f, 1.0f) * 0.32f, dying ? 0.35f * b.state_time / Boss::kDyingSeconds : 0.0f, 1.0f, std::clamp(b.pos.y, -120.0f, 0.0f) * 0.9f);
    const std::string_view name = b.kind == BossKind::Victory ? "boss_victory" : "boss_dreadnought";
    // One half at a time, each with its own gun or with what is left of it. The first gun is on the left of the screen.
    for (int gun = 0; gun < Boss::kGuns; ++gun) {
        model(b.gun_working(gun) ? std::string(name) : std::format("{}_01", name), at, b.hit_flash > 0.0f ? 0.35f : 0.0f, {}, 1.0f, gun == 0 ? 1.0f : -1.0f, 1.0f - left);
    }
    shine(pos + Vec2{0.0f, -74.0f}, 8.0f, b.kind == BossKind::Victory ? Tint{1.0f, 0.75f, 0.35f} : Tint{1.0f, 0.45f, 0.2f}, 3.0f * left, 170.0f);
    for (int i = 0; i < Boss::kGuns; ++i) {
        const auto& box_ = Boss::kGunBoxes[static_cast<std::size_t>(i)];
        const Vec2 gun = pos + box_.offset;
        if (!b.gun_working(i)) {
            // Shot off: a fire in what is left of it, and burning gas that streams out of it and goes out.
            const Vec2 stump = gun - Vec2{0.0f, 13.0f};
            for (int jet = 0; jet < 6; ++jet) {
                const float k = wrap(time * 1.7f + static_cast<float>(jet) / 6.0f + static_cast<float>(i) * 0.4f, 1.0f);
                const float sway = std::sin(time * 3.1f + static_cast<float>(jet) * 1.7f) * 9.0f * k;
                draw(1, "glow", stump + Vec2{sway, -44.0f * k},
                     {.scale = both((11.0f + 12.0f * k) / 24.0f), .tint = {1.0f - 0.15f * k, 0.72f - 0.58f * std::min(k * 1.6f, 1.0f), 0.36f * std::max(1.0f - k * 1.6f, 0.08f)},
                      .alpha = 0.7f * (1.0f - k) * (1.0f - k) * left, .facing = true, .height = 10.0f + 26.0f * k});
            }
            const float flicker = 0.7f + 0.3f * std::sin(time * 23.0f + static_cast<float>(i) * 2.0f);
            glow(1, stump, 31.0f * flicker, {1.0f, 0.42f, 0.12f}, 0.85f * left);
            shine(stump, 18.0f, {1.0f, 0.42f, 0.12f}, 4.0f * flicker * left, 90.0f);
            continue;
        }
        if (b.gun_flash[static_cast<std::size_t>(i)] > 0.0f) {
            glow(1, gun, 58.0f, {1.0f, 0.9f, 0.75f}, 0.8f);
        }
        if (!b.vulnerable()) {
            continue;
        }
        // Still working: brackets round it, and what is left of it as a small bar underneath.
        const float reach = box_.radius + 5.0f + 2.0f * std::sin(time * 5.0f);
        for (const float sx : {-1.0f, 1.0f}) {
            for (const float sy : {-1.0f, 1.0f}) {
                const Vec2 corner = gun + Vec2{sx * reach, sy * reach};
                line(1, corner, corner - Vec2{sx * 10.0f, 0.0f}, 2.5f, {1.0f, 0.62f, 0.3f}, 0.9f);
                line(1, corner, corner - Vec2{0.0f, sy * 10.0f}, 2.5f, {1.0f, 0.62f, 0.3f}, 0.9f);
            }
        }
        gauge(gun + Vec2{0.0f, box_.radius + 15.5f}, {44.0f, 5.0f}, std::clamp(b.gun_hp[static_cast<std::size_t>(i)] / b.gun_max_hp(), 0.0f, 1.0f), {1.0f, 0.59f, 0.31f});
    }
    if (b.phase == 2 && !dying) {
        // Enraged: the eye throbs red.
        const float throb = 0.6f + 0.4f * std::sin(time * 9.0f);
        glow(1, pos + Boss::kEyeOffset, 77.0f * throb, {1.0f, 0.15f, 0.1f}, 0.8f);
        shine(pos + Boss::kEyeOffset, 30.0f, {1.0f, 0.15f, 0.1f}, 6.0f * throb, 160.0f);
    }
}
