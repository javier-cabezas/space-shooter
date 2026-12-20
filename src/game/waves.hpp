#pragma once

#include <array>
#include <vector>

#include "core/rng.hpp"

namespace shooter {

/// A group of enemies that enters together. Each one is laid out by World::spawn_formation.
enum class Formation {
    DroneColumn,  // five drones weaving in step
    DroneVee,     // a V of seven drones
    DroneWall,    // a row of drones across the screen
    DartPair,     // two darts diving
    DartSweep,    // darts entering one after another across the screen
    FighterPair,
    FighterTrio,
    TankEscort,   // a tank flanked by drones
    TankPair,
};

/// The wave table: when a formation is unlocked, what it costs from a wave's budget,
/// and how often it is picked among the affordable ones.
struct FormationSpec {
    Formation formation;
    int min_wave;
    int cost;
    int weight;
};

inline constexpr std::array<FormationSpec, 9> kFormations{{
    {Formation::DroneColumn, 1, 4, 10},
    {Formation::DartPair, 1, 3, 8},
    {Formation::FighterPair, 2, 6, 6},
    {Formation::DartSweep, 3, 5, 6},
    {Formation::DroneVee, 3, 5, 7},
    {Formation::TankEscort, 4, 10, 4},
    {Formation::DroneWall, 6, 6, 5},
    {Formation::FighterTrio, 7, 9, 5},
    {Formation::TankPair, 9, 14, 3},
}};

inline constexpr int kBossEvery = 5;

[[nodiscard]] constexpr bool is_boss_wave(int wave) { return wave > 0 && wave % kBossEvery == 0; }

/// How hard wave `n` is. Everything grows with the wave number and levels off, so late
/// waves stay fair; the boss gets tougher each time round.
struct Difficulty {
    int budget = 0;               // formation cost to spend on the wave
    float group_gap = 0.0f;       // seconds between formations
    float enemy_hp = 1.0f;        // multiplier on enemy hit points
    float fire_interval = 1.0f;   // multiplier on enemy fire intervals (lower fires faster)
    float shot_speed = 1.0f;      // multiplier on enemy shot speed
    float boss_hp = 0.0f;         // hit points of this wave's boss, if it has one
    int loop = 0;                 // how many bosses have come before (0 for waves 1-5)
};

[[nodiscard]] Difficulty difficulty(int wave);

/// One formation in a wave: when it enters (seconds after the previous one) and where.
struct WaveGroup {
    Formation formation = Formation::DroneColumn;
    float delay = 0.0f;
    float x = 0.0f;  // horizontal centre of the formation
};

struct WavePlan {
    int number = 1;
    bool boss = false;
    std::vector<WaveGroup> groups;  // empty for a boss wave
};

/// Builds wave `n` from the table: formations unlocked by then are drawn by weight until
/// the wave's budget is spent. The same generator state always gives the same wave.
[[nodiscard]] WavePlan make_wave(int number, Rng& rng);

/// Horizontal room a formation needs either side of its centre.
[[nodiscard]] float formation_half_width(Formation f);

}  // namespace shooter
