// Blackout: Kane's relay. The fuses and their guns, the ring round the core, the three locks, and the power surge.

#include <algorithm>
#include <bit>
#include <array>
#include <cmath>
#include <numbers>
#include <set>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "game/demo_pilot.hpp"
#include "game/mission.hpp"
#include "game/story.hpp"
#include "game/world.hpp"

using namespace shooter;
using Catch::Approx;

namespace {

using Outcome = MissionState::Outcome;

constexpr float kTick = 1.0f / 120.0f;
constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

const MissionSpec& dark() {
    const MissionSpec* spec = find_mission("blackout");
    REQUIRE(spec != nullptr);
    return *spec;
}

Relay& relay(World& w) { return w.mission()->relay; }
/// The world only lends them out to look at, but a scene has to be cleared of them.
std::vector<Bullet>& shots_of(World& w) { return const_cast<std::vector<Bullet>&>(w.bullets()); }
float scale(const World& w) { return w.wave().difficulty.enemy_hp; }

/// `safe` keeps the ship from harm meanwhile.
void run(World& w, float seconds, bool safe = true) {
    for (int i = 0; i < static_cast<int>(std::ceil(seconds * 120.0f)); ++i) {
        if (safe) {
            w.player().make_invulnerable(0.05f);
        }
        w.tick({});
    }
}

World opened(int act, Hull hull = Hull::Lance) {
    World w(hull, 11);
    w.set_auto_restart(false);
    if (act == 0) {
        w.begin_mission(dark());
    } else {
        w.resume_mission(dark(), {.act = act});
    }
    return w;
}

/// An act past the words that open it, with nobody coming and the relay's own guns quiet.
World scene(int act, Hull hull = Hull::Lance) {
    World w = opened(act, hull);
    while (w.wave().phase == World::WavePhase::Intro) {
        run(w, kTick);
    }
    w.set_spawning(false);
    w.enemies().clear();
    shots_of(w).clear();
    for (RelayGun& gun : relay(w).guns) {
        gun.timer = 1000.0f;
    }
    relay(w).fan_timer = relay(w).burst_timer = 1000.0f;
    w.player().teleport({300.0f, 800.0f}, World::play_bounds());
    return w;
}

/// One shot of the player's that is at `at` already, and what it hits.
void shoot(World& w, Vec2 at, float damage = 1.0f) {
    Bullet b;
    b.pos = at;
    b.radius = 3.0f;
    b.damage = damage;
    w.add_bullet(b);
    run(w, kTick);
}

void enemy_shot(World& w, Vec2 at, Vec2 vel = {}) {
    Bullet b;
    b.kind = BulletKind::EnemyOrb;
    b.pos = at;
    b.vel = vel;
    b.radius = 4.0f;
    w.add_bullet(b);
}

int shots(World& w, bool ours) {
    return static_cast<int>(std::ranges::count_if(w.bullets(), [&](const Bullet& b) { return !b.dead && b.from_player() == ours; }));
}

/// The middle of a place in a ring.
Vec2 plate(const Relay& r, int place, bool inner = false) {
    const int places = inner ? Relay::kInnerPlates : Relay::kOuterPlates;
    const float a = (inner ? r.inner : r.outer) + kTurn * (static_cast<float>(place) + 0.5f) / static_cast<float>(places);
    return Relay::kRing + Vec2{std::sin(a), -std::cos(a)} * (inner ? Relay::kInner : Relay::kOuter);
}

bool said(const World& w, Cue cue) { return ((w.mission()->said >> static_cast<unsigned>(cue)) & 1U) != 0; }

/// Breaks all three locks at once.
void open_core(World& w) {
    for (int i = 0; i < 3; ++i) {
        shoot(w, relay(w).lock_pos(i), 1000.0f);
    }
    REQUIRE(relay(w).open > 0.0f);
}

/// Sends a surge with one large shot at a gun that is under power.
void surge(World& w) {
    REQUIRE(relay(w).powered(0));
    shoot(w, Relay::gun_pos(0), Relay::kLoad * scale(w) + 0.1f);
    REQUIRE(relay(w).waves.size() == 1);
}

}  // namespace

// ---------------------------------------------------------------- the plan

TEST_CASE("Blackout takes the relay apart in three acts, after Bear is brought back") {
    const MissionSpec& m = dark();
    CHECK(m.kind == MissionKind::Crack);
    REQUIRE(m.relays.size() == m.acts.size());
    CHECK(m.relays[0].stage == RelayStage::Fuses);
    CHECK(m.relays[1].stage == RelayStage::Ring);
    CHECK(m.relays[2].stage == RelayStage::Core);
    REQUIRE(m.after.size() == 1);
    CHECK(m.after[0] == "bring_it_back");
}

TEST_CASE("the relay is only there in its own mission, and its parts have room") {
    CHECK(opened(0).relay() != nullptr);
    World other(Hull::Lance, 1);
    other.begin_mission(*find_mission("bring_it_back"));
    CHECK(other.relay() == nullptr);
    CHECK(other.relay_marks().empty());

    for (int i = 0; i < Relay::kGuns; ++i) {
        CHECK(Relay::gun_pos(i).x >= RelayGun::kRadius);
        CHECK(Relay::gun_pos(i).x <= World::kWidth - RelayGun::kRadius);
    }
    for (int i = 0; i < 9; ++i) {
        CHECK(Relay::socket_pos(i).x >= Circuit::kFuseRadius);
        CHECK(Relay::socket_pos(i).x <= World::kWidth - Circuit::kFuseRadius);
    }
    // Every circuit has two guns and three places for a fuse.
    for (int c = 0; c < Relay::kCircuits; ++c) {
        CHECK(std::ranges::count(Relay::kGunOf, c) == 2);
        CHECK(std::ranges::count(Relay::kSocketOf, c) == Circuit::kSockets);
    }
}

TEST_CASE("the locks never leave the field nor touch each other") {
    Relay r;
    r.reach = 1.0f;
    for (r.phase = 0; r.phase < Relay::kPhases; ++r.phase) {
        for (r.slide = 0.0f; r.slide < 7.0f; r.slide += 0.05f) {
            for (int i = 0; i < 3; ++i) {
                CHECK(r.lock_pos(i).x >= RelayLock::kRadius);
                CHECK(r.lock_pos(i).x <= World::kWidth - RelayLock::kRadius);
                if (i > 0) {
                    CHECK(r.lock_pos(i).x - r.lock_pos(i - 1).x > RelayLock::kRadius * 2.0f);
                }
            }
        }
    }
}

