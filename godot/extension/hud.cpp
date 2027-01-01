#include "hud.hpp"

#include <godot_cpp/core/class_db.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <vector>

#include "game/story.hpp"

using namespace godot;
using namespace shooter;

namespace {

constexpr float kWide = 480.0f;
constexpr float kTall = 720.0f;

Color rgb(int r, int g, int b, float a = 1.0f) {
    return {static_cast<float>(r) / 255.0f, static_cast<float>(g) / 255.0f, static_cast<float>(b) / 255.0f, a};
}

float width_of(std::string_view words, float pixel) { return (static_cast<float>(words.size()) * 6.0f - 1.0f) * pixel; }

/// Broken at spaces into rows of at most `row` letters.
std::vector<std::string_view> rows_of(std::string_view words, std::size_t row) {
    std::vector<std::string_view> rows;
    while (words.size() > row) {
        const std::size_t cut = words.rfind(' ', row);
        if (cut == std::string_view::npos || cut == 0) {
            break;
        }
        rows.push_back(words.substr(0, cut));
        words.remove_prefix(cut + 1);
    }
    rows.push_back(words);
    return rows;
}

}  // namespace

void ShooterHud::set_pictures(const Ref<Texture2D>& font, const String& letters, const Ref<Texture2D>& sprites) {
    font_ = font;
    letters_ = letters.utf8().get_data();
    sprites_ = sprites;
}

void ShooterHud::text(std::string_view words, float x, float y, float pixel, Color colour, CanvasItem* on) {
    if (font_.is_null()) {
        return;
    }
    CanvasItem* canvas = on != nullptr ? on : this;
    for (const char c : words) {
        if (const std::size_t at = letters_.find(c); at != std::string::npos && c != ' ') {
            const Rect2 from(static_cast<float>(at % 16 * 6), static_cast<float>(at / 16 * 8), 5, 7);
            canvas->draw_texture_rect_region(font_, Rect2(x, y, 5.0f * pixel, 7.0f * pixel), from, colour);
        }
        x += 6.0f * pixel;
    }
}

void ShooterHud::text_at(Control* on, const String& words, float x, float y, float pixel, const Color& colour, int align) {
    const std::string plain = words.utf8().get_data();
    text(plain, x - width_of(plain, pixel) * 0.5f * static_cast<float>(align), y, pixel, colour, on);
}

void ShooterHud::centred(std::string_view words, float y, float pixel, Color colour) {
    text(words, (kWide - width_of(words, pixel)) * 0.5f, y, pixel, colour);
}

void ShooterHud::box(float x, float y, float w, float h, Color colour) { draw_rect(Rect2(x, y, w, h), colour); }

void ShooterHud::sprite(std::string_view name, float x, float y, float scale, Color tint) {
    const Picture* p = flight_->picture(name);
    if (p == nullptr || sprites_.is_null()) {
        return;
    }
    const Vector2 size = sprites_->get_size();
    draw_texture_rect_region(sprites_, Rect2(x - p->w * scale * 0.5f, y - p->h * scale * 0.5f, p->w * scale, p->h * scale),
                             Rect2(p->u * size.x, p->v * size.y, p->du * size.x, p->dv * size.y), tint);
}

