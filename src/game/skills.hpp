#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "game/parts.hpp"
#include "game/player.hpp"

namespace shooter {

// Pilot experience, levels (1..30), class skill trees (3 branches x 6 skills, ranks 1..5),
// passive stat contributions, and salvage-funded respec.

inline constexpr int kMaxPilotLevel = 30;
inline constexpr int kSkillBranches = 3;
inline constexpr int kSkillsPerBranch = 6;
inline constexpr int kClassSkillCount = kSkillBranches * kSkillsPerBranch;  // 18 skills per class
inline constexpr int kMaxSkillRank = 5;
inline constexpr std::int64_t kMaxPilotXp = 999'999'999;

/// Points already spent in a branch required to unlock each tier (0..5).
inline constexpr std::array<int, kSkillsPerBranch> kSkillTierReq{0, 2, 5, 8, 12, 16};

/// One pilot's invested skill ranks (indexed by branch * kSkillsPerBranch + tier).
using SkillRanks = std::array<int, kClassSkillCount>;

/// Named indices into SkillRanks for Striker (Hull::Lance).
enum class StrikerSkill : int {
    // Branch 0: Rail Mastery
    Capacitor = 0,
    QuickCharge = 1,
    WideBeam = 2,
    ShieldBreaker = 3,
    Overcharge = 4,
    TwinLance = 5,
    // Branch 1: Gunnery
    SharpOptics = 6,
    Deadeye = 7,
    HighVelocity = 8,
    RapidCycler = 9,
    ShrapnelKill = 10,
    TripleLaser = 11,
    // Branch 2: Afterburners
    Thrusters = 12,
    GyroJets = 13,
    Slipstream = 14,
    KillSurge = 15,
    ImpulseTap = 16,
    ApexVelocity = 17,
};

/// Named indices into SkillRanks for Vanguard (Hull::Aegis).
enum class VanguardSkill : int {
    // Branch 0: Bulwark
    DomeExtender = 0,
    WideDome = 1,
    CounterFlak = 2,
    DomeCharger = 3,
    RepairDome = 4,
    AegisNova = 5,
    // Branch 1: Fortress
    ReinforcedHull = 6,
    ReactivePlate = 7,
    ShieldCapacitor = 8,
    ExtraLayer = 9,
    FieldRepair = 10,
    Unbreakable = 11,
    // Branch 2: Broadside
    HeavyShells = 12,
    SideCannons = 13,
    RammingProw = 14,
    OrdnanceBay = 15,
    KineticFeedback = 16,
    FullSalvo = 17,
};

/// Named indices into SkillRanks for Phantom (Hull::Wisp).
enum class PhantomSkill : int {
    // Branch 0: Phase
    LongBlink = 0,
    PhaseCapacitor = 1,
    GhostFrame = 2,
    PhaseShift = 3,
    PhaseMine = 4,
    BlinkRefund = 5,
    // Branch 1: Graze
    GrazeField = 6,
    SiphonCharge = 7,
    EdgeAdrenaline = 8,
    RazorEdge = 9,
    GrazeSalvage = 10,
    TempestGraze = 11,
    // Branch 2: Echoes
    HomingOptics = 12,
    ExtraEchoes = 13,
    FiringEchoes = 14,
    PhantomHaste = 15,
    HoloDecoy = 16,
    EchoSwarm = 17,
};

struct SkillSpec {
    std::string_view key;   // saved key in pilot files (lowercase snake_case)
    std::string_view name;  // uppercase bitmap-font label
    int branch = 0;         // 0..2
    int tier = 0;           // 0..5
    int max_rank = kMaxSkillRank;
    std::string_view description;  // uppercase bitmap-font description
};

[[nodiscard]] constexpr int skill_index(int branch, int tier) { return branch * kSkillsPerBranch + tier; }

/// Total cumulative XP required to reach `level` (level 1 = 0 XP, clamped to 1..kMaxPilotLevel).
[[nodiscard]] std::int64_t xp_for_level(int level);
/// XP from before the curve was slowed down (pilot files up to version 6), as the XP that gives the
/// same level, and the same share of the way to the next, on the curve now.
[[nodiscard]] std::int64_t xp_from_old_curve(std::int64_t old_xp);
/// Pilot level (1..kMaxPilotLevel) for cumulative `xp`.
[[nodiscard]] int pilot_level(std::int64_t xp);
/// Progress [0, 1] through the current level (1.0 at max level).
[[nodiscard]] float level_progress(std::int64_t xp);
/// Total skill points earned by a pilot at `level` (1 per level-up, 0 at lv 1, 29 at lv 30).
[[nodiscard]] int total_skill_points(int level);
/// Total points spent across all skills.
[[nodiscard]] int spent_skill_points(const SkillRanks& ranks);
/// Points spent in one branch (0..2).
[[nodiscard]] int branch_points(const SkillRanks& ranks, int branch);
/// Unspent skill points available to invest.
[[nodiscard]] int available_skill_points(int level, const SkillRanks& ranks);

/// The 3 branch names for `hull`'s class (uppercase bitmap-font safe).
[[nodiscard]] std::array<std::string_view, kSkillBranches> branch_names(Hull hull);
/// All 18 skills for `hull`'s class in index order (branch * 6 + tier).
[[nodiscard]] std::span<const SkillSpec> class_skills(Hull hull);
/// Look up a skill index by saved `key` for `hull`.
[[nodiscard]] std::optional<int> find_skill(Hull hull, std::string_view key);

/// True if the pilot meets the branch point requirement for skill `index`.
[[nodiscard]] bool skill_unlocked(const SkillRanks& ranks, int index);
/// True if a point can be invested into skill `index` right now.
[[nodiscard]] bool can_invest_skill(int level, const SkillRanks& ranks, int index);
/// Spends 1 skill point on `index` if legal. Returns true on change.
bool invest_skill(int level, SkillRanks& ranks, int index);

/// Salvage cost to reset all spent skill points at `level` (rises with level).
[[nodiscard]] std::int64_t respec_cost(int level);
/// True if there are spent points to reset and `wallet` covers `respec_cost(level)`.
[[nodiscard]] bool can_respec_skills(int level, const SkillRanks& ranks, std::int64_t wallet);
/// Resets all spent skill points if any are spent and `wallet` covers `respec_cost(level)`.
bool respec_skills(int level, SkillRanks& ranks, std::int64_t& wallet);

/// Clamps loaded skill ranks to legal bounds, tier unlocks and total available points.
void sanitize_skills(int level, SkillRanks& ranks);

/// Passive stat bonuses granted by `ranks` for `hull` (before ship caps).
[[nodiscard]] ShipStats skill_stats(Hull hull, const SkillRanks& ranks);
/// Ship stats from both fitted parts and class skills, each stat capped to its maximum.
[[nodiscard]] ShipStats combined_stats(Hull hull, const Parts& parts, const SkillRanks& ranks);

/// Mission-clear XP bonus awarded on top of kill XP when a run ends after defeating bosses.
[[nodiscard]] std::int64_t mission_xp_bonus(int bosses_defeated, bool extracted);

/// Short font-safe summary of what `rank` (1..5) of skill `index` provides.
[[nodiscard]] std::string skill_rank_summary(Hull hull, int index, int rank);

}  // namespace shooter
