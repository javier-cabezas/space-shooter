#include "game/effects.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace shooter {

namespace {

constexpr float kTau = 2.0f * std::numbers::pi_v<float>;
constexpr float kLargeBlast = 70.0f;   // from this size on it sounds like more than a fighter
constexpr float kHugeBlast = 200.0f;   // and from this one like a boss
constexpr float kDrift = 14.0f;  // smoke is left behind as the ships fly on up the field

/// What an explosion sounds like: the bigger, the louder and deeper.
SoundCue blast_sound(Vec2 pos, float size, Blast kind) {
    SoundCue cue{.sound = Sound::SmallBlast, .pan = pos.x / (kFieldWidth * 0.5f) - 1.0f};
    switch (kind) {
        case Blast::Bomb: cue.sound = Sound::Bomb; cue.pan = 0.0f; break;  // it is everywhere
        case Blast::Shield: cue.sound = Sound::Shield; break;
        case Blast::Refuel: cue.sound = Sound::Refuel; break;
        case Blast::Shell: cue.sound = Sound::Firework; break;
        case Blast::Plasma: cue.pitch = 1.4f; break;
        case Blast::Rock:
            cue.gain = 0.6f;
            cue.pitch = 0.8f;
            break;
        case Blast::Casing:  // small and sharp
            cue.gain = 0.5f;
            cue.pitch = 1.6f;
            break;
        case Blast::Wreck:
        case Blast::Fire:
            if (size >= kHugeBlast) {
                cue.sound = Sound::HugeBlast;
            } else if (size >= kLargeBlast) {
                cue.sound = Sound::LargeBlast;
                cue.gain = std::min(0.65f + size / 350.0f, 1.0f);
                cue.pitch = size < 100.0f ? 1.15f : 0.95f;
            } else {
                cue.gain = std::min(0.55f + size / 120.0f, 1.0f);
                cue.pitch = std::clamp(1.35f - size / 130.0f, 0.85f, 1.25f);
            }
            break;
    }
    return cue;
}

/// How long an explosion shows: a big one burns longer.
float blast_seconds(float size, Blast kind) {
    switch (kind) {
        case Blast::Wreck:
        case Blast::Fire:
        case Blast::Shell:
            return 0.65f + 0.0038f * size;
        case Blast::Rock:
            return 0.7f;
        case Blast::Casing:
            return 0.5f;
        case Blast::Shield:
        case Blast::Plasma:
        case Blast::Refuel:
            return 0.45f;
        case Blast::Bomb:
            return 0.7f;
    }
    return 0.6f;
}

template <typename T>
void age_out(std::vector<T>& list, float dt, float lifetime) {
    for (T& x : list) {
        x.age += dt;
    }
    std::erase_if(list, [lifetime](const T& x) { return x.age >= lifetime; });
}

}  // namespace

SparkHue spark_hue(Blast kind) {
    switch (kind) {
        case Blast::Shield: return SparkHue::Cyan;
        case Blast::Plasma: return SparkHue::Violet;
        case Blast::Shell: return SparkHue::Amber;
        case Blast::Refuel: return SparkHue::Green;
        case Blast::Wreck:
        case Blast::Fire:
        case Blast::Rock:
        case Blast::Casing:
        case Blast::Bomb: break;
    }
    return SparkHue::Fire;
}

SparkHue spark_hue(BulletKind kind) {
    switch (kind) {
        case BulletKind::Laser: return SparkHue::Blue;
        case BulletKind::Flak: return SparkHue::Amber;
        case BulletKind::Bolt: return SparkHue::Violet;
        case BulletKind::EnemyOrb: return SparkHue::Pink;
        case BulletKind::Missile:
        case BulletKind::EnemyOrbBig: break;
    }
    return SparkHue::Fire;
}

Sound gun_sound(BulletKind kind) {
    switch (kind) {
        case BulletKind::Laser: return Sound::Laser;
        case BulletKind::Flak: return Sound::Flak;
        case BulletKind::Bolt: return Sound::Bolt;
        case BulletKind::Missile: return Sound::Missile;
        case BulletKind::EnemyOrb:
        case BulletKind::EnemyOrbBig: break;
    }
    return Sound::EnemyShot;
}

void Effects::clear() {
    explosions_.clear();
    sparks_.clear();
    flashes_.clear();
    hits_.clear();
    smoke_.clear();
    debris_.clear();
    sounds_.clear();
}