void ShooterHud::_draw() {
    const World* world = flight_ != nullptr ? flight_->world() : nullptr;
    if (world == nullptr) {
        return;
    }
    const World& w = *world;
    const MissionState& m = *w.mission();
    const Player& p = w.player();
    const World::Loadout& lo = w.loadout();
    draw_set_transform(Vector2(), 0.0, Vector2(get_size().x / kWide, get_size().y / kTall));

    text(std::format("{:07}", w.score()), 12.0f, 12.0f, 3.0f, rgb(235, 225, 205));
    text(std::format("WAVE {}/{}", w.wave().number, m.spec->waves.size()), 12.0f, 40.0f, 2.0f, rgb(200, 190, 175, 0.86f));
    text(std::format("SALVAGE {}", w.salvage()), 12.0f, 59.0f, 1.6f, rgb(255, 196, 128, 0.9f));
    for (int i = 0; i < p.max_hp(); ++i) {
        box(kWide - 14.0f - static_cast<float>(p.max_hp() - i) * 13.0f, 14.0f, 10.0f, 8.0f, i < p.hp() ? rgb(120, 220, 150, 0.9f) : rgb(60, 60, 70, 0.7f));
    }
    for (int i = 0; i < kMaxWeaponLevel; ++i) {
        box(kWide - 14.0f - static_cast<float>(kMaxWeaponLevel - i) * 9.0f, 26.0f, 6.0f, 5.0f, i < lo.weapon_level ? rgb(255, 190, 90, 0.9f) : rgb(60, 60, 70, 0.63f));
    }
    for (int i = 0; i < w.lives(); ++i) {
        sprite("life", kWide - 22.0f - static_cast<float>(i) * 24.0f, 46.0f, 0.32f);
    }

    text("RAIL LANCE", 12.0f, kTall - 44.0f, 1.5f, rgb(102, 166, 255, 0.86f));
    box(12.0f, kTall - 30.0f, 140.0f, 9.0f, rgb(30, 30, 40, 0.78f));
    const float pulse = lo.special_charge >= 1.0f ? 0.75f + 0.25f * std::sin(static_cast<float>(w.ticks()) * 0.2f) : 0.8f;
    box(12.0f, kTall - 30.0f, 140.0f * lo.special_charge, 9.0f, Color(0.4f * pulse, 0.65f * pulse, pulse, 0.94f));
    float x = 12.0f;
    for (const auto& [icon, left, total] : {std::tuple{"pu_rapid", lo.rapid_timer, World::kRapidSeconds}, std::tuple{"pu_missile", lo.missile_timer, World::kMissileSeconds}}) {
        if (left > 0.0f) {
            sprite(icon, x + 10.0f, kTall - 68.0f, 0.6f);
            box(x, kTall - 54.0f, 20.0f * left / total, 3.0f, rgb(220, 220, 230, 0.78f));
            x += 28.0f;
        }
    }
    for (int i = 0; i < lo.bombs; ++i) {
        sprite("pu_bomb", kWide - 20.0f - static_cast<float>(i) * 22.0f, kTall - 26.0f, 0.6f);
    }
    objective(w);
    if (!w.game_over()) {
        banners(w);
    }
    if (m.radio != nullptr) {
        radio(m, 120.0f);
    }
    if (m.outcome == MissionState::Outcome::Lost) {
        centred("MISSION FAILED", kTall * 0.42f, 5.0f, rgb(255, 214, 160));
        centred(mission_loss_text(m.loss), kTall * 0.42f + 52.0f, 2.5f, rgb(255, 170, 150, 0.9f));
    }
}

void ShooterHud::radio(const MissionState& m, float top) {
    const Speech& call = *m.radio;
    const float a = std::clamp(std::min(m.radio_age / 0.2f, (m.radio_seconds - m.radio_age) / 0.4f), 0.0f, 1.0f);
    constexpr float kPixel = 1.5f;
    constexpr float kFace = 38.0f;
    constexpr float kTextWidth = static_cast<float>(kRadioRow) * 6.0f * kPixel;
    const float wide = kTextWidth + kFace + 22.0f;
    const float left = (kWide - wide) * 0.5f;
    box(left, top, wide, 50.0f, rgb(8, 10, 20, 0.72f * a));
    draw_rect(Rect2(left, top, wide, 50.0f), rgb(255, 196, 128, 0.5f * a), false, 1.0f);
    sprite(speaker_face(call.who), left + 4.0f + kFace * 0.5f, top + 25.0f, 42.0f / 240.0f, Color(1, 1, 1, a));
    const float x = left + kFace + 12.0f;
    text(speaker_name(call.who), x, top + 5.0f, 1.3f, rgb(255, 196, 128, a));
    float y = top + 18.0f;
    for (const std::string_view row : rows_of(call.text, kRadioRow)) {
        text(row, x, y, kPixel, rgb(240, 228, 205, a));
        y += 14.0f;
    }
}