// ---------------------------------------------------------------- the fuses

TEST_CASE("a gun under power stops shots unhurt, and a cold one is destroyed") {
    World w = scene(0);
    Relay& r = relay(w);
    const float hp = r.guns[0].hp;
    shoot(w, Relay::gun_pos(0), 5.0f);
    CHECK(r.guns[0].hp == hp);
    CHECK(shots(w, true) == 0);
    CHECK(r.load > 0.0f);

    shoot(w, r.fuse_pos(0), 1000.0f);
    REQUIRE_FALSE(r.powered(0));
    const float load = r.load;
    shoot(w, Relay::gun_pos(0), 5.0f);
    CHECK(r.guns[0].hp == Approx(hp - 5.0f));
    CHECK(r.load <= load);
    CHECK_FALSE(r.guns[0].gone());
    const auto score = w.score();
    shoot(w, Relay::gun_pos(0), hp);
    CHECK(r.guns[0].gone());
    r.circuits[0].dark = 0.0f;
    r.guns[0].timer = 0.0f;
    run(w, 0.1f);
    CHECK(shots(w, false) == 0);  // and it is quiet, power or not
    CHECK(w.score() > score);
    // Shots fly over what is left of it.
    shoot(w, Relay::gun_pos(0), 5.0f);
    CHECK(shots(w, true) == 1);
}

TEST_CASE("flak hurts what is open twice as much, and loads no more than other shots") {
    World w = scene(0);
    Relay& r = relay(w);
    r.circuits[0].dark = 5.0f;
    const float hp = r.guns[0].hp;
    const auto flak = [&](Vec2 at) {
        Bullet b;
        b.kind = BulletKind::Flak;
        b.pos = at;
        b.radius = 3.0f;
        b.damage = 5.0f;
        w.add_bullet(b);
        run(w, kTick);
    };
    flak(Relay::gun_pos(0));
    CHECK(r.guns[0].hp == Approx(hp - 5.0f * Relay::kFlakForce));
    flak(Relay::gun_pos(1));
    CHECK(r.load == Approx(5.0f / (Relay::kLoad * scale(w))));
}

TEST_CASE("a broken fuse turns off its own two guns for a while, and the spare is in another socket") {
    World w = scene(0);
    Relay& r = relay(w);
    const Vec2 first = r.fuse_pos(0);
    shoot(w, first, Circuit::kFuseHp * scale(w) * 0.6f);
    CHECK(r.powered(0));
    shoot(w, first, Circuit::kFuseHp * scale(w) * 0.6f);
    CHECK_FALSE(r.powered(0));
    CHECK_FALSE(r.powered(3));
    for (const int other : {1, 2, 4, 5}) {
        CHECK(r.powered(other));
    }
    CHECK(said(w, Cue::FuseBlown));
    const Vec2 next = r.fuse_pos(0);
    CHECK((next - first).length() > 100.0f);
    // The spare can't be shot before it works.
    shoot(w, next, 1000.0f);
    CHECK(shots(w, true) == 1);
    shots_of(w).clear();
    run(w, Circuit::kDarkSeconds - 0.2f);
    CHECK_FALSE(r.powered(0));
    run(w, 0.3f);
    CHECK(r.powered(0));
    CHECK(said(w, Cue::PowerBack));
    CHECK(r.circuits[0].fuse_hp == Approx(Circuit::kFuseHp * scale(w)));
    // And round again after the third.
    std::set<float> places{first.x, next.x};
    shoot(w, next, 1000.0f);
    places.insert(r.fuse_pos(0).x);
    run(w, Circuit::kDarkSeconds + 0.1f);
    shoot(w, r.fuse_pos(0), 1000.0f);
    CHECK(places.size() == 3);
    CHECK(r.fuse_pos(0) == first);
}

TEST_CASE("a circuit without guns has no fuse any more, and all six guns end the act") {
    World w = scene(0);
    Relay& r = relay(w);
    for (int c = 0; c < Relay::kCircuits; ++c) {
        CHECK(w.mission()->act == 0);
        shoot(w, r.fuse_pos(c), 1000.0f);
        for (int i = 0; i < Relay::kGuns; ++i) {
            if (Relay::kGunOf[static_cast<std::size_t>(i)] == c) {
                CHECK_FALSE(r.finished(c));
                shoot(w, Relay::gun_pos(i), 1000.0f);
            }
        }
        if (c == 0) {
            CHECK(r.finished(0));
            CHECK(said(w, Cue::CircuitOut));
            run(w, Circuit::kDarkSeconds + 0.2f);
            CHECK_FALSE(said(w, Cue::PowerBack));
            CHECK(w.relay_marks().size() == 2);
            shoot(w, r.fuse_pos(0));
            CHECK(shots(w, true) == 1);  // nothing there
            shots_of(w).clear();
        }
    }
    run(w, 0.1f);
    CHECK(w.mission()->act == 1);
}

TEST_CASE("guns turn to the ship and shoot, and cold ones do neither") {
    World w = scene(0);
    Relay& r = relay(w);
    shoot(w, r.fuse_pos(0), 1000.0f);
    w.player().teleport({60.0f, 800.0f}, World::play_bounds());
    for (RelayGun& gun : r.guns) {
        gun.facing = kTurn * 0.4f;
        gun.timer = 0.3f;
    }
    run(w, 0.4f);
    CHECK(shots(w, false) == 8);  // two each from the four that have power
    CHECK(r.guns[0].facing == kTurn * 0.4f);
    CHECK(r.guns[1].facing != kTurn * 0.4f);
    run(w, 1.0f);
    CHECK(shots(w, false) == 8);
    // A gun on the left comes round to a ship below it.
    run(w, 1.0f);
    CHECK(r.guns[5].facing > kTurn * 0.5f);
}

