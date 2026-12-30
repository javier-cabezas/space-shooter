#pragma once

#include <array>
#include <vector>

#include "core/rng.hpp"
#include "game/combat.hpp"

namespace shooter {

/// A group of enemies that enters together. Each one is laid out by World::spawn_formation.
enum class Formation {
    DroneColumn,  // six drones weaving in step
    DroneVee,     // a V of nine drones
    DroneWall,    // two staggered rows of drones across the screen
    DartPair,     // two darts diving
    DartSweep,    // darts entering one after another across the screen
    FighterPair,
    FighterTrio,
    TankEscort,   // a tank flanked by drones
    TankPair,
    SplitterDrop,  // two splitters, each breaking into two darts
    SowerRun,      // a sower from each side, laying mines
    WardenScreen,  // a warden shielding two fighters
    LancerPair,    // two lancers taking turns to fire
    DroneSwarm,    // fifteen drones in three columns
    DroneCross,    // a line of drones from each side, crossing the field
    DartAmbush,    // darts from the lower corners, behind the ship
    FighterFlank,  // a fighter from each side, holding level with the ship
    StrikeGroup,   // a tank led in by drones, with a fighter on each wing
    // Only in the scripts of missions, never drawn for the endless run.
    RaidPair,      // two raiders who go for a station's guns
    BreakerDrop,   // one breaker
    ThiefPair,     // two thieves who go for a fuel ring
    CaptainDrop,   // the captain of the raiders
    FanCrowd,      // three fans, from above and from both sides
    PresidentPair,  // both presidents of the fan club
};

/// Whether a formation belongs to the scripts: it is never drawn, and never given a variant or an elite.
[[nodiscard]] constexpr bool scripted_only(Formation f) {
    return f == Formation::RaidPair || f == Formation::BreakerDrop || f == Formation::ThiefPair ||
           f == Formation::CaptainDrop || f == Formation::FanCrowd || f == Formation::PresidentPair;
}

/// The wave table: when a formation is unlocked, what it costs from a wave's budget,
/// and how often it is picked among the affordable ones.
struct FormationSpec {
    Formation formation;
    int min_wave;
    int cost;
    int weight;
};

inline constexpr std::array<FormationSpec, 18> kFormations{{
    {Formation::DroneColumn, 1, 4, 10},
    {Formation::DartPair, 1, 3, 8},
    {Formation::FighterPair, 2, 6, 6},
    {Formation::DartSweep, 3, 5, 6},
    {Formation::DroneVee, 3, 5, 7},
    {Formation::TankEscort, 4, 10, 4},
    {Formation::DroneWall, 6, 6, 5},
    {Formation::FighterTrio, 7, 9, 5},
    {Formation::TankPair, 9, 14, 3},
    {Formation::SplitterDrop, 4, 11, 5},
    {Formation::SowerRun, 6, 8, 4},
    {Formation::WardenScreen, 8, 12, 4},
    {Formation::LancerPair, 11, 10, 3},
    {Formation::DroneSwarm, 3, 10, 5},
    {Formation::DroneCross, 2, 6, 5},
    {Formation::DartAmbush, 3, 5, 4},
    {Formation::FighterFlank, 4, 8, 4},
    {Formation::StrikeGroup, 7, 18, 4},
}};

inline constexpr int kBossEvery = 5;
inline constexpr int kPairFromWave = 3;      // from here two formations can enter side by side
inline constexpr float kPairChance = 0.45f;  // chance a formation enters alongside the previous one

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
    float x = 0.0f;         // horizontal centre of the formation
    bool breather = false;  // opens the wave's second half, after a breather (its delay is 0)
    EnemyVariant variant = EnemyVariant::Standard;  // how its machines of that variant's kind are fitted
    bool elite = false;                             // an elite leads it
};

struct WavePlan {
    int number = 1;
    bool boss = false;
    std::vector<WaveGroup> groups;  // empty for a boss wave
};

/// Builds wave `n` from the table in two halves. The first half draws unlocked formations by
/// weight until half the budget is spent. The second half opens, after a breather, with the
/// wave's signature formation (its latest unlock that is affordable, the costliest on a tie)
/// and draws again until nothing affordable is left. From wave kPairFromWave a formation may
/// enter alongside the previous one, on the other side of the field: never more than two at
/// once, never beside the signature formation, and never two heavy formations together. The
/// same generator state always gives the same wave.
[[nodiscard]] WavePlan make_wave(int number, Rng& rng);

/// Whether a formation has machines of this kind in it.
[[nodiscard]] bool formation_has(Formation f, EnemyKind kind);

/// How many elites come with a wave of this threat.
[[nodiscard]] constexpr int elite_count(int threat) { return threat < 2 ? 0 : threat < 5 ? 1 : threat < 10 ? 2 : 3; }

/// Gives some of a wave's formations a variant and has elites lead others, by its threat (the wave of
/// the endless run it is as hard as). Scripted and generated waves both go through this.
void fit_out_wave(WavePlan& plan, int threat, Rng& rng);

/// The formation that opens the second half of wave `number` with `budget` left, if any fits.
[[nodiscard]] const FormationSpec* signature_formation(int number, int budget);

/// Tanks, the warden screen and the lancer pair: two of these never enter side by side.
[[nodiscard]] bool is_heavy(Formation f);

/// Horizontal room a formation needs either side of its centre.
[[nodiscard]] float formation_half_width(Formation f);

}  // namespace shooter