void ShooterHud::objective(const World& w) {
    const MissionState& m = *w.mission();
    constexpr float kBarW = 300.0f;
    constexpr float kBarX = (kWide - kBarW) * 0.5f;
    constexpr float kBarY = 104.0f;
    const Color good = rgb(120, 220, 150, 0.94f);
    const Color warn = rgb(255, 190, 90, 0.94f);
    const Color bad = rgb(235, 80, 75, 0.94f);
    const auto bar = [&](float x, float wide, float part, Color colour) {
        box(x, kBarY, wide, 8.0f, rgb(24, 26, 36, 0.82f));
        box(x, kBarY, wide * std::clamp(part, 0.0f, 1.0f), 8.0f, colour);
    };
    const auto labels = [&](std::string_view left, std::string_view right, Color colour) {
        text(left, kBarX, 90.0f, 1.5f, rgb(230, 215, 190, 0.9f));
        text(right, kBarX + kBarW - width_of(right, 1.5f), 90.0f, 1.5f, colour);
    };
    const ActTask& task = m.task();
    const auto captain = std::ranges::find(w.enemies(), EnemyKind::Captain, &Enemy::kind);
    if (task.targets > 0) {
        const Color c = m.targets_wanted() ? warn : good;
        labels("TARGETS", std::format("{}/{}", m.targets_hit, task.targets), c);
        bar(kBarX, kBarW, static_cast<float>(m.targets_hit) / static_cast<float>(task.targets), c);
    } else if (const Wingman* bear = m.escorted()) {
        const float left = static_cast<float>(bear->hull) / static_cast<float>(Wingman::kHull);
        labels("BEAR", bear->shield_down ? "SHIELD DOWN. FLY CLOSE" : "SHIELD UP", bear->shield_down ? bad : good);
        bar(kBarX, kBarW, left, left > 0.5f ? good : left > 0.25f ? warn : bad);
    } else if (task.contest) {
        const Wingman* tanaka = m.wingman(Wing::Tanaka);
        const int hers = tanaka != nullptr ? tanaka->kills : 0;
        const bool ahead = m.own_kills > hers;
        labels(std::format("YOU {}", m.own_kills), std::format("TANAKA {}", hers), ahead ? good : warn);
        const float mine = kBarW * static_cast<float>(m.own_kills) / static_cast<float>(std::max(m.own_kills + hers, 1));
        bar(kBarX, mine, 1.0f, ahead ? good : warn);
        bar(kBarX + mine, kBarW - mine, hers > 0 ? 1.0f : 0.0f, rgb(190, 66, 66, 0.94f));
        box(kBarX + kBarW * 0.5f - 1.0f, kBarY - 3.0f, 2.0f, 14.0f, rgb(255, 214, 100));
    } else if (captain != w.enemies().end()) {
        labels("RAIDER CAPTAIN", "", bad);
        bar(kBarX, kBarW, captain->hp_fraction(), rgb(255, 200, 64));
    }
}

void ShooterHud::banners(const World& w) {
    const MissionState& m = *w.mission();
    const World::WaveState& wave = w.wave();
    if (m.outcome != MissionState::Outcome::Flying) {
        if (w.mission_won()) {
            centred("MISSION COMPLETE", kTall * 0.36f, 4.5f, rgb(150, 245, 175, std::clamp(m.won_age() / 0.3f, 0.0f, 1.0f)));
        }
        return;
    }
    if (wave.banner <= 0.0f) {
        return;
    }
    const float a = std::clamp(std::min((wave.intro - wave.banner) / 0.3f, wave.banner / 0.4f), 0.0f, 1.0f);
    if (wave.number == 1 || wave.act_start) {
        const MissionSpec& spec = *m.spec;
        const MissionAct* act = wave.act_start ? &spec.acts[static_cast<std::size_t>(m.act)] : nullptr;
        const std::string_view name = act != nullptr ? act->name : spec.name;
        const float pixel = std::min(5.0f, (kWide - 40.0f) / (static_cast<float>(name.size()) * 6.0f));
        const float top = kTall * 0.36f;
        if (act != nullptr) {
            centred(std::format("ACT {}", m.act + 1), top - 26.0f, 2.2f, rgb(165, 220, 255, a));
        }
        centred(name, top, pixel, rgb(255, 214, 160, a));
        centred(act != nullptr ? std::string(act->objective) : opening_objective(spec), top + 7.0f * pixel + 18.0f, 1.9f, rgb(240, 228, 205, a));
        if (act == nullptr && !spec.bonus.text.empty()) {
            centred(std::format("BONUS: {}", spec.bonus.text), top + 7.0f * pixel + 42.0f, 1.6f, rgb(255, 214, 100, a));
        }
        return;
    }
    centred(std::format("WAVE {}", wave.number), kTall * 0.36f, 6.0f, rgb(240, 228, 205, a));
}

void ShooterHud::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_flight", "flight"), &ShooterHud::set_flight);
    ClassDB::bind_method(D_METHOD("set_pictures", "font", "letters", "sprites"), &ShooterHud::set_pictures);
    ClassDB::bind_method(D_METHOD("text_at", "on", "words", "x", "y", "pixel", "colour", "align"), &ShooterHud::text_at);
}