TEST_CASE("nothing on the relay shoots while the act is announced") {
    for (const int act : {0, 1, 2}) {
        World w = opened(act);
        w.set_spawning(false);
        run(w, World::kMissionIntroSeconds + 0.9f);
        CHECK(shots(w, false) == 0);
    }
    const Relay quiet;  // each of them has as long after the announcement as it has without one
    for (const int act : {0, 1, 2}) {
        World w = opened(act);
        CHECK(relay(w).fan_timer == Approx(quiet.fan_timer + World::kMissionIntroSeconds));
        CHECK(relay(w).burst_timer == Approx(quiet.burst_timer + World::kMissionIntroSeconds));
        for (const RelayGun& gun : relay(w).guns) {
            CHECK(gun.timer >= World::kMissionIntroSeconds + 1.0f);
        }
    }
}

// ---------------------------------------------------------------- the surge

TEST_CASE("shooting for long at what is under power sends a surge, and costs the bonus") {
    World w = scene(0);
    Relay& r = relay(w);
    const float bit = Relay::kLoad * scale(w) / 10.0f;
    for (int i = 0; i < 9; ++i) {
        shoot(w, Relay::gun_pos(1), bit);
    }
    CHECK(r.load == Approx(0.9f).margin(0.01f));
    CHECK(r.waves.empty());
    CHECK_FALSE(w.mission()->bonus_missed);
    shoot(w, Relay::gun_pos(1), bit);
    shoot(w, Relay::gun_pos(1), bit);
    CHECK(r.waves.size() == 1);
    CHECK(r.surges == 1);
    CHECK(w.mission()->bonus_missed);
    CHECK(said(w, Cue::PowerSurge));
    // It has let go: nothing more builds up until this one is gone.
    CHECK(r.load == 0.0f);
    shoot(w, Relay::gun_pos(1), 1000.0f);
    CHECK(r.load == 0.0f);
    CHECK(r.waves.size() == 1);
    run(w, PowerSurge::kWarnSeconds + 2.0f);
    CHECK(r.waves.empty());
    shoot(w, Relay::gun_pos(1), bit);
    CHECK(r.load > 0.0f);
}

TEST_CASE("a ship that stays below a gun under power and shoots gets a surge, unless its shots seek the fuses") {
    for (const Hull hull : {Hull::Lance, Hull::Aegis, Hull::Wisp}) {
        World w = scene(0, hull);
        w.player().teleport({Relay::gun_pos(2).x, 600.0f}, World::play_bounds());
        for (int i = 0; i < 120 * 8; ++i) {
            PlayerInput in;
            in.fire = i > 0;
            w.tick(in);
        }
        if (hull == Hull::Wisp) {  // its shots find the fuses by themselves
            CHECK(said(w, Cue::FuseBlown));
        } else {
            CHECK(relay(w).surges > 0);
        }
    }
}

TEST_CASE("the load wears off once the shots stop") {
    World w = scene(0);
    Relay& r = relay(w);
    shoot(w, Relay::gun_pos(1), Relay::kLoad * scale(w) * 0.5f);
    run(w, Relay::kLoadCalm - 0.05f);
    CHECK(r.load == Approx(0.5f));
    run(w, 0.55f);
    CHECK(r.load == Approx(0.5f - 0.5f * Relay::kLoadFade).margin(0.02f));
    run(w, 2.0f);
    CHECK(r.load == 0.0f);
}

TEST_CASE("a surge warns first, hurts once wherever there is no gap, and leaves the gap alone") {
    const auto lost = [](float aside) {
        World w = scene(0);
        surge(w);
        PowerSurge& s = relay(w).waves.front();
        s.gap_x = 300.0f;
        const int hp = w.player().hp();
        w.player().teleport({300.0f + aside, 450.0f}, World::play_bounds());
        for (int i = 0; i < 120 && relay(w).waves.front().age < PowerSurge::kWarnSeconds - 0.05f; ++i) {
            w.tick({});
            CHECK(relay(w).waves.front().y == PowerSurge::kTop);
        }
        CHECK(w.player().hp() == hp);
        for (int i = 0; i < 120 * 3; ++i) {
            w.tick({});
        }
        CHECK(relay(w).waves.empty());
        return hp - w.player().hp();
    };
    CHECK(lost(0.0f) == 0);
    CHECK(lost(PowerSurge::kGapHalf - 14.0f) == 0);
    CHECK(lost(-(PowerSurge::kGapHalf - 14.0f)) == 0);
    CHECK(lost(PowerSurge::kGapHalf - 2.0f) == 1);  // a wing is still in it
    CHECK(lost(PowerSurge::kGapHalf + 14.0f) == 1);
    CHECK(lost(-(PowerSurge::kGapHalf + 14.0f)) == 1);
    CHECK(lost(260.0f) == 1);
}

TEST_CASE("the gap of a surge can be reached from anywhere, by the slowest ship") {
    for (const Hull hull : {Hull::Lance, Hull::Aegis, Hull::Wisp}) {
        for (const float x : {20.0f, 300.0f, 580.0f}) {
            for (int seed = 0; seed < 12; ++seed) {
                World w(hull, static_cast<unsigned>(seed) * 77U + 3U);
                w.set_auto_restart(false);
                w.begin_mission(dark());
                w.set_spawning(false);
                for (RelayGun& gun : relay(w).guns) {
                    gun.timer = 1000.0f;
                }
                w.player().teleport({x, 600.0f}, World::play_bounds());
                shoot(w, Relay::gun_pos(0), 1000.0f);
                REQUIRE(relay(w).waves.size() == 1);
                const float gap = relay(w).waves.front().gap_x;
                CHECK(gap >= PowerSurge::kGapHalf);
                CHECK(gap <= World::kWidth - PowerSurge::kGapHalf);
                const int hp = w.player().hp();
                // Somebody who takes a moment to see it.
                for (int i = 0; i < 120 * 3; ++i) {
                    PlayerInput in;
                    in.move.x = i < 40 ? 0.0f : std::clamp((gap - w.player().position().x) / 20.0f, -1.0f, 1.0f);
                    w.tick(in);
                }
                CHECK(w.player().hp() == hp);
            }
        }
    }
}

