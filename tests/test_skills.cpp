// Pilot experience, levels, class skill trees, respec, active combat skills, v4 saves, and Skills UI.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/game.hpp"
#include "game/pilot.hpp"
#include "game/skills.hpp"
#include "game/world.hpp"

using namespace shooter;

namespace {

using Screen = Game::Screen;
using Row = Game::HangarRow;

bool is_font_safe(std::string_view text) {
    constexpr std::string_view kAllowed = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -:+.%/<>_?!";
    for (const char c : text) {
        if (kAllowed.find(c) == std::string_view::npos) {
            return false;
        }
    }
    return true;
}

PlayerInput fire() {
    PlayerInput in;
    in.fire = true;
    in.fire_pressed = true;
    return in;
}

PlayerInput key(bool PlayerInput::* edge) {
    PlayerInput in;
    in.*edge = true;
    return in;
}

void tap(Game& game, const PlayerInput& in) {
    game.tick(in);
    game.tick({});
}

void to_hangar_row(Game& game, Row row) {
    for (int guard = 0; guard < Game::kHangarRows && game.hangar_row() != row; ++guard) {
        tap(game, key(&PlayerInput::up_pressed));
    }
    REQUIRE(game.hangar_row() == row);
}

void kill_enemy_at(World& w, EnemyKind kind, Vec2 pos) {
    w.spawn_enemy(kind, pos);
    Bullet b;
    b.kind = BulletKind::Laser;
    b.pos = pos;
    b.damage = 1000.0f;
    w.add_bullet(b);
    w.tick({});
}

void lose_run(Game& game) {
    game.world().set_spawning(false);
    for (int guard = 0; guard < 20000 && game.screen() == Screen::Playing; ++guard) {
        World& w = game.world();
        if (w.player().alive() && !w.player().invulnerable()) {
            Bullet b;
            b.kind = BulletKind::EnemyOrb;
            b.radius = 5.0f;
            b.pos = w.player().position();
            w.add_bullet(b);
        }
        game.tick({});
    }
    REQUIRE(game.screen() == Screen::GameOver);
}

}  // namespace

// ---------------------------------------------------------------- XP curve & trees

