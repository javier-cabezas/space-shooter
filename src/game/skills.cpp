#include "game/skills.hpp"

#include <algorithm>
#include <format>

#include "game/hangar.hpp"

namespace shooter {

namespace {

using enum PartStat;

constexpr std::array<std::string_view, kSkillBranches> kStrikerBranches{
    "RAIL MASTERY", "GUNNERY", "AFTERBURNERS",
};
constexpr std::array<std::string_view, kSkillBranches> kVanguardBranches{
    "BULWARK", "FORTRESS", "BROADSIDE",
};
constexpr std::array<std::string_view, kSkillBranches> kPhantomBranches{
    "PHASE", "GRAZE", "ECHOES",
};

constexpr std::array<SkillSpec, kClassSkillCount> kStrikerSkills{{
    // Branch 0: Rail Mastery
    {"capacitor", "CAPACITOR", 0, 0, 5, "RAISES SPECIAL CHARGE RATE FROM HITS AND KILLS."},
    {"quick_charge", "QUICK CHARGE", 0, 1, 5, "SHORTENS RAIL LANCE HOLD TIME BEFORE FIRING."},
    {"wide_beam", "WIDE BEAM", 0, 2, 5, "WIDENS THE RAIL LANCE COLUMN TO CATCH MORE FOES."},
    {"shield_breaker", "SHIELD BREAKER", 0, 3, 5, "RAIL LANCE PIERCES WARDEN SHIELDS AND HITS HARDER."},
    {"overcharge", "OVERCHARGE", 0, 4, 5, "RETAINS PART OF THE SPECIAL METER AFTER FIRING RAIL LANCE."},
    {"twin_lance", "TWIN LANCE", 0, 5, 5, "FULL RAIL LANCE FIRES TWO FLANKING TWIN BEAMS BESIDE IT."},
    // Branch 1: Gunnery
    {"sharp_optics", "SHARP OPTICS", 1, 0, 5, "INCREASES CRITICAL HIT CHANCE ON PRIMARY SHOTS."},
    {"deadeye", "DEADEYE", 1, 1, 5, "BOOSTS CRITICAL HIT DAMAGE MULTIPLIER."},
    {"high_velocity", "HIGH VELOCITY", 1, 2, 5, "INCREASES PRIMARY WEAPON DAMAGE."},
    {"rapid_cycler", "RAPID CYCLER", 1, 3, 5, "INCREASES PRIMARY WEAPON FIRE RATE."},
    {"shrapnel_kill", "SHRAPNEL KILL", 1, 4, 5, "PRIMARY KILLS SPLIT INTO TWO SEEKING SHRAPNEL SHOTS."},
    {"triple_laser", "TRIPLE LASER", 1, 5, 5, "BOOSTS VOLLEY DAMAGE AND ADDS A THIRD LASER AT RANK 5."},
    // Branch 2: Afterburners
    {"thrusters", "THRUSTERS", 2, 0, 5, "INCREASES TOP FLIGHT SPEED."},
    {"gyro_jets", "GYRO JETS", 2, 1, 5, "IMPROVES SHIP HANDLING AND TURN RESPONSE."},
    {"slipstream", "SLIPSTREAM", 2, 2, 5, "ADDS DODGE CHANCE TO EVADE INCOMING FIRE."},
    {"kill_surge", "KILL SURGE", 2, 3, 5, "KILLS GRANT A SHORT SPEED BURST FOR 2.5 SECONDS."},
    {"impulse_tap", "IMPULSE TAP", 2, 4, 5, "DOUBLE TAPPING A DIRECTION TRIGGERS A SHORT IMPULSE BOOST."},
    {"apex_velocity", "APEX VELOCITY", 2, 5, 5, "DEALS BONUS DAMAGE WHILE MOVING AT HIGH SPEED."},
}};

constexpr std::array<SkillSpec, kClassSkillCount> kVanguardSkills{{
    // Branch 0: Bulwark
    {"dome_extender", "DOME EXTENDER", 0, 0, 5, "EXTENDS BULWARK DOME DURATION."},
    {"wide_dome", "WIDE DOME", 0, 1, 5, "EXPANDS BULWARK DOME RADIUS TO COVER MORE SPACE."},
    {"counter_flak", "COUNTER FLAK", 0, 2, 5, "SHOTS REFLECTED BY BULWARK DEAL MUCH HIGHER DAMAGE."},
    {"dome_charger", "DOME CHARGER", 0, 3, 5, "RAISES SPECIAL CHARGE RATE FOR MORE FREQUENT DOMES."},
    {"repair_dome", "REPAIR DOME", 0, 4, 5, "ACTIVATING BULWARK REPAIRS 1 HULL POINT ON COOLDOWN."},
    {"aegis_nova", "AEGIS NOVA", 0, 5, 5, "WHEN BULWARK ENDS IT RELEASES A RING OF HEAVY FLAK."},
    // Branch 1: Fortress
    {"reinforced_hull", "REINFORCED HULL", 1, 0, 5, "ADDS MAXIMUM HULL POINTS TO THE SHIP FRAME."},
    {"reactive_plate", "REACTIVE PLATE", 1, 1, 5, "ADDS ARMOUR DAMAGE REDUCTION AGAINST INCOMING HITS."},
    {"shield_capacitor", "SHIELD CAP", 1, 2, 5, "SPEEDS UP SHIELD LAYER RECHARGE TIME."},
    {"extra_layer", "EXTRA LAYER", 1, 3, 5, "GRANTS 1 SHIELD LAYER PLUS EXTRA ARMOUR AND RECHARGE."},
    {"field_repair", "FIELD REPAIR", 1, 4, 5, "AUTOMATICALLY REPAIRS 1 HULL POINT BETWEEN WAVES."},
    {"unbreakable", "UNBREAKABLE", 1, 5, 5, "EXTENDS HIT INVULNERABILITY AND CLEARS NEARBY SHOTS."},
    // Branch 2: Broadside
    {"heavy_shells", "HEAVY SHELLS", 2, 0, 5, "INCREASES PRIMARY CANNON DAMAGE."},
    {"side_cannons", "SIDE CANNONS", 2, 1, 5, "FIRES ANGLED SIDE CANNON SHOTS ON PERIODIC VOLLEYS."},
    {"ramming_prow", "RAMMING PROW", 2, 2, 5, "DEALS HEAVY RAM DAMAGE AND HALVES SELF DAMAGE AT RANK 3."},
    {"ordnance_bay", "ORDNANCE BAY", 2, 3, 5, "ADDS BOMBS AT RANKS 1 3 5 AND BOOSTS BOMB DAMAGE."},
    {"kinetic_feedback", "KINETIC CHARGE", 2, 4, 5, "BLOCKED OR REFLECTED SHOTS BUILD FREE SMART BOMBS."},
    {"full_salvo", "FULL SALVO", 2, 5, 5, "SIDE CANNONS HIT HARDER AND FIRE TWIN FLANKING BURSTS."},
}};

constexpr std::array<SkillSpec, kClassSkillCount> kPhantomSkills{{
    // Branch 0: Phase
    {"long_blink", "LONG BLINK", 0, 0, 5, "EXTENDS PHASE DRIFT TELEPORT DISTANCE."},
    {"phase_capacitor", "PHASE CAP", 0, 1, 5, "RAISES SPECIAL CHARGE RATE FOR FASTER PHASE DRIFT."},
    {"ghost_frame", "GHOST FRAME", 0, 2, 5, "EXTENDS INVULNERABILITY AFTER PHASE DRIFT."},
    {"phase_shift", "PHASE SHIFT", 0, 3, 5, "ADDS DODGE CHANCE TO SLIP PAST ENEMY SHOTS."},
    {"phase_mine", "PHASE MINE", 0, 4, 5, "BLINKING LEAVES A PLASMA MINE THAT DETONATES FOR AREA DMG."},
    {"blink_refund", "BLINK REFUND", 0, 5, 5, "PHASE DRIFT REFUNDS SPECIAL CHARGE FOR RAPID BLINKS."},
    // Branch 1: Graze
    {"graze_field", "GRAZE FIELD", 1, 0, 5, "WIDENS THE NEAR MISS GRAZE RING AROUND THE SHIP."},
    {"siphon_charge", "SIPHON CHARGE", 1, 1, 5, "GAINS EXTRA SPECIAL CHARGE FROM EVERY GRAZED SHOT."},
    {"edge_adrenaline", "EDGE RUSH", 1, 2, 5, "GRAZING BOOSTS FIRE RATE FOR 2.5 SECONDS."},
    {"razor_edge", "RAZOR EDGE", 1, 3, 5, "GRAZING BOOSTS CRITICAL CHANCE FOR 2.5 SECONDS."},
    {"graze_salvage", "GRAZE SALVAGE", 1, 4, 5, "REPEATED GRAZES AWARD BONUS SALVAGE AND XP."},
    {"tempest_graze", "TEMPEST GRAZE", 1, 5, 5, "REPEATED GRAZES AUTO LAUNCH HOMING WISP BOLTS."},
    // Branch 2: Echoes
    {"homing_optics", "HOMING OPTICS", 2, 0, 5, "INCREASES PRIMARY BOLT DAMAGE."},
    {"extra_echoes", "EXTRA ECHOES", 2, 1, 5, "SPAWNS MORE AFTERIMAGES ON BLINK WITH STRONGER BOLTS."},
    {"firing_echoes", "FIRING ECHOES", 2, 2, 5, "AFTERIMAGES FIRE A SECOND SEEKING VOLLEY BEFORE FADING."},
    {"phantom_haste", "PHANTOM HASTE", 2, 3, 5, "INCREASES TOP FLIGHT SPEED AND HANDLING."},
    {"holo_decoy", "HOLO DECOY", 2, 4, 5, "PHASE DRIFT LEAVES A DECOY THAT DRAWS ENEMY AIMED FIRE."},
    {"echo_swarm", "ECHO SWARM", 2, 5, 5, "BLINKS AND EXPIRING DECOYS LAUNCH A SWARM OF WISP BOLTS."},
}};

std::int64_t xp_step(int level) {
    // Lv 1->2 is 1,800 XP and each step is 1,350 longer than the last: level 3 after the first
    // mission, about 6 after six, and 600,300 XP in all for level 30.
    return 1800 + static_cast<std::int64_t>(level - 1) * 1350;
}

/// The curve before that, only to read old pilots: 216,920 XP in all for level 30.
std::int64_t old_xp_step(int level) {
    const auto d = static_cast<std::int64_t>(level - 1);
    return 200 + d * 140 + d * d * 20;
}

}  // namespace

std::int64_t xp_for_level(int level) {
    const int lv = std::clamp(level, 1, kMaxPilotLevel);
    std::int64_t total = 0;
    for (int i = 1; i < lv; ++i) {
        total += xp_step(i);
    }
    return total;
}

std::int64_t xp_from_old_curve(std::int64_t old_xp) {
    std::int64_t left = std::clamp(old_xp, std::int64_t{0}, kMaxPilotXp);
    for (int lv = 1; lv < kMaxPilotLevel; ++lv) {
        const std::int64_t step = old_xp_step(lv);
        if (left < step) {
            return xp_for_level(lv) + left * xp_step(lv) / step;
        }
        left -= step;
    }
    return std::min(xp_for_level(kMaxPilotLevel) + left, kMaxPilotXp);  // past the last level
}

int pilot_level(std::int64_t xp) {
    const std::int64_t clamped = std::clamp(xp, std::int64_t{0}, kMaxPilotXp);
    int lv = 1;
    std::int64_t threshold = 0;
    while (lv < kMaxPilotLevel) {
        const std::int64_t next = threshold + xp_step(lv);
        if (clamped < next) {
            break;
        }
        threshold = next;
        ++lv;
    }
    return lv;
}

float level_progress(std::int64_t xp) {
    const int lv = pilot_level(xp);
    if (lv >= kMaxPilotLevel) {
        return 1.0f;
    }
    const std::int64_t cur = xp_for_level(lv);
    const std::int64_t next = xp_for_level(lv + 1);
    const std::int64_t span = std::max<std::int64_t>(next - cur, 1);
    return std::clamp(static_cast<float>(xp - cur) / static_cast<float>(span), 0.0f, 1.0f);
}

int total_skill_points(int level) { return std::clamp(level, 1, kMaxPilotLevel) - 1; }

int spent_skill_points(const SkillRanks& ranks) {
    int sum = 0;
    for (int r : ranks) {
        sum += std::clamp(r, 0, kMaxSkillRank);
    }
    return sum;
}

int branch_points(const SkillRanks& ranks, int branch) {
    if (branch < 0 || branch >= kSkillBranches) {
        return 0;
    }
    int sum = 0;
    for (int t = 0; t < kSkillsPerBranch; ++t) {
        sum += std::clamp(ranks[static_cast<std::size_t>(skill_index(branch, t))], 0, kMaxSkillRank);
    }
    return sum;
}

int available_skill_points(int level, const SkillRanks& ranks) {
    return std::max(0, total_skill_points(level) - spent_skill_points(ranks));
}

std::array<std::string_view, kSkillBranches> branch_names(Hull hull) {
    switch (hull) {
        case Hull::Lance: return kStrikerBranches;
        case Hull::Aegis: return kVanguardBranches;
        case Hull::Wisp: return kPhantomBranches;
    }
    return kStrikerBranches;
}

std::span<const SkillSpec> class_skills(Hull hull) {
    switch (hull) {
        case Hull::Lance: return kStrikerSkills;
        case Hull::Aegis: return kVanguardSkills;
        case Hull::Wisp: return kPhantomSkills;
    }
    return kStrikerSkills;
}

std::optional<int> find_skill(Hull hull, std::string_view key) {
    const auto list = class_skills(hull);
    for (int i = 0; i < static_cast<int>(list.size()); ++i) {
        if (list[static_cast<std::size_t>(i)].key == key) {
            return i;
        }
    }
    return std::nullopt;
}

bool skill_unlocked(const SkillRanks& ranks, int index) {
    if (index < 0 || index >= kClassSkillCount) {
        return false;
    }
    const int branch = index / kSkillsPerBranch;
    const int tier = index % kSkillsPerBranch;
    return branch_points(ranks, branch) >= kSkillTierReq[static_cast<std::size_t>(tier)];
}

bool can_invest_skill(int level, const SkillRanks& ranks, int index) {
    if (index < 0 || index >= kClassSkillCount) {
        return false;
    }
    if (available_skill_points(level, ranks) <= 0) {
        return false;
    }
    if (!skill_unlocked(ranks, index)) {
        return false;
    }
    return ranks[static_cast<std::size_t>(index)] < kMaxSkillRank;
}

bool invest_skill(int level, SkillRanks& ranks, int index) {
    if (!can_invest_skill(level, ranks, index)) {
        return false;
    }
    ++ranks[static_cast<std::size_t>(index)];
    return true;
}

std::int64_t respec_cost(int level) {
    const int lv = std::clamp(level, 1, kMaxPilotLevel);
    return 100 + static_cast<std::int64_t>(lv - 1) * 75;
}

bool can_respec_skills(int level, const SkillRanks& ranks, std::int64_t wallet) {
    return spent_skill_points(ranks) > 0 && wallet >= respec_cost(level);
}

bool respec_skills(int level, SkillRanks& ranks, std::int64_t& wallet) {
    if (!can_respec_skills(level, ranks, wallet)) {
        return false;
    }
    add_salvage(wallet, -respec_cost(level));
    ranks.fill(0);
    return true;
}

void sanitize_skills(int level, SkillRanks& ranks) {
    // Walk tier-by-tier per branch so deeper tiers cannot stay funded if prerequisites are missing.
    int budget = total_skill_points(level);
    SkillRanks clean{};
    for (int b = 0; b < kSkillBranches; ++b) {
        int in_branch = 0;
        for (int t = 0; t < kSkillsPerBranch; ++t) {
            const auto idx = static_cast<std::size_t>(skill_index(b, t));
            if (in_branch < kSkillTierReq[static_cast<std::size_t>(t)]) {
                break;
            }
            const int want = std::clamp(ranks[idx], 0, kMaxSkillRank);
            const int take = std::min(want, budget);
            clean[idx] = take;
            in_branch += take;
            budget -= take;
        }
    }
    ranks = clean;
}

ShipStats skill_stats(Hull hull, const SkillRanks& ranks) {
    ShipStats out;
    auto r = [&](auto id) { return std::clamp(ranks[static_cast<std::size_t>(static_cast<int>(id))], 0, kMaxSkillRank); };
    auto add = [&](PartStat stat, int delta) {
        if (delta <= 0) {
            return;
        }
        const auto i = static_cast<std::size_t>(stat);
        out.bonus[i] = std::min(out.bonus[i] + delta, stat_spec(stat).max);
    };
    switch (hull) {
        case Hull::Lance: {
            using S = StrikerSkill;
            add(SpecialCharge, r(S::Capacitor) * 8);
            add(CritChance, r(S::SharpOptics) * 4);
            add(CritDamage, r(S::Deadeye) * 15);
            add(Damage, r(S::HighVelocity) * 6 + r(S::TripleLaser) * 4);
            add(FireRate, r(S::RapidCycler) * 5);
            add(Speed, r(S::Thrusters) * 4);
            add(Handling, r(S::GyroJets) * 8);
            add(Dodge, r(S::Slipstream) * 3);
            break;
        }
        case Hull::Aegis: {
            using S = VanguardSkill;
            add(SpecialCharge, r(S::DomeCharger) * 8);
            add(HullPoints, r(S::ReinforcedHull));
            add(DamageReduction, r(S::ReactivePlate) * 4 + std::max(0, r(S::ExtraLayer) - 1) * 3);
            add(ShieldRecharge, r(S::ShieldCapacitor) * 12 + std::max(0, r(S::ExtraLayer) - 1) * 8);
            add(Shield, r(S::ExtraLayer) > 0 ? 1 : 0);
            add(Damage, r(S::HeavyShells) * 6);
            add(Bombs, (r(S::OrdnanceBay) + 1) / 2);  // +1 at ranks 1, 3, 5
            break;
        }
        case Hull::Wisp: {
            using S = PhantomSkill;
            add(SpecialCharge, r(S::PhaseCapacitor) * 8);
            add(Dodge, r(S::PhaseShift) * 4);
            add(GrazeRadius, r(S::GrazeField) * 4);
            add(Damage, r(S::HomingOptics) * 6);
            add(Speed, r(S::PhantomHaste) * 4);
            add(Handling, r(S::PhantomHaste) * 6);
            break;
        }
    }
    return out;
}

ShipStats combined_stats(Hull hull, const Parts& parts, const SkillRanks& ranks) {
    ShipStats out = ship_stats(parts);
    const ShipStats sk = skill_stats(hull, ranks);
    for (const auto& spec : kPartStats) {
        const auto i = static_cast<std::size_t>(spec.stat);
        out.bonus[i] = std::min(out.bonus[i] + sk.bonus[i], spec.max);
    }
    return out;
}

std::int64_t mission_xp_bonus(int bosses_defeated, bool extracted) {
    if (bosses_defeated <= 0) {
        return 0;
    }
    return static_cast<std::int64_t>(bosses_defeated) * 250 + (extracted ? 250 : 0);
}

std::string skill_rank_summary(Hull hull, int index, int rank) {
    const int r = std::clamp(rank, 1, kMaxSkillRank);
    switch (hull) {
        case Hull::Lance:
            switch (static_cast<StrikerSkill>(index)) {
                case StrikerSkill::Capacitor: return std::format("+{}% SPECIAL CHARGE", r * 8);
                case StrikerSkill::QuickCharge: return std::format("-{}% CHARGE TIME", r * 12);
                case StrikerSkill::WideBeam: return std::format("+{} BEAM WIDTH", r * 8);
                case StrikerSkill::ShieldBreaker: return std::format("PIERCE SHIELDS +{}% BEAM DMG", r * 20);
                case StrikerSkill::Overcharge: return std::format("REFUND {}% CHARGE ON FIRE", r * 8);
                case StrikerSkill::TwinLance: return std::format("TWIN FLANK BEAMS AT {}% DMG", 25 + r * 15);
                case StrikerSkill::SharpOptics: return std::format("+{}% CRIT CHANCE", r * 4);
                case StrikerSkill::Deadeye: return std::format("+{}% CRIT DAMAGE", r * 15);
                case StrikerSkill::HighVelocity: return std::format("+{}% PRIMARY DAMAGE", r * 6);
                case StrikerSkill::RapidCycler: return std::format("+{}% FIRE RATE", r * 5);
                case StrikerSkill::ShrapnelKill: return std::format("2 SPLIT BOLTS AT {}.{} DMG", (6 + r * 3) / 10, (6 + r * 3) % 10);
                case StrikerSkill::TripleLaser:
                    return r == 5 ? std::format("+{}% DMG + EXTRA CENTER LASER", r * 4)
                                  : std::format("+{}% DMG - 3RD LASER AT RANK 5", r * 4);
                case StrikerSkill::Thrusters: return std::format("+{}% TOP SPEED", r * 4);
                case StrikerSkill::GyroJets: return std::format("+{}% HANDLING", r * 8);
                case StrikerSkill::Slipstream: return std::format("+{}% DODGE CHANCE", r * 3);
                case StrikerSkill::KillSurge: return std::format("+{}% SPEED FOR 2.5S ON KILL", r * 6);
                case StrikerSkill::ImpulseTap: return std::format("+{}% IMPULSE BOOST ON DOUBLE TAP", 40 + r * 18);
                case StrikerSkill::ApexVelocity: return std::format("+{}% DMG AT HIGH SPEED", r * 6);
            }
            break;
        case Hull::Aegis:
            switch (static_cast<VanguardSkill>(index)) {
                case VanguardSkill::DomeExtender: return std::format("+{}.{}S DOME DURATION", (r * 4) / 10, (r * 4) % 10);
                case VanguardSkill::WideDome: return std::format("+{} DOME RADIUS", r * 8);
                case VanguardSkill::CounterFlak: return std::format("+{}% REFLECTED FLAK DMG", r * 25);
                case VanguardSkill::DomeCharger: return std::format("+{}% SPECIAL CHARGE", r * 8);
                case VanguardSkill::RepairDome: return std::format("HEAL 1 HULL EVERY {}S ON DOME", 26 - r * 4);
                case VanguardSkill::AegisNova: return std::format("RELEASE {} FLAK ON DOME END", 4 + r * 2);
                case VanguardSkill::ReinforcedHull: return std::format("+{} MAX HULL POINTS", r);
                case VanguardSkill::ReactivePlate: return std::format("+{}% ARMOUR REDUCTION", r * 4);
                case VanguardSkill::ShieldCapacitor: return std::format("+{}% SHIELD RECHARGE", r * 12);
                case VanguardSkill::ExtraLayer:
                    return r == 1 ? std::string("+1 SHIELD LAYER")
                                  : std::format("+1 SHIELD +{}% ARMOUR +{}% RECHARGE", (r - 1) * 3, (r - 1) * 8);
                case VanguardSkill::FieldRepair:
                    return r == 5 ? std::string("HEAL 1 HULL AFTER EVERY WAVE")
                                  : std::format("HEAL 1 HULL EVERY {} WAVES", 6 - r);
                case VanguardSkill::Unbreakable: return std::format("+{}.{:02}S INVULN + CLEAR SHOTS", (r * 25) / 100, (r * 25) % 100);
                case VanguardSkill::HeavyShells: return std::format("+{}% PRIMARY DAMAGE", r * 6);
                case VanguardSkill::SideCannons:
                    return r == 5 ? std::string("SIDE CANNONS ON EVERY VOLLEY")
                                  : std::format("SIDE CANNONS EVERY {} VOLLEYS", 6 - r);
                case VanguardSkill::RammingProw:
                    return r >= 3 ? std::format("+{} RAM DMG - HALF SELF DMG", r * 6)
                                  : std::format("+{} RAM DMG", r * 6);
                case VanguardSkill::OrdnanceBay: return std::format("+{} BOMBS  +{}% BOMB DMG", (r + 1) / 2, r * 10);
                case VanguardSkill::KineticFeedback: return std::format("+1 BOMB EVERY {} BLOCKS", 22 - r * 3);
                case VanguardSkill::FullSalvo: return std::format("TWIN SIDE SHOTS +{}% SIDE DMG", r * 25);
            }
            break;
        case Hull::Wisp:
            switch (static_cast<PhantomSkill>(index)) {
                case PhantomSkill::LongBlink: return std::format("+{} BLINK DISTANCE", r * 16);
                case PhantomSkill::PhaseCapacitor: return std::format("+{}% SPECIAL CHARGE", r * 8);
                case PhantomSkill::GhostFrame: return std::format("+{}.{}S BLINK INVULN", r / 10, r % 10);
                case PhantomSkill::PhaseShift: return std::format("+{}% DODGE CHANCE", r * 4);
                case PhantomSkill::PhaseMine: return std::format("MINE {} DMG IN {} RADIUS", 4 + r * 2, 55 + r * 8);
                case PhantomSkill::BlinkRefund: return std::format("REFUND {}% CHARGE ON BLINK", r * 10);
                case PhantomSkill::GrazeField: return std::format("+{} GRAZE RADIUS", r * 4);
                case PhantomSkill::SiphonCharge: return std::format("+{}% CHARGE PER GRAZE", r * 20);
                case PhantomSkill::EdgeAdrenaline: return std::format("+{}% FIRE RATE FOR 2.5S ON GRAZE", r * 8);
                case PhantomSkill::RazorEdge: return std::format("+{}% CRIT CHANCE FOR 2.5S ON GRAZE", r * 6);
                case PhantomSkill::GrazeSalvage: return std::format("+1 SALVAGE +5 XP PER {} GRAZES", 8 - r);
                case PhantomSkill::TempestGraze: return std::format("LAUNCH BOLT PER {} GRAZES", 6 - r);
                case PhantomSkill::HomingOptics: return std::format("+{}% PRIMARY DAMAGE", r * 6);
                case PhantomSkill::ExtraEchoes: return std::format("+{} ECHOES  +{}% ECHO DMG", (r + 1) / 2, r * 10);
                case PhantomSkill::FiringEchoes: return std::format("ECHOES FIRE TWICE +{}% DMG", r * 15);
                case PhantomSkill::PhantomHaste: return std::format("+{}% SPEED  +{}% HANDLING", r * 4, r * 6);
                case PhantomSkill::HoloDecoy: return std::format("DECOY DRAWS FIRE FOR {}.{}S", (15 + r * 5) / 10, (15 + r * 5) % 10);
                case PhantomSkill::EchoSwarm: return std::format("LAUNCH {} SEEKING BOLTS", 2 + r);
            }
            break;
    }
    return "";
}

}  // namespace shooter