TEST_CASE("a bomb or a beam does not load what is under power") {
    World w = scene(0);
    Relay& r = relay(w);
    r.circuits[1].dark = 5.0f;
    const std::array<float, 2> hp{r.guns[0].hp, r.guns[1].hp};
    PlayerInput in;
    in.bomb = true;
    w.tick(in);
    in.bomb = false;
    for (int i = 0; i < 120; ++i) {
        w.tick(in);
    }
    CHECK(r.guns[0].hp == hp[0]);
    CHECK(r.guns[1].hp < hp[1]);
    CHECK(r.load == 0.0f);
    CHECK(r.surges == 0);

    World beam = scene(0);
    relay(beam).circuits[1].dark = 5.0f;
    // A little beside the middle, which is still on the gun: the beam goes by what it hits.
    for (const int gun : {0, 1}) {
        beam.player().teleport({Relay::gun_pos(gun).x + 27.0f, 800.0f}, World::play_bounds());
        beam.loadout().special_charge = 1.0f;
        const float before = relay(beam).guns[static_cast<std::size_t>(gun)].hp;
        PlayerInput hold;
        hold.special = true;
        for (int i = 0; i < static_cast<int>((World::kLanceChargeSeconds + 0.1f) * 120.0f); ++i) {
            beam.player().make_invulnerable(0.05f);
            beam.tick(hold);
        }
        run(beam, 0.5f);
        CHECK((relay(beam).guns[static_cast<std::size_t>(gun)].hp < before) == (gun == 1));
    }
    CHECK(relay(beam).load == 0.0f);

    // The open core is larger than a fuse, and is hit further from its middle.
    World wide = scene(2);
    wide.player().teleport({Relay::kCore.x + 33.0f, 800.0f}, World::play_bounds());
    wide.loadout().special_charge = 1.0f;
    PlayerInput hold;
    hold.special = true;
    for (int i = 0; i < static_cast<int>((World::kLanceChargeSeconds + 0.1f) * 120.0f); ++i) {
        wide.player().make_invulnerable(0.05f);
        wide.tick(hold);
    }
    relay(wide).open = 5.0f;
    const float whole = relay(wide).core_hp;
    run(wide, 0.2f);
    CHECK(relay(wide).core_hp < whole);
}

// ---------------------------------------------------------------- the ring

TEST_CASE("plates stop shots of both sides, and gaps let them through to the core") {
    World w = scene(1);
    Relay& r = relay(w);
    const float hp = r.core_hp;
    int gaps = 0;
    for (int i = 0; i < Relay::kOuterPlates; ++i) {
        const bool there = ((r.plates(false) >> static_cast<unsigned>(i)) & 1U) != 0;
        gaps += there ? 0 : 1;
        shots_of(w).clear();
        shoot(w, plate(r, i));
        CHECK(shots(w, true) == (there ? 0 : 1));
        shots_of(w).clear();
        enemy_shot(w, plate(r, i));
        run(w, kTick);
        CHECK(shots(w, false) == (there ? 0 : 1));
    }
    CHECK(gaps == 2);
    // As thick as they look: a shot of 3 stops as soon as it touches one.
    for (const auto& [off, stopped] : {std::pair{12.0f, true}, std::pair{-12.0f, true}, std::pair{16.0f, false}, std::pair{-16.0f, false}}) {
        const Vec2 on = plate(r, 1);
        shots_of(w).clear();
        shoot(w, on + (on - Relay::kRing).normalized() * off);
        CHECK(shots(w, true) == (stopped ? 0 : 1));
    }
    shots_of(w).clear();
    CHECK(r.core_hp == hp);
    CHECK(r.load == 0.0f);  // none is under power yet
    shoot(w, Relay::kRing, 7.0f);
    CHECK(r.core_hp == Approx(hp - 7.0f));
    CHECK(shots(w, true) == 0);
}

TEST_CASE("a ring turns, and the second phase turns it back with two plates under power") {
    World w = scene(1);
    Relay& r = relay(w);
    float before = r.outer;
    run(w, 0.5f);
    CHECK(r.outer > before);
    shoot(w, Relay::kRing, 1000.0f);
    CHECK(r.phase == 1);
    CHECK(r.core_hp == Approx(Relay::kPhaseHp[1] * scale(w)));
    CHECK(said(w, Cue::RingLive));
    CHECK(r.plates(true) == 0U);
    before = r.outer = 3.0f;
    run(w, 0.5f);
    CHECK(r.outer < before);
    for (int i = 0; i < Relay::kOuterPlates; ++i) {
        const auto bit = 1U << static_cast<unsigned>(i);
        if ((r.plates(false) & bit) == 0) {
            CHECK((r.live_plates() & bit) == 0);  // a gap is never under power
            continue;
        }
        r.load = 0.0f;
        shoot(w, plate(r, i));
        CHECK((r.load > 0.0f) == ((r.live_plates() & bit) != 0));
    }
    CHECK(std::popcount(r.live_plates()) == 2);
}

TEST_CASE("the third phase has a second ring that stops shots as well, and then the act ends") {
    World w = scene(1);
    Relay& r = relay(w);
    shoot(w, Relay::kRing, 1000.0f);
    shoot(w, Relay::kRing, 1000.0f);
    REQUIRE(r.phase == 2);
    CHECK(said(w, Cue::RingTwo));
    CHECK((r.live_plates() & ~r.plates(false)) == 0U);
    for (int i = 0; i < Relay::kInnerPlates; ++i) {
        const bool there = ((r.plates(true) >> static_cast<unsigned>(i)) & 1U) != 0;
        shots_of(w).clear();
        shoot(w, plate(r, i, true));
        CHECK(shots(w, true) == (there ? 0 : 1));
        shots_of(w).clear();
        enemy_shot(w, plate(r, i, true));
        run(w, kTick);
        CHECK(shots(w, false) == (there ? 0 : 1));
    }
    shots_of(w).clear();
    const float inner = r.inner = 3.0f;
    const float outer = r.outer = 3.0f;
    run(w, 0.3f);
    CHECK((r.inner - inner) * (r.outer - outer) < 0.0f);
    // Two big shots in the same moment don't count twice.
    const auto score = w.score();
    for (int i = 0; i < 2; ++i) {
        Bullet b;
        b.pos = Relay::kRing;
        b.radius = 3.0f;
        b.damage = 1000.0f;
        w.add_bullet(b);
    }
    w.tick({});
    CHECK(w.mission()->act == 2);
    CHECK(w.score() - score == 800);
}

