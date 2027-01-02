#pragma once

#include <cstdint>
#include <vector>

#include "core/math.hpp"
#include "core/rng.hpp"
#include "game/combat.hpp"
#include "game/field.hpp"
#include "game/sound.hpp"

namespace shooter {

/// What blew up. It sets the colours, and what flies off.
enum class Blast {
    Wreck,   // a machine: fire, smoke and pieces of its hull
    Fire,    // a shell or a mine: fire and smoke only
    Rock,    // an asteroid: dust and stones
    Casing,  // a flight recorder: a grey puff and shards
    Shield,  // a shield that stops a hit or breaks: a cyan ring
    Plasma,  // a phase mine: a violet one
    Shell,   // a firework: a golden burst
    Refuel,  // a fuel ring that is full: a green ring
    Bomb,    // a smart bomb: a shock wave across the field
};

struct Explosion {
    Vec2 pos;
    float size = 40.0f;  // the diameter of its fire in game units
    float age = 0.0f;
    float lifetime = 0.6f;
    Blast kind = Blast::Wreck;
    std::uint32_t look = 0;  // a random number: which of the pictures, and how far it is turned
    [[nodiscard]] float progress() const { return age / lifetime; }
};

/// The colour a spark cools down from.
enum class SparkHue { Fire, Blue, Amber, Violet, Cyan, Green, Pink };

struct Spark {
    Vec2 pos;
    Vec2 vel;
    float age = 0.0f;
    float lifetime = 0.5f;
    SparkHue hue = SparkHue::Fire;
};

/// Light out of a muzzle as it fires.
struct MuzzleFlash {
    BulletKind kind = BulletKind::Laser;
    Vec2 at;                // on the field, or on the player's ship as drawn pointing up
    float heading = 0.0f;   // the way the shot leaves, from up or from the ship's nose
    bool on_ship = false;   // it moves and turns with the player's ship
    float age = 0.0f;
    static constexpr float kLifetime = 0.07f;
};

/// A shot that struck something.
struct ShotHit {
    BulletKind kind = BulletKind::Laser;
    Vec2 pos;
    float size = 1.0f;
    std::uint32_t look = 0;
    float age = 0.0f;
    static constexpr float kLifetime = 0.16f;
};

/// A puff of smoke behind a missile.
struct Smoke {
    Vec2 pos;
    Vec2 vel;
    std::uint32_t look = 0;
    float age = 0.0f;
    float lifetime = 0.6f;
};

/// A piece of a hull or a stone, tumbling away.
struct Debris {
    enum class Piece { Plate, Wing, Strut, Rock, Shard };
    Piece piece = Piece::Plate;
    Vec2 pos;
    Vec2 vel;
    float size = 1.0f;
    float turns = 0.0f;  // how far it has tumbled
    float spin = 1.0f;   // turns a second
    float age = 0.0f;
    float lifetime = 1.0f;
};

/// Everything that only shows what happened, or is only heard. Nothing in the simulation reads it, and it has a random
/// stream of its own, so the effects never change what a seed plays out.
class Effects {
public:
    static constexpr float kMissilePuffSeconds = 1.0f / 50.0f;  // from one puff behind a missile to the next

    void clear();
    void update(float dt);
    /// Without air nothing slows down what flies off an explosion. The Godot version shows it so.
    void set_vacuum(bool on) { vacuum_ = on; }

    /// Something blows up, `size` units across. The caller adds the sparks.
    void explode(Vec2 pos, float size, Blast kind);
    void spark(const Spark& s) { sparks_.push_back(s); }
    /// A shot leaves a muzzle of the player's ship, at `mount` on it, `heading` off its nose.
    void player_fires(BulletKind kind, Vec2 mount, float heading);
    /// An enemy's shot leaves `pos`. Shots that leave the same place together share a flash.
    void enemy_fires(BulletKind kind, Vec2 pos);
    /// A shot flying along `heading` stops at `pos`: a flash and a few sparks thrown back.
    void hit(BulletKind kind, Vec2 pos, float heading, float size = 1.0f);
    void hit(const Bullet& b, float size = 1.0f) { hit(b.kind, b.pos, heading_of(b.vel), size); }
    /// The trail of a missile that has just flown for `dt`.
    void missile_smoke(const Bullet& b, float dt);

    /// Something is heard at `x` on the field. Explosions, enemies' shots and hits do this themselves.
    void sound(Sound s, float x, float gain = 1.0f, float pitch = 1.0f) {
        sounds_.add({.sound = s, .gain = gain, .pitch = pitch, .pan = x / (kFieldWidth * 0.5f) - 1.0f});
    }
    void stop_sound(Sound s) { sounds_.add({.sound = s, .stop = true}); }
    [[nodiscard]] SoundQueue& sounds() { return sounds_; }

    [[nodiscard]] const std::vector<Explosion>& explosions() const { return explosions_; }
    [[nodiscard]] const std::vector<Spark>& sparks() const { return sparks_; }
    [[nodiscard]] const std::vector<MuzzleFlash>& flashes() const { return flashes_; }
    [[nodiscard]] const std::vector<ShotHit>& hits() const { return hits_; }
    [[nodiscard]] const std::vector<Smoke>& smoke() const { return smoke_; }
    [[nodiscard]] const std::vector<Debris>& debris() const { return debris_; }

private:
    std::vector<Explosion> explosions_;
    std::vector<Spark> sparks_;
    std::vector<MuzzleFlash> flashes_;
    std::vector<ShotHit> hits_;
    std::vector<Smoke> smoke_;
    std::vector<Debris> debris_;
    SoundQueue sounds_;
    Rng rng_{0x5fa7c0de};
    bool vacuum_ = false;
};

/// The colour of the sparks an explosion or a shot throws.
[[nodiscard]] SparkHue spark_hue(Blast kind);
[[nodiscard]] SparkHue spark_hue(BulletKind kind);
/// The gun that fires it.
[[nodiscard]] Sound gun_sound(BulletKind kind);

}  // namespace shooter