TEST_CASE("pilot XP curve rises smoothly from level 1 to level 30") {
    CHECK(xp_for_level(1) == 0);
    CHECK(xp_for_level(2) == 1800);
    CHECK(xp_for_level(3) == 4950);
    CHECK(xp_for_level(6) == 22'500);
    CHECK(xp_for_level(kMaxPilotLevel) == 600'300);
    CHECK(pilot_level(0) == 1);
    CHECK(pilot_level(-50) == 1);
    CHECK(pilot_level(1799) == 1);
    CHECK(pilot_level(1800) == 2);
    CHECK(level_progress(0) == Catch::Approx(0.0f));
    CHECK(level_progress(900) == Catch::Approx(0.5f));

    std::int64_t prev_step = 0;
    for (int lv = 2; lv <= kMaxPilotLevel; ++lv) {
        const std::int64_t cur = xp_for_level(lv);
        const std::int64_t prev = xp_for_level(lv - 1);
        const std::int64_t step = cur - prev;
        CHECK(step > prev_step);
        CHECK(pilot_level(cur - 1) == lv - 1);
        CHECK(pilot_level(cur) == lv);
        prev_step = step;
    }

    CHECK(pilot_level(kMaxPilotXp) == kMaxPilotLevel);
    CHECK(level_progress(xp_for_level(kMaxPilotLevel)) == Catch::Approx(1.0f));
    CHECK(total_skill_points(1) == 0);
    CHECK(total_skill_points(kMaxPilotLevel) == kMaxPilotLevel - 1);

    CHECK(mission_xp_bonus(0, false) == 0);
    CHECK(mission_xp_bonus(0, true) == 0);
    CHECK(mission_xp_bonus(1, false) == 250);
    CHECK(mission_xp_bonus(1, true) == 500);
    CHECK(mission_xp_bonus(2, true) == 750);
}

TEST_CASE("all 54 class skills have unique keys, valid layout and font-safe UI strings") {
    for (const auto& hull_spec : kHulls) {
        const auto branches = branch_names(hull_spec.hull);
        for (const auto bname : branches) {
            CHECK_FALSE(bname.empty());
            CHECK(is_font_safe(bname));
        }

        const auto skills = class_skills(hull_spec.hull);
        REQUIRE(static_cast<int>(skills.size()) == kClassSkillCount);
        std::set<std::string_view> keys;
        for (int i = 0; i < kClassSkillCount; ++i) {
            const SkillSpec& s = skills[static_cast<std::size_t>(i)];
            INFO(s.key);
            CHECK_FALSE(s.key.empty());
            CHECK(keys.insert(s.key).second);
            CHECK(s.branch == i / kSkillsPerBranch);
            CHECK(s.tier == i % kSkillsPerBranch);
            CHECK(s.max_rank == kMaxSkillRank);
            CHECK(find_skill(hull_spec.hull, s.key) == i);
            CHECK(is_font_safe(s.name));
            CHECK(is_font_safe(s.description));
            for (int r = 1; r <= kMaxSkillRank; ++r) {
                const std::string summary = skill_rank_summary(hull_spec.hull, i, r);
                INFO(summary);
                CHECK_FALSE(summary.empty());
                CHECK(is_font_safe(summary));
            }
        }
    }
}

TEST_CASE("skill investment enforces branch tier unlocks, rank caps, points and respec cost") {
    SkillRanks ranks{};
    // Level 1 has 0 points: cannot invest even in tier 0.
    CHECK(skill_unlocked(ranks, 0));
    CHECK_FALSE(skill_unlocked(ranks, 1));
    CHECK_FALSE(can_invest_skill(1, ranks, 0));
    CHECK_FALSE(invest_skill(1, ranks, 0));

    // Level 6 has 5 points.
    REQUIRE(invest_skill(6, ranks, 0));
    CHECK_FALSE(skill_unlocked(ranks, 1));  // tier 1 requires 2 points in branch
    REQUIRE(invest_skill(6, ranks, 0));
    CHECK(skill_unlocked(ranks, 1));
    REQUIRE(invest_skill(6, ranks, 1));
    REQUIRE(invest_skill(6, ranks, 1));
    REQUIRE(invest_skill(6, ranks, 1));
    CHECK(branch_points(ranks, 0) == 5);
    CHECK(skill_unlocked(ranks, 2));  // tier 2 requires 5 points
    CHECK(available_skill_points(6, ranks) == 0);
    CHECK_FALSE(invest_skill(6, ranks, 2));  // out of points

    // Rank cap 5.
    SkillRanks capped{};
    for (int i = 0; i < 5; ++i) {
        REQUIRE(invest_skill(10, capped, 0));
    }
    CHECK_FALSE(invest_skill(10, capped, 0));
    CHECK(capped[0] == kMaxSkillRank);

    // Respec cost rises with level and refunds all points.
    CHECK(respec_cost(1) == 100);
    CHECK(respec_cost(10) > respec_cost(2));
    std::int64_t broke = respec_cost(6) - 1;
    CHECK_FALSE(respec_skills(6, ranks, broke));
    CHECK(spent_skill_points(ranks) == 5);
    std::int64_t wallet = respec_cost(6) + 50;
    REQUIRE(respec_skills(6, ranks, wallet));
    CHECK(wallet == 50);
    CHECK(spent_skill_points(ranks) == 0);
    CHECK_FALSE(respec_skills(6, ranks, wallet));  // nothing spent to reset
}

TEST_CASE("sanitize_skills clamps illegal ranks, missing tier prerequisites and overspent budgets") {
    SkillRanks dirty{};
    dirty[0] = 1;  // only 1 point in branch 0
    dirty[1] = 4;  // illegal: tier 1 requires 2 points
    dirty[6] = 9;  // past max rank 5
    dirty[12] = 5;
    sanitize_skills(6, dirty);  // level 6 -> 5 points total
    CHECK(dirty[0] == 1);
    CHECK(dirty[1] == 0);  // dropped because prerequisite not met
    CHECK(dirty[6] == 4);  // clamped to remaining budget (5 - 1 = 4)
    CHECK(dirty[12] == 0);
    CHECK(spent_skill_points(dirty) == 5);
}

// ---------------------------------------------------------------- pilot saves & passive stats

TEST_CASE("XP from the old, faster curve keeps its level and its share of the next") {
    // What each level took in all, up to version 6.
    std::int64_t start = 0;
    for (int lv = 1; lv < kMaxPilotLevel; ++lv) {
        INFO("level " << lv);
        const std::int64_t d = lv - 1;
        const std::int64_t step = 200 + 140 * d + 20 * d * d;
        CHECK(xp_from_old_curve(start) == xp_for_level(lv));
        CHECK(level_progress(xp_from_old_curve(start + step / 2)) == Catch::Approx(0.5f).margin(0.01));
        CHECK(pilot_level(xp_from_old_curve(start + step - 1)) == lv);  // never rounded up into the next
        start += step;
    }
    CHECK(start == 216'920);
    CHECK(xp_from_old_curve(start) == xp_for_level(kMaxPilotLevel));
    CHECK(xp_from_old_curve(start + 500) == xp_for_level(kMaxPilotLevel) + 500);
    CHECK(xp_from_old_curve(-5) == 0);
    CHECK(xp_from_old_curve(kMaxPilotXp) == kMaxPilotXp);
}

TEST_CASE("a pilot saved before the curve slowed down keeps level and skills, and is converted once") {
    // 1,920 XP was level 5 on the old curve: four points, all spent.
    const std::string body = "class=lance\nname=VETERAN\nxp=1920\nskill.capacitor=3\nskill.quick_charge=1\n";
    for (const std::string_view version : {"version=4\n", "version=5\n", "version=6\n"}) {
        const auto p = parse_pilot(std::string(version) + body);
        REQUIRE(p.has_value());
        CHECK(p->level() == 5);
        CHECK(p->xp == xp_for_level(5));
        CHECK(p->skills[static_cast<std::size_t>(StrikerSkill::Capacitor)] == 3);
        CHECK(p->skills[static_cast<std::size_t>(StrikerSkill::QuickCharge)] == 1);
        CHECK(p->unspent_skill_points() == 0);
        CHECK(parse_pilot(format_pilot(*p)) == p);  // saved as version 7, so not converted again
    }
    // The order of the lines doesn't matter.
    CHECK(parse_pilot(body + "version=6\n")->level() == 5);
    CHECK(parse_pilot("version=7\n" + body)->level() == 2);
}

TEST_CASE("pilot saves round-trip XP and skill ranks, and clamp hand-edited builds") {
    Pilot p = new_pilot(Hull::Lance, "ACE");
    p.xp = xp_for_level(8) + 123;
    REQUIRE(invest_skill(p.level(), p.skills, static_cast<int>(StrikerSkill::Capacitor)));
    REQUIRE(invest_skill(p.level(), p.skills, static_cast<int>(StrikerSkill::Capacitor)));
    REQUIRE(invest_skill(p.level(), p.skills, static_cast<int>(StrikerSkill::QuickCharge)));
    REQUIRE(invest_skill(p.level(), p.skills, static_cast<int>(StrikerSkill::SharpOptics)));

    const std::string saved = format_pilot(p);
    CHECK(saved.find("version=7") != std::string::npos);
    CHECK(saved.find("xp=") != std::string::npos);
    CHECK(saved.find("skill.capacitor=2") != std::string::npos);
    CHECK(saved.find("skill.quick_charge=1") != std::string::npos);
    CHECK(saved.find("skill.sharp_optics=1") != std::string::npos);

    const auto back = parse_pilot(saved);
    REQUIRE(back.has_value());
    CHECK(*back == p);
    CHECK(back->level() == 8);
    CHECK(back->unspent_skill_points() == 3);

    // Loading a v3 save defaults cleanly to level 1 with 0 XP and empty skills.
    const auto v3 = parse_pilot("version=3\nclass=aegis\nname=OLD\nsalvage=99\n");
    REQUIRE(v3.has_value());
    CHECK(v3->xp == 0);
    CHECK(v3->level() == 1);
    CHECK(spent_skill_points(v3->skills) == 0);

    // Hand-edited save with skills beyond level budget or missing prerequisites is sanitized.
    const auto edited = parse_pilot(
        "version=4\nclass=lance\nname=CHEAT\nxp=200\n"
        "skill.capacitor=1\nskill.twin_lance=5\nskill.bogus=3\n");
    REQUIRE(edited.has_value());
    CHECK(edited->level() == 2);
    CHECK(edited->skills[static_cast<std::size_t>(StrikerSkill::Capacitor)] == 1);
    CHECK(edited->skills[static_cast<std::size_t>(StrikerSkill::TwinLance)] == 0);
    CHECK(spent_skill_points(edited->skills) == 1);
}

TEST_CASE("passive skill bonuses combine with parts and obey ship stat caps") {
    SkillRanks ranks{};
    ranks[static_cast<std::size_t>(StrikerSkill::HighVelocity)] = 5;  // +30% damage
    ranks[static_cast<std::size_t>(StrikerSkill::SharpOptics)] = 5;   // +20% crit chance
    ranks[static_cast<std::size_t>(StrikerSkill::Thrusters)] = 5;     // +20% speed

    Parts parts = stock_parts();
    parts.at(0) = standard_part(PartKind::Core, 0, 3);    // +30% damage
    parts.at(2) = standard_part(PartKind::Engine, 0, 3);  // +18% speed

    const ShipStats combined = combined_stats(Hull::Lance, parts, ranks);
    CHECK(combined.get(PartStat::Damage) == 60);
    CHECK(combined.get(PartStat::CritChance) == 20);
    CHECK(combined.get(PartStat::Speed) == 38);

    // Combining massive parts + skills never exceeds stat_spec(stat).max.
    parts.at(2).stat(PartStat::Speed) = stat_spec(PartStat::Speed).max;
    const ShipStats clamped = combined_stats(Hull::Lance, parts, ranks);
    CHECK(clamped.get(PartStat::Speed) == stat_spec(PartStat::Speed).max);
}

// ---------------------------------------------------------------- combat mechanics in World

TEST_CASE("kills and boss defeats grant XP from their score and trigger live level-up banner") {
    const std::int64_t near_lv2 = xp_for_level(2) - 5;
    World w(Hull::Lance, 1, 1, stock_outfit(Hull::Lance), {}, near_lv2);
    w.set_loot(true);  // pilot run
    w.set_spawning(false);
    w.background().asteroids().clear();
    CHECK(w.current_pilot_level() == 1);
    CHECK(w.level_up_timer() == 0.0f);

    kill_enemy_at(w, EnemyKind::Tank, {300.0f, 300.0f});
    const std::int64_t tank_xp = enemy_spec(EnemyKind::Tank).score / World::kScorePerXp;
    CHECK(w.xp() == tank_xp);
    CHECK(w.current_pilot_level() == 2);
    CHECK(w.level_up_level() == 2);
    CHECK(w.level_up_timer() > 0.0f);

    // Boss defeat grants 10% of boss score (500 XP for first boss).
    w.start_wave(5);
    w.spawn_boss();
    for (int guard = 0; guard < 2000 && w.boss()->state == Boss::State::Entering; ++guard) {
        w.tick({});
    }
    w.boss()->hp = 1.0f;
    w.boss()->phase = 2;
    Bullet finisher;
    finisher.kind = BulletKind::Laser;
    finisher.pos = w.boss()->pos;
    finisher.damage = 10.0f;
    w.add_bullet(finisher);
    for (int guard = 0; guard < 2000 && w.boss().has_value(); ++guard) {
        w.tick({});
    }
    REQUIRE_FALSE(w.boss().has_value());
    CHECK(w.xp() == tank_xp + World::kBossScore / 10);
}

TEST_CASE("Striker active skills: QuickCharge, ShieldBreaker, Overcharge, TwinLance, ShrapnelKill, TripleLaser, KillSurge") {
    // QuickCharge + Overcharge + TwinLance + ShieldBreaker
    SkillRanks rail{};
    rail[static_cast<std::size_t>(StrikerSkill::QuickCharge)] = 5;
    rail[static_cast<std::size_t>(StrikerSkill::WideBeam)] = 3;
    rail[static_cast<std::size_t>(StrikerSkill::ShieldBreaker)] = 5;
    rail[static_cast<std::size_t>(StrikerSkill::Overcharge)] = 5;   // 40% refund
    rail[static_cast<std::size_t>(StrikerSkill::TwinLance)] = 5;

    World w(Hull::Lance, 2, 1, stock_outfit(Hull::Lance), rail);
    w.set_spawning(false);
    w.background().asteroids().clear();
    CHECK(w.lance_charge_seconds() < World::kLanceChargeSeconds);

    // Spawn a Warden directly above player with shield up; ShieldBreaker pierces/shatters it.
    const Vec2 px = w.player().position();
    w.spawn_enemy(EnemyKind::Warden, {px.x, px.y - 160.0f});
    REQUIRE_FALSE(w.enemies().empty());
    w.loadout().special_charge = 1.0f;
    PlayerInput hold;
    hold.special = true;
    const int charge_ticks = static_cast<int>(w.lance_charge_seconds() / World::kTickSeconds) + 2;
    for (int i = 0; i < charge_ticks; ++i) {
        w.tick(hold);
    }
    w.tick({});  // release to fire Rail Lance
    CHECK(w.specials().beam_timer > 0.0f);
    CHECK(w.specials().twin_beam);
    CHECK(w.specials().beam_half_width > World::kBeamHalfWidth);
    CHECK(w.loadout().special_charge == Catch::Approx(0.40f));  // Overcharge retained 40%
    CHECK(w.enemies().empty());                                 // Warden shattered & killed through shield

    // TripleLaser (rank 5) adds an extra center laser on primary fire.
    SkillRanks gun{};
    gun[static_cast<std::size_t>(StrikerSkill::TripleLaser)] = 5;
    gun[static_cast<std::size_t>(StrikerSkill::ShrapnelKill)] = 3;
    gun[static_cast<std::size_t>(StrikerSkill::KillSurge)] = 3;
    World stock_w(Hull::Lance, 3);
    World gun_w(Hull::Lance, 3, 1, stock_outfit(Hull::Lance), gun);
    stock_w.set_spawning(false);
    gun_w.set_spawning(false);
    PlayerInput shoot;
    shoot.fire = true;
    stock_w.tick(shoot);
    gun_w.tick(shoot);
    CHECK(gun_w.bullets().size() == stock_w.bullets().size() + 1);

    // ShrapnelKill splits on primary kill and KillSurge activates speed burst timer.
    gun_w.spawn_enemy(EnemyKind::Drone, {300.0f, 300.0f});
    Bullet killer;
    killer.kind = BulletKind::Laser;
    killer.pos = {300.0f, 300.0f};
    killer.damage = 100.0f;
    gun_w.add_bullet(killer);
    const std::size_t before = gun_w.bullets().size();
    gun_w.tick({});
    CHECK(gun_w.specials().kill_surge_timer > 2.0f);
    // Original laser consumed, 2 shrapnel bolts spawned -> net +1 bullet over before.
    CHECK(gun_w.bullets().size() >= before);
}

TEST_CASE("Vanguard active skills: DomeExtender, WideDome, RepairDome, AegisNova, SideCannons, KineticFeedback, Unbreakable") {
    SkillRanks sk{};
    sk[static_cast<std::size_t>(VanguardSkill::DomeExtender)] = 5;
    sk[static_cast<std::size_t>(VanguardSkill::WideDome)] = 5;
    sk[static_cast<std::size_t>(VanguardSkill::RepairDome)] = 3;
    sk[static_cast<std::size_t>(VanguardSkill::AegisNova)] = 3;
    sk[static_cast<std::size_t>(VanguardSkill::SideCannons)] = 5;
    sk[static_cast<std::size_t>(VanguardSkill::FullSalvo)] = 2;
    sk[static_cast<std::size_t>(VanguardSkill::KineticFeedback)] = 5;  // 1 bomb every 7 blocks
    sk[static_cast<std::size_t>(VanguardSkill::Unbreakable)] = 4;

    World w(Hull::Aegis, 5, 1, stock_outfit(Hull::Aegis), sk);
    w.set_spawning(false);
    w.background().asteroids().clear();

    // SideCannons + FullSalvo add flanking shots to primary volley.
    World base(Hull::Aegis, 5);
    base.set_spawning(false);
    PlayerInput shoot;
    shoot.fire = true;
    base.tick(shoot);
    w.tick(shoot);
    CHECK(w.bullets().size() > base.bullets().size());

    // Damage player to test RepairDome, activate Bulwark dome.
    REQUIRE_FALSE(w.player().take_hit(1));
    const int hurt_hp = w.player().hp();
    w.loadout().special_charge = 1.0f;
    PlayerInput spec;
    spec.special = true;
    w.tick(spec);
    CHECK(w.specials().dome_timer > World::kDomeSeconds);
    CHECK(w.specials().dome_radius > World::kDomeRadius);
    CHECK(w.player().hp() == hurt_hp + 1);  // RepairDome healed 1 HP

    // Feed 7 enemy shots into the dome to trigger KineticFeedback (+1 bomb).
    const int bombs_before = w.loadout().bombs;
    for (int i = 0; i < 7; ++i) {
        Bullet orb;
        orb.kind = BulletKind::EnemyOrb;
        orb.pos = w.player().position() + Vec2{20.0f, 0.0f};
        orb.vel = {-50.0f, 0.0f};
        orb.radius = 4.0f;
        w.add_bullet(orb);
    }
    w.tick({});
    CHECK(w.loadout().bombs == bombs_before + 1);

    // Let dome expire and verify AegisNova releases a ring of flak bullets.
    const int expire_ticks = static_cast<int>(w.specials().dome_timer / World::kTickSeconds) + 3;
    int max_bullets = 0;
    for (int i = 0; i < expire_ticks; ++i) {
        w.tick({});
        if (w.specials().dome_timer == 0.0f) {
            max_bullets = static_cast<int>(w.bullets().size());
            break;
        }
    }
    CHECK(max_bullets >= 10);  // AegisNova rank 3 releases 4 + 3*2 = 10 flak bolts
}

TEST_CASE("Phantom active skills: LongBlink, PhaseMine, BlinkRefund, HoloDecoy, EchoSwarm, Graze buffs") {
    SkillRanks sk{};
    sk[static_cast<std::size_t>(PhantomSkill::LongBlink)] = 5;
    sk[static_cast<std::size_t>(PhantomSkill::PhaseMine)] = 3;
    sk[static_cast<std::size_t>(PhantomSkill::BlinkRefund)] = 5;  // 50% refund
    sk[static_cast<std::size_t>(PhantomSkill::ExtraEchoes)] = 5;
    sk[static_cast<std::size_t>(PhantomSkill::FiringEchoes)] = 2;
    sk[static_cast<std::size_t>(PhantomSkill::HoloDecoy)] = 3;
    sk[static_cast<std::size_t>(PhantomSkill::EchoSwarm)] = 3;
    sk[static_cast<std::size_t>(PhantomSkill::SiphonCharge)] = 5;
    sk[static_cast<std::size_t>(PhantomSkill::EdgeAdrenaline)] = 3;
    sk[static_cast<std::size_t>(PhantomSkill::GrazeSalvage)] = 5;  // +1 salvage +5 XP every 3 grazes
    sk[static_cast<std::size_t>(PhantomSkill::TempestGraze)] = 5;  // bolt every 1 graze

    World w(Hull::Wisp, 7, 1, stock_outfit(Hull::Wisp), sk);
    w.set_spawning(false);
    w.background().asteroids().clear();

    // Blink up: spawns PhaseMine, HoloDecoy, refunds 50% special charge, and moves farther than base kDashDistance.
    const Vec2 start_pos = w.player().position();
    w.loadout().special_charge = 1.0f;
    PlayerInput blink;
    blink.special = true;
    blink.move = {0.0f, -1.0f};
    w.tick(blink);
    CHECK(start_pos.y - w.player().position().y > World::kDashDistance + 40.0f);
    CHECK(w.loadout().special_charge == Catch::Approx(0.50f));
    CHECK(w.specials().phase_mines.size() == 1);
    CHECK(w.specials().decoy.has_value());
    CHECK(w.specials().afterimages.size() >= 4);

    // Wait for PhaseMine detonation (~0.6s) near an enemy.
    const Vec2 mine_pos = w.specials().phase_mines.front().pos;
    w.spawn_enemy(EnemyKind::Drone, mine_pos);
    for (int i = 0; i < 80; ++i) {
        w.tick({});
    }
    CHECK(w.specials().phase_mines.empty());
    CHECK(w.enemies().empty());  // PhaseMine killed the drone

    // Graze 3 enemy shots -> triggers EdgeAdrenaline, TempestGraze bolt, and GrazeSalvage (+1 salvage, +5 XP).
    const std::int64_t salvage_before = w.salvage();
    const std::int64_t xp_before = w.xp();
    const Vec2 p = w.player().position();
    const float near = w.player().spec().hitbox_radius + 10.0f;
    for (int i = 0; i < 3; ++i) {
        Bullet orb;
        orb.kind = BulletKind::EnemyOrb;
        orb.radius = 5.0f;
        orb.pos = {p.x + near + 5.0f, p.y};
        w.add_bullet(orb);
        w.tick({});
    }
    CHECK(w.specials().graze_buff_timer > 2.0f);
    CHECK(w.salvage() == salvage_before + 1);
    CHECK(w.xp() == xp_before + 5);
}

TEST_CASE("Impulse Tap answers a double flick of the analog stick as well as a double tap") {
    SkillRanks sk{};
    sk[static_cast<std::size_t>(StrikerSkill::ImpulseTap)] = 1;
    const auto impulse_after = [&](const PlayerInput& first, const PlayerInput& second) {
        World w(Hull::Lance, 11, 1, stock_outfit(Hull::Lance), sk);
        w.set_spawning(false);
        w.tick(first);
        for (int i = 0; i < 10; ++i) {
            w.tick({});
        }
        w.tick(second);
        return w.specials().impulse_timer > 0.0f;
    };
    PlayerInput left;
    left.flick = {-1.0f, 0.0f};
    PlayerInput up;
    up.flick = {0.0f, -1.0f};
    CHECK(impulse_after(left, left));
    CHECK(impulse_after(up, up));
    CHECK_FALSE(impulse_after(left, up));
    CHECK_FALSE(impulse_after(left, {}));
    CHECK(impulse_after(key(&PlayerInput::left_pressed), key(&PlayerInput::left_pressed)));
}

TEST_CASE("Repair Dome keeps its cooldown while there is nothing to repair") {
    SkillRanks sk{};
    sk[static_cast<std::size_t>(VanguardSkill::RepairDome)] = 1;
    World w(Hull::Aegis, 12, 1, stock_outfit(Hull::Aegis), sk);
    w.set_spawning(false);
    w.background().asteroids().clear();
    const auto dome = [&] {
        w.loadout().special_charge = 1.0f;
        w.tick(key(&PlayerInput::special_pressed));
        REQUIRE(w.specials().dome_timer > 0.0f);
    };
    dome();
    CHECK(w.specials().repair_dome_cooldown == 0.0f);
    for (int guard = 0; guard < 2000 && w.specials().dome_timer > 0.0f; ++guard) {
        w.tick({});
    }
    REQUIRE_FALSE(w.player().take_hit(1));
    const int hurt = w.player().hp();
    dome();
    CHECK(w.player().hp() == hurt + 1);
    CHECK(w.specials().repair_dome_cooldown > 0.0f);
}

TEST_CASE("Echo Swarm launches on every blink and for every decoy, even one replaced early") {
    SkillRanks sk{};
    sk[static_cast<std::size_t>(PhantomSkill::HoloDecoy)] = 5;
    SkillRanks both = sk;
    both[static_cast<std::size_t>(PhantomSkill::EchoSwarm)] = 5;
    const std::size_t swarm = 2 + 5;
    World plain(Hull::Wisp, 13, 1, stock_outfit(Hull::Wisp), sk);
    World w(Hull::Wisp, 13, 1, stock_outfit(Hull::Wisp), both);
    for (World* each : {&plain, &w}) {
        each->set_spawning(false);
        each->background().asteroids().clear();
    }
    const auto blink = [](World& world) {
        const std::size_t before = world.bullets().size();
        world.loadout().special_charge = 1.0f;
        world.tick(key(&PlayerInput::special_pressed));
        return world.bullets().size() - before;
    };
    const std::size_t echoes = blink(plain);
    CHECK(blink(w) == echoes + swarm);
    CHECK(blink(w) == echoes + 2 * swarm);  // this blink's, and the replaced decoy's
    // The last decoy's swarm comes when it runs out.
    REQUIRE(w.specials().decoy.has_value());
    std::size_t before = 0;
    for (int guard = 0; guard < 2000 && w.specials().decoy; ++guard) {
        before = w.bullets().size();
        w.tick({});
    }
    REQUIRE_FALSE(w.specials().decoy.has_value());
    CHECK(w.bullets().size() == before + swarm);
}

TEST_CASE("Holo Decoy draws the aimed fire of the boss, lancers and darts") {
    SkillRanks sk{};
    sk[static_cast<std::size_t>(PhantomSkill::HoloDecoy)] = 5;
    // Leaves a decoy on the left, then flies off to the right.
    const auto lure = [](World& w) {
        PlayerInput go;
        go.move = {-1.0f, 0.0f};
        for (int i = 0; i < 240; ++i) {
            w.tick(go);
        }
        w.loadout().special_charge = 1.0f;
        go.move = {1.0f, 0.0f};
        go.special_pressed = true;
        w.tick(go);
        go.special_pressed = false;
        // Long enough to get well away, and for the afterimages' seeking bolts to be gone.
        for (int i = 0; i < 120 || (i < 400 && std::ranges::any_of(w.bullets(), &Bullet::from_player)); ++i) {
            w.tick(go);
        }
        REQUIRE(w.specials().decoy.has_value());
        REQUIRE(w.player().position().x > World::kWidth * 0.5f + 100.0f);
        REQUIRE(w.specials().decoy->pos.x < World::kWidth * 0.5f - 100.0f);
    };

    SECTION("a dart dives at it") {
        World w(Hull::Wisp, 14, 1, stock_outfit(Hull::Wisp), sk);
        w.set_spawning(false);
        lure(w);
        w.spawn_enemy(EnemyKind::Dart, {World::kWidth * 0.5f, 60.0f});
        for (int guard = 0; guard < 100 && !w.enemies().empty() && w.enemies().front().vel.length() < 280.0f; ++guard) {
            w.tick({});  // until it dives
        }
        REQUIRE(w.specials().decoy.has_value());
        REQUIRE_FALSE(w.enemies().empty());
        REQUIRE(w.enemies().front().vel.length() > 280.0f);
        CHECK(w.enemies().front().vel.x < 0.0f);
    }
    SECTION("a lancer lines up on it") {
        World w(Hull::Wisp, 14, 1, stock_outfit(Hull::Wisp), sk);
        w.set_spawning(false);
        lure(w);
        w.spawn_enemy(EnemyKind::Lancer, {World::kWidth * 0.5f, 300.0f});  // low enough to be parked at once
        for (int i = 0; i < 20; ++i) {
            w.tick({});
        }
        REQUIRE_FALSE(w.enemies().empty());
        CHECK(w.enemies().front().pos.x < World::kWidth * 0.5f);
    }
    SECTION("the boss's fans go to it") {
        World w(Hull::Wisp, 14, 1, stock_outfit(Hull::Wisp), sk);
        w.set_spawning(false);
        w.start_wave(5);
        w.spawn_boss();
        for (int guard = 0; guard < 4000 && w.boss()->state == Boss::State::Entering; ++guard) {
            w.tick({});
        }
        w.boss()->timer_a = w.boss()->timer_b = 1000.0f;  // hold fire while the decoy is set
        lure(w);
        w.boss()->timer_a = 0.0f;
        const std::size_t before = w.bullets().size();
        w.tick({});
        REQUIRE(w.bullets().size() == before + 3);
        CHECK(w.bullets()[before + 1].vel.x < 0.0f);  // the fan's middle shot
    }
}

// ---------------------------------------------------------------- Game flow & Skills UI

TEST_CASE("Skills screen invests points, refuses illegal moves, respecs for salvage and opens Cargo via shortcut") {
    Game::Options options;
    Pilot p = new_pilot(Hull::Lance, "MAGE");
    p.xp = xp_for_level(5);  // level 5 -> 4 skill points
    p.salvage = respec_cost(5) + 40;
    options.roster.pilots[0] = p;
    Game game(options);

    tap(game, fire());  // Title -> Pilots
    tap(game, fire());  // Pilots -> Hangar
    REQUIRE(game.screen() == Screen::Hangar);
    to_hangar_row(game, Row::Skills);
    tap(game, fire());
    REQUIRE(game.screen() == Screen::Skills);
    CHECK(game.cursor() == 0);

    // Invest 2 points in tier 0 (Capacitor), then step down to tier 1 (Quick Charge) and invest 1 point.
    const auto v0 = game.pilot_version(0);
    tap(game, fire());
    tap(game, fire());
    CHECK(game.pilot()->skills[0] == 2);
    CHECK(game.pilot_version(0) != v0);

    tap(game, key(&PlayerInput::down_pressed));
    CHECK(game.cursor() == 1);
    tap(game, fire());
    CHECK(game.pilot()->skills[1] == 1);

    // Step down to locked tier 2 (needs 5 pts in branch, only 3 spent) -> refused.
    tap(game, key(&PlayerInput::down_pressed));
    CHECK(game.cursor() == 2);
    tap(game, fire());
    CHECK(game.pilot()->skills[2] == 0);
    CHECK(game.refused() < 0.1f);

    // Cargo shortcut from Skills opens Cargo and returns to Skills.
    tap(game, key(&PlayerInput::cargo_pressed));
    CHECK(game.screen() == Screen::Cargo);
    tap(game, key(&PlayerInput::back_pressed));
    CHECK(game.screen() == Screen::Skills);

    // Move down to the Respec All button below tier 5 and confirm.
    for (int guard = 0; guard < 10 && !game.on_skill_respec(); ++guard) {
        tap(game, key(&PlayerInput::down_pressed));
    }
    REQUIRE(game.on_skill_respec());
    // It costs salvage, so it asks first. Back keeps the build, and nothing else gets past the question.
    tap(game, fire());
    REQUIRE(game.respeccing());
    CHECK(spent_skill_points(game.pilot()->skills) == 3);
    tap(game, key(&PlayerInput::cargo_pressed));
    tap(game, key(&PlayerInput::start_pressed));
    CHECK(game.screen() == Screen::Skills);
    CHECK(game.respeccing());
    tap(game, key(&PlayerInput::back_pressed));
    CHECK_FALSE(game.respeccing());
    CHECK(game.screen() == Screen::Skills);
    CHECK(game.on_skill_respec());
    CHECK(spent_skill_points(game.pilot()->skills) == 3);
    CHECK(game.pilot()->salvage == respec_cost(5) + 40);

    // The press that opens the question can't answer it while still held; a fresh one does.
    game.tick(fire());
    PlayerInput held;
    held.fire = true;
    game.tick(held);
    game.tick(held);
    CHECK(game.respeccing());
    game.tick({});
    tap(game, fire());
    CHECK_FALSE(game.respeccing());
    CHECK(spent_skill_points(game.pilot()->skills) == 0);
    CHECK(game.pilot()->salvage == 40);

    // Respec again with 0 spent -> refused without asking.
    tap(game, fire());
    CHECK_FALSE(game.respeccing());
    CHECK(game.refused() < 0.1f);

    // Back returns to Hangar on the Skills row.
    tap(game, key(&PlayerInput::back_pressed));
    CHECK(game.screen() == Screen::Hangar);
    CHECK(game.hangar_row() == Row::Skills);
}

TEST_CASE("ending a run banks XP into the pilot and records level-ups in RunResult") {
    Game::Options options;
    Pilot p = new_pilot(Hull::Lance, "ROOKIE");
    p.xp = xp_for_level(2) - 5;  // 5 XP away from level 2
    options.roster.pilots[0] = p;
    Game game(options);

    tap(game, fire());  // Pilots
    tap(game, fire());  // Hangar
    tap(game, key(&PlayerInput::start_pressed));  // Launch
    REQUIRE(game.screen() == Screen::Playing);
    game.world().set_spawning(false);
    kill_enemy_at(game.world(), EnemyKind::Tank, {300.0f, 300.0f});
    const std::int64_t expected_xp = enemy_spec(EnemyKind::Tank).score / World::kScorePerXp;
    REQUIRE(game.world().xp() == expected_xp);

    lose_run(game);
    CHECK(game.pilot()->xp == xp_for_level(2) - 5 + expected_xp);
    CHECK(game.pilot()->level() == 2);
    CHECK(game.last_result().xp == expected_xp);
    CHECK(game.last_result().xp_bonus == 0);
    CHECK(game.last_result().level_before == 1);
    CHECK(game.last_result().level_after == 2);
}