TEST_CASE("the gaps of both rings meet again and again, wide enough for shots") {
    World w = scene(1);
    Relay& r = relay(w);
    r.phase = 2;
    // Along the line from below, where most ships are.
    int open = 0;
    float shut = 0.0f;
    float longest = 0.0f;
    for (int i = 0; i < 120 * 40; ++i) {
        run(w, kTick);
        const auto free = [&](float turned, int places, unsigned plates) {
            const float a = wrap(kTurn * 0.5f - turned, kTurn);
            return ((plates >> static_cast<unsigned>(static_cast<int>(a / kTurn * static_cast<float>(places)) % places)) & 1U) == 0;
        };
        const bool now = free(r.outer, Relay::kOuterPlates, r.plates(false)) && free(r.inner, Relay::kInnerPlates, r.plates(true));
        open += now ? 1 : 0;
        shut = now ? 0.0f : shut + kTick;
        longest = std::max(longest, shut);
    }
    CHECK(open > 120 * 2);
    CHECK(longest < 14.0f);
}

TEST_CASE("a ship may go inside the ring but not stay") {
    World w = scene(1);
    Relay& r = relay(w);
    const auto still = [&](float seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 120.0f); ++i) {
            r.outer = r.inner = 0.0f;
            w.player().teleport(Relay::kRing + Vec2{0.0f, 85.0f}, World::play_bounds());
            w.tick({});
        }
    };
    const int hp = w.player().hp();
    still(Relay::kInsideWarn - 0.1f);
    CHECK_FALSE(said(w, Cue::RingInside));
    still(0.2f);
    CHECK(said(w, Cue::RingInside));
    CHECK(w.player().hp() == hp);
    still(Relay::kInsideSeconds - Relay::kInsideWarn);
    CHECK(w.player().hp() == hp - 1);
    CHECK(r.inside < 0.5f);
    // Out for a moment and it starts again.
    r.inside = 2.0f;
    w.player().teleport({300.0f, 800.0f}, World::play_bounds());
    run(w, kTick);
    CHECK(r.inside == 0.0f);
}

TEST_CASE("plates and the core hurt a ship that touches them, and a gap does not") {
    const auto lost = [](int act_phase, auto where) {
        World w = scene(1);
        relay(w).phase = act_phase;
        run(w, 0.1f, false);  // what kept it safe wears off
        const int hp = w.player().hp();
        w.player().teleport(where(relay(w)), World::play_bounds());
        w.tick({});
        return hp - w.player().hp();
    };
    CHECK(lost(0, [](const Relay& r) { return plate(r, 1); }) == 1);
    CHECK(lost(0, [](const Relay& r) { return plate(r, 0); }) == 0);
    CHECK(lost(0, [](const Relay&) { return Relay::kRing; }) == 1);
    CHECK(lost(2, [](const Relay& r) { return plate(r, 1, true); }) == 1);
    CHECK(lost(2, [](const Relay& r) { return plate(r, 0, true); }) == 0);
    CHECK(lost(0, [](const Relay& r) { return plate(r, 1, true); }) == 0);  // the second one isn't there yet
}

TEST_CASE("the core shoots at the ship, and all round through the gaps") {
    World w = scene(1);
    Relay& r = relay(w);
    r.fan_timer = 0.01f;
    run(w, 0.02f);
    CHECK(shots(w, false) == 3);
    shots_of(w).clear();
    r.burst_timer = 0.01f;
    run(w, 0.02f);
    CHECK(shots(w, false) == 18);
    run(w, 2.0f);
    CHECK(shots(w, false) > 0);
    CHECK(shots(w, false) < 12);  // the plates stop the rest
}

// ---------------------------------------------------------------- the core

TEST_CASE("the shut core stops shots and takes them as load") {
    World w = scene(2);
    Relay& r = relay(w);
    const float hp = r.core_hp;
    shoot(w, Relay::kCore, 5.0f);
    CHECK(r.core_hp == hp);
    CHECK(r.load > 0.0f);
    CHECK(shots(w, true) == 0);
}

TEST_CASE("a broken lock mends, and the core only opens while all three are broken") {
    World w = scene(2);
    w.mission()->radio = nullptr;  // what comes first about the locks has been said
    Relay& r = relay(w);
    shoot(w, r.lock_pos(0), RelayLock::kHp * scale(w) * 0.6f);
    CHECK_FALSE(r.locks[0].broken());
    shoot(w, r.lock_pos(0), RelayLock::kHp * scale(w) * 0.6f);
    CHECK(r.locks[0].broken());
    CHECK(said(w, Cue::LockBroken));
    shoot(w, r.lock_pos(0));
    CHECK(shots(w, true) == 1);  // it flies on
    shots_of(w).clear();
    run(w, 4.0f);
    shoot(w, r.lock_pos(1), 1000.0f);
    run(w, Relay::kMendSeconds[0] - 4.0f);
    CHECK_FALSE(r.locks[0].broken());
    CHECK(r.locks[0].hp == Approx(RelayLock::kHp * scale(w)));
    CHECK(r.locks[1].broken());
    CHECK(said(w, Cue::LockMended));
    shoot(w, r.lock_pos(2), 1000.0f);
    CHECK(r.open == 0.0f);
    shoot(w, r.lock_pos(0), 1000.0f);
    CHECK(r.open > 0.0f);
    CHECK(said(w, Cue::CoreOpen));
}

TEST_CASE("an open core is hurt, shuts again in time, and keeps its harm") {
    World w = scene(2);
    Relay& r = relay(w);
    const float hp = r.core_hp;
    open_core(w);
    shoot(w, Relay::kCore, 20.0f);
    CHECK(r.core_hp == Approx(hp - 20.0f));
    CHECK(r.load == 0.0f);
    run(w, Relay::kOpenSeconds - 0.1f);
    CHECK(r.open > 0.0f);
    run(w, 0.2f);
    CHECK(r.open == 0.0f);
    CHECK(said(w, Cue::CoreShut));
    CHECK(r.phase == 0);
    for (const RelayLock& lock : r.locks) {
        CHECK_FALSE(lock.broken());
        CHECK(lock.hp == Approx(RelayLock::kHp * scale(w)));
    }
    shoot(w, Relay::kCore, 20.0f);
    CHECK(r.core_hp == Approx(hp - 20.0f));
}