void Effects::update(float dt) {
    for (Explosion& x : explosions_) {
        x.age += dt;
        x.pos.y += kDrift * dt;
    }
    const float spark_drag = vacuum_ ? 1.0f : std::exp(-3.0f * dt);
    const float smoke_drag = std::exp(-4.0f * dt);
    const float debris_drag = vacuum_ ? 1.0f : std::exp(-0.8f * dt);
    for (Spark& s : sparks_) {
        s.age += dt;
        s.pos += s.vel * dt;
        s.vel *= spark_drag;
    }
    for (Smoke& s : smoke_) {
        s.age += dt;
        s.pos += (s.vel + Vec2{0.0f, kDrift}) * dt;
        s.vel *= smoke_drag;
    }
    for (Debris& d : debris_) {
        d.age += dt;
        d.pos += (d.vel + Vec2{0.0f, kDrift}) * dt;
        d.vel *= debris_drag;
        d.turns += d.spin * dt;
    }
    const auto over = [](const auto& x) { return x.age >= x.lifetime; };
    std::erase_if(explosions_, over);
    std::erase_if(sparks_, over);
    std::erase_if(smoke_, over);
    std::erase_if(debris_, over);
    age_out(flashes_, dt, MuzzleFlash::kLifetime);
    age_out(hits_, dt, ShotHit::kLifetime);
}

void Effects::explode(Vec2 pos, float size, Blast kind) {
    sounds_.add(blast_sound(pos, size, kind));
    explosions_.push_back({pos, size, 0.0f, blast_seconds(size, kind), kind, rng_.next_u32()});
    if (kind != Blast::Wreck && kind != Blast::Rock && kind != Blast::Casing) {
        return;
    }
    // The bigger it was, the more of it flies about, and the bigger the pieces.
    const int pieces = kind == Blast::Casing ? 6 : std::clamp(static_cast<int>(size / 14.0f), 2, 14);
    const float start = rng_.range(0.0f, kTau);
    for (int i = 0; i < pieces; ++i) {
        // One statement each, so every compiler makes the draws in this order.
        Debris d;
        const float angle = start + kTau * (static_cast<float>(i) + rng_.range(-0.4f, 0.4f)) / static_cast<float>(pieces);
        const float speed = rng_.range(35.0f, 110.0f) + size * 0.35f;
        d.piece = kind == Blast::Rock ? Debris::Piece::Rock : kind == Blast::Casing ? Debris::Piece::Shard : static_cast<Debris::Piece>(rng_.next_u32() % 3);
        d.vel = from_angle(angle, speed);
        d.pos = pos + from_angle(angle, size * 0.12f);
        d.size = rng_.range(0.5f, 0.9f) * std::clamp(size / 60.0f, 0.85f, 1.6f);
        d.turns = rng_.unit();
        const float spin = rng_.range(0.8f, 2.4f);
        d.spin = rng_.unit() < 0.5f ? -spin : spin;
        d.lifetime = rng_.range(0.7f, 1.3f);
        debris_.push_back(d);
    }
}

void Effects::player_fires(BulletKind kind, Vec2 mount, float heading) {
    flashes_.push_back({.kind = kind, .at = mount, .heading = heading, .on_ship = true});
}

void Effects::enemy_fires(BulletKind kind, Vec2 pos) {
    const auto same = [&](const MuzzleFlash& f) { return !f.on_ship && f.age == 0.0f && f.at == pos; };
    if (std::ranges::none_of(flashes_, same)) {
        flashes_.push_back({.kind = kind, .at = pos});
        const bool big = kind == BulletKind::EnemyOrbBig;
        sound(Sound::EnemyShot, pos.x, big ? 1.5f : 1.0f, big ? 0.62f : 1.0f);
    }
}

void Effects::hit(BulletKind kind, Vec2 pos, float heading, float size) {
    hits_.push_back({.kind = kind, .pos = pos, .size = size, .look = rng_.next_u32()});
    sound(Sound::Hit, pos.x, std::clamp(0.4f + 0.3f * size, 0.5f, 1.0f), 1.15f - 0.12f * size);
    const float back = heading + std::numbers::pi_v<float>;
    for (int i = 0; i < 3; ++i) {
        const float angle = back + rng_.range(-1.1f, 1.1f);
        const float speed = rng_.range(70.0f, 210.0f);
        sparks_.push_back({pos, from_angle(angle, speed), 0.0f, rng_.range(0.14f, 0.3f), spark_hue(kind)});
    }
}

void Effects::missile_smoke(const Bullet& b, float dt) {
    // As its age passes each multiple of the interval.
    if (std::floor(b.age / kMissilePuffSeconds) == std::floor((b.age - dt) / kMissilePuffSeconds)) {
        return;
    }
    const Vec2 ahead = b.vel.normalized();
    Smoke s;
    s.pos = b.pos - ahead * 12.0f;
    const float side = rng_.range(-9.0f, 9.0f);
    s.vel = ahead * -30.0f + Vec2{-ahead.y, ahead.x} * side;
    s.look = rng_.next_u32();
    s.lifetime = rng_.range(0.4f, 0.65f);
    smoke_.push_back(s);
}

}  // namespace shooter