TEST_CASE("the locks hang still the first time and slide after that, but not while the core is open") {
    World w = scene(2);
    Relay& r = relay(w);
    const Vec2 first = r.lock_pos(0);
    run(w, 1.0f);
    CHECK(r.lock_pos(0) == first);
    open_core(w);
    shoot(w, Relay::kCore, 1000.0f);
    CHECK(r.phase == 1);
    CHECK(r.open == 0.0f);
    CHECK(r.core_hp == Approx(Relay::kRoundHp * scale(w)));
    const float x = r.lock_pos(0).x;
    run(w, 0.5f);
    CHECK(std::abs(r.lock_pos(0).x - x) > 5.0f);
    open_core(w);
    const float held = r.lock_pos(0).x;
    run(w, 0.5f);
    CHECK(r.lock_pos(0).x == held);
}

TEST_CASE("the core shoots a fan at the ship until it is opened") {
    World w = scene(2);
    Relay& r = relay(w);
    r.fan_timer = 0.01f;
    run(w, 0.02f);
    CHECK(shots(w, false) == 4);
    shots_of(w).clear();
    open_core(w);
    r.fan_timer = 0.01f;
    run(w, 1.0f);
    CHECK(shots(w, false) == 0);
}

TEST_CASE("the third time it goes dark, and his machines shoot at each other") {
    World w = scene(2);
    Relay& r = relay(w);
    enemy_shot(w, {300.0f, 700.0f});
    for (int i = 0; i < Relay::kPhases; ++i) {
        CHECK(r.dark == 0.0f);
        open_core(w);
        shoot(w, Relay::kCore, 1000.0f);
    }
    REQUIRE(r.dark > 0.0f);
    CHECK(shots(w, false) == 0);
    CHECK(said(w, Cue::RelayDark));
    CHECK(w.relay_marks().empty());
    CHECK(w.mission()->outcome == Outcome::Flying);
    run(w, 0.1f);
    const auto come = w.enemies().size();
    CHECK(come >= 6);
    // The ship does nothing, and they are fewer all the same.
    run(w, Relay::kDarkSeconds - 0.3f);
    CHECK(w.enemies().size() < come);
    CHECK(w.mission()->outcome == Outcome::Flying);
    run(w, 0.3f);
    CHECK(w.mission()->outcome == Outcome::Won);
}

TEST_CASE("shots of his machines only hurt each other once it is dark, and never the one that fired") {
    World w = scene(2);
    w.spawn_enemy(EnemyKind::Tank, {200.0f, 500.0f});
    const float hp = w.enemies().front().hp;
    enemy_shot(w, {200.0f, 500.0f});
    run(w, 0.2f);
    CHECK(w.enemies().front().hp == hp);
    shots_of(w).clear();
    relay(w).dark = 1.0f;
    enemy_shot(w, w.enemies().front().pos);
    run(w, kTick);
    CHECK(w.enemies().front().hp == Approx(hp - Relay::kStrayHit * scale(w)));

    // Alone, it can shoot for as long as it likes, and whichever way another one lies.
    for (const EnemyKind kind : {EnemyKind::Tank, EnemyKind::Fighter, EnemyKind::Drone}) {
        for (const float y : {120.0f, 640.0f}) {
            INFO(static_cast<int>(kind) << " at another at " << y);
            World alone = scene(2);
            relay(alone).dark = 1.0f;
            alone.spawn_enemy(kind, {200.0f, 380.0f});
            alone.spawn_enemy(EnemyKind::Tank, {200.0f, y});
            alone.enemies().back().hp = 5000.0f;
            alone.enemies().back().fire_timer = 1000.0f;
            const float whole = alone.enemies().front().hp;
            int fired = 0;
            for (int i = 0; i < 120 * 4; ++i) {
                alone.enemies().front().pos = {200.0f, 380.0f};
                alone.enemies().front().fire_timer = i % 60 == 0 ? 0.0f : 10.0f;
                alone.enemies().back().pos = {200.0f, y};
                run(alone, kTick);
                relay(alone).dark = 1.0f;
                fired = std::max(fired, shots(alone, false));
                REQUIRE(alone.enemies().size() == 2);
                REQUIRE(alone.enemies().front().hp == whole);
            }
            CHECK((fired > 0 || kind == EnemyKind::Drone));
        }
    }
}

TEST_CASE("in the dark nobody else comes, nobody aims at the ship, and it can't be hurt") {
    World w = scene(2);
    relay(w).dark = 0.01f;
    w.set_spawning(true);
    w.player().teleport({300.0f, 800.0f}, World::play_bounds());
    const int hp = w.player().hp();
    bool fired = false;
    for (int i = 0; i < 120 * 14; ++i) {
        if (w.enemies().empty()) {
            w.spawn_enemy(EnemyKind::Fighter, {100.0f, 300.0f});  // it leaves after a while
        }
        relay(w).dark = 1.0f;
        if (i % 60 == 0) {
            shots_of(w).clear();
            w.enemies().front().fire_timer = 0.0f;
        }
        if (i % 60 == 30) {
            enemy_shot(w, w.player().position());
        }
        w.tick({});
        REQUIRE(w.player().hp() == hp);
        REQUIRE(w.enemies().size() <= 1);
        for (const Bullet& b : w.bullets()) {
            fired = fired || b.shooter != 0;
            CHECK((b.shooter == 0 || std::abs(b.vel.x) < 1.0f));  // straight on, as there is nobody left to aim at
        }
    }
    CHECK(fired);
    // Before that they do come.
    World lit = scene(2);
    lit.set_spawning(true);
    run(lit, 14.0f);
    CHECK(lit.enemies().size() > 1);
}

TEST_CASE("a machine in front of the relay takes the shots, and they load nothing") {
    World w = scene(0);
    Relay& r = relay(w);
    w.spawn_enemy(EnemyKind::Tank, Relay::gun_pos(1));
    w.enemies().back().hp = 1000.0f;
    shoot(w, Relay::gun_pos(1), 10.0f);
    CHECK(w.enemies().front().hp < 1000.0f);
    CHECK(r.load == 0.0f);
    w.enemies().clear();
    // And so does the shield of a warden.
    w.spawn_enemy(EnemyKind::Warden, Relay::gun_pos(1) - Vec2{0.0f, 30.0f});
    const float shield = w.enemies().front().shield;
    REQUIRE(World::shield_covers(w.enemies().front(), Relay::gun_pos(1)));
    shoot(w, Relay::gun_pos(1), 2.0f);
    CHECK(w.enemies().front().shield < shield);
    CHECK(r.load == 0.0f);
}

TEST_CASE("neither the change of act nor a new phase hurts a ship that is where the ring appears") {
    const auto lost = [](Vec2 off) {
        World w = opened(1);
        for (int i = 0; i < 120 * 3; ++i) {
            w.player().teleport(Relay::kRing + off, World::play_bounds());
            w.tick({});
            shots_of(w).clear();
            if (w.wave().phase != World::WavePhase::Intro) {
                break;
            }
        }
        return w.player().max_hp() - w.player().hp();
    };
    CHECK(lost({}) == 0);
    CHECK(lost({0.0f, Relay::kOuter}) == 0);

    // The gaps stay where they are from one phase to the next.
    for (const int place : {0, 4}) {
        World w = scene(1);
        Relay& r = relay(w);
        run(w, 0.1f, false);
        const int hp = w.player().hp();
        const auto stay = [&](float seconds) {
            for (int i = 0; i < static_cast<int>(seconds * 120.0f); ++i) {
                w.player().teleport(plate(r, place), World::play_bounds());
                w.tick({});
            }
        };
        for (int phase = 1; phase < Relay::kPhases; ++phase) {
            stay(0.1f);
            Bullet b;
            b.pos = Relay::kRing;
            b.radius = 3.0f;
            b.damage = 1000.0f;
            w.add_bullet(b);
            stay(Relay::kSettleSeconds + 0.3f);  // until they hurt again, and a little more
            REQUIRE(r.phase == phase);
            CHECK(r.core_hp == r.core_full);  // the bar starts a phase full
            CHECK(w.player().hp() == hp);
        }
    }
    // Where the second ring comes up there is a moment to leave.
    World w = scene(1);
    Relay& r = relay(w);
    r.phase = 1;
    r.core_hp = 1.0f;
    run(w, 0.1f, false);
    const int hp = w.player().hp();
    Bullet b;
    b.pos = Relay::kRing;
    b.radius = 3.0f;
    b.damage = 10.0f;
    w.add_bullet(b);
    int ticks = 0;
    for (int i = 0; i < 120 * 2 && w.player().hp() == hp; ++i, ++ticks) {
        r.inside = 0.0f;
        w.player().teleport(plate(r, 1, true), World::play_bounds());
        w.tick({});
    }
    CHECK(ticks >= 119);  // a second of it
    CHECK(w.player().hp() == hp - 1);
}

TEST_CASE("the locks don't jump as a round ends") {
    World w = scene(2);
    Relay& r = relay(w);
    for (int round = 1; round < Relay::kPhases; ++round) {
        open_core(w);
        std::array<Vec2, 3> before{};
        for (int i = 0; i < 3; ++i) {
            before[static_cast<std::size_t>(i)] = r.lock_pos(i);
        }
        shoot(w, Relay::kCore, 1000.0f);
        REQUIRE(r.phase == round);
        for (int t = 0; t < 120 * 5; ++t) {
            for (int i = 0; i < 3; ++i) {
                Vec2& last = before[static_cast<std::size_t>(i)];
                REQUIRE((r.lock_pos(i) - last).length() < 1.5f);
                last = r.lock_pos(i);
            }
            run(w, kTick);
        }
        CHECK(r.reach == 1.0f);
    }
}

TEST_CASE("in the dark a machine doesn't aim at itself from its own muzzle") {
    World w = scene(2);
    relay(w).dark = 0.5f;
    w.enemies().clear();
    w.spawn_enemy(EnemyKind::Fighter, {200.0f, 300.0f});
    w.spawn_enemy(EnemyKind::Drone, {450.0f, 300.0f});
    Enemy& e = w.enemies().front();
    e.elite = true;  // with a fan of its own
    e.pos = {200.0f, 300.0f};
    e.target_y = 300.0f;
    e.fire_timer = 1000.0f;
    e.gun_timer = 0.001f;
    w.enemies().back().pos = {450.0f, 300.0f};
    run(w, 0.05f);
    REQUIRE(shots(w, false) >= 3);
    for (const Bullet& b : w.bullets()) {
        CHECK((b.from_player() || b.vel.x > 100.0f));
    }
}

TEST_CASE("in the dark a machine sees the one right beside it") {
    World w = scene(2);
    relay(w).dark = 0.5f;
    w.enemies().clear();
    w.spawn_enemy(EnemyKind::Fighter, {200.0f, 300.0f});
    w.spawn_enemy(EnemyKind::Fighter, {230.0f, 300.0f});
    w.spawn_enemy(EnemyKind::Drone, {60.0f, 300.0f});
    for (std::size_t i = 0; i < 3; ++i) {
        Enemy& e = w.enemies()[i];
        e.pos = {i == 0 ? 200.0f : i == 1 ? 230.0f : 60.0f, 300.0f};
        e.target_y = 300.0f;
        e.hp = 1000.0f;
        e.fire_timer = i == 0 ? 0.0f : 1000.0f;
    }
    w.tick({});
    REQUIRE(shots(w, false) == 1);
    CHECK(shots_of(w).front().vel.x > 100.0f);  // to the right, where the near one is
}

TEST_CASE("Tanaka's word about a lock waits while somebody explains how they work") {
    World w = scene(2);
    const Speech* words = cue_call("blackout", Cue::CoreOpen);
    REQUIRE(words != nullptr);
    w.mission()->radio = words;
    w.mission()->radio_age = 0.0f;
    shoot(w, relay(w).lock_pos(0), 1000.0f);
    REQUIRE(relay(w).locks[0].broken());
    CHECK(w.mission()->radio == words);
    CHECK_FALSE(said(w, Cue::LockBroken));
}

TEST_CASE("a fuse pays, and the ring waits for a ship") {
    World w = scene(0);
    Relay& r = relay(w);
    const auto score = w.score();
    shoot(w, r.fuse_pos(0), 1000.0f);
    CHECK(w.score() == score + 150);

    World ring = scene(1);
    Relay& q = relay(ring);
    while (ring.player().alive()) {
        enemy_shot(ring, ring.player().position());
        ring.tick({});
    }
    shots_of(ring).clear();
    q.fan_timer = 0.01f;
    run(ring, 0.03f);
    CHECK(shots(ring, false) == 0);
}

TEST_CASE("a surge on its way is gone as it goes dark") {
    World w = scene(2);
    relay(w).waves.push_back({.gap_x = 300.0f});
    relay(w).load = 0.5f;
    for (int i = 0; i < Relay::kPhases; ++i) {
        open_core(w);
        shoot(w, Relay::kCore, 1000.0f);
        if (i + 1 < Relay::kPhases) {
            relay(w).waves = {{.gap_x = 300.0f}};
        }
    }
    REQUIRE(relay(w).dark > 0.0f);
    CHECK(relay(w).waves.empty());
    CHECK(relay(w).load == 0.0f);
}

TEST_CASE("once it is dark his machines aim at each other instead of the ship") {
    const auto aimed_down = [](float dark) {
        World w = scene(2);
        relay(w).dark = dark;
        w.player().teleport({300.0f, 800.0f}, World::play_bounds());
        w.spawn_enemy(EnemyKind::Fighter, {150.0f, 300.0f});
        w.spawn_enemy(EnemyKind::Fighter, {450.0f, 300.0f});
        for (Enemy& e : w.enemies()) {
            e.hp = 1000.0f;
            e.fire_timer = 0.0f;
        }
        for (int i = 0; i < 120 && shots(w, false) == 0; ++i) {
            run(w, kTick);
        }
        REQUIRE(shots(w, false) > 0);
        const Vec2 way = shots_of(w).front().vel;
        return std::abs(way.y) > std::abs(way.x);
    };
    CHECK(aimed_down(0.0f));
    CHECK_FALSE(aimed_down(1.0f));
}

TEST_CASE("what can be hurt is marked, and nothing else") {
    World w = scene(0);
    CHECK(w.relay_marks().size() == 3);  // the fuses
    shoot(w, relay(w).fuse_pos(0), 1000.0f);
    CHECK(w.relay_marks().size() == 4);  // two fuses and two cold guns
    World ring = scene(1);
    REQUIRE(ring.relay_marks().size() == 1);
    CHECK(ring.relay_marks().front() == Relay::kRing);
    World core = scene(2);
    CHECK(core.relay_marks().size() == 3);
    shoot(core, relay(core).lock_pos(1), 1000.0f);
    CHECK(core.relay_marks().size() == 2);
    shoot(core, relay(core).lock_pos(0), 1000.0f);
    shoot(core, relay(core).lock_pos(2), 1000.0f);
    REQUIRE(core.relay_marks().size() == 1);
    CHECK(core.relay_marks().front() == Relay::kCore);
}

// ---------------------------------------------------------------- from act to act, and the end

TEST_CASE("a surge does not reach into the next act, but still counts against the bonus") {
    World w = scene(0);
    surge(w);
    for (RelayGun& gun : relay(w).guns) {
        gun.hp = 0.0f;
    }
    run(w, 0.05f);
    REQUIRE(w.mission()->act == 1);
    CHECK(relay(w).waves.empty());
    CHECK(relay(w).load == 0.0f);
    CHECK(relay(w).surges == 1);
    CHECK(w.mission()->bonus_missed);
}

TEST_CASE("after the mission is lost the relay stops everything") {
    World w = scene(0);
    surge(w);
    while (w.mission()->outcome == Outcome::Flying) {
        if (w.player().alive() && !w.player().invulnerable()) {
            enemy_shot(w, w.player().position());
        }
        w.tick({});
    }
    CHECK(w.mission()->outcome == Outcome::Lost);
    const float hp = relay(w).guns[0].hp;
    relay(w).circuits[0].dark = 5.0f;
    shoot(w, Relay::gun_pos(0), 10.0f);
    CHECK(relay(w).guns[0].hp == hp);
    CHECK(w.relay_marks().empty());
}

TEST_CASE("a surge on its way is gone once the last ship is lost") {
    World w = scene(0);
    while (w.lives() > 1 || w.player().hp() > 1 || !w.player().alive() || w.player().invulnerable()) {
        if (w.player().alive() && !w.player().invulnerable()) {
            enemy_shot(w, w.player().position());
        }
        w.tick({});
        REQUIRE(w.mission()->outcome == Outcome::Flying);
    }
    relay(w).waves.push_back({.gap_x = 300.0f});
    enemy_shot(w, w.player().position());
    w.tick({});
    REQUIRE(w.mission()->outcome == Outcome::Lost);
    CHECK(relay(w).waves.empty());
}

TEST_CASE("the demo pilot turns the relay off") {
    int won = 0;
    for (unsigned seed = 31; seed < 35; ++seed) {
        World w(static_cast<Hull>(seed % 3), seed);
        w.set_auto_restart(false);
        w.begin_mission(dark());
        for (int i = 0; i < 120 * 900 && !w.run_finished(); ++i) {
            w.tick(demo_input(w, DemoAim::Free));
        }
        won += w.mission_won() ? 1 : 0;
    }
    CHECK(won >= 2);
}

TEST_CASE("a ship that shoots straight up without looking does not get through an act") {
    for (const int act : {0, 1, 2}) {
        World w = opened(act, Hull::Lance);
        for (int i = 0; i < 120 * 240 && !w.run_finished() && w.mission()->act == act; ++i) {
            PlayerInput in;
            in.fire = i > 0;  // pressed, not held from before
            in.move.x = std::sin(static_cast<float>(i) / 170.0f);
            w.tick(in);
        }
        CHECK_FALSE(w.mission_won());
        CHECK(w.mission()->act == act);
    }
}
