#include "game/mission.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <numbers>

namespace shooter {

namespace {

using enum Formation;

// The three ways a formation enters, so the scripts below read as a list of what comes when.
/// `delay` seconds after the formation before it.
constexpr WaveGroup after(float delay, Formation f, float x) { return {f, delay, x, false}; }
/// Together with the formation before it.
constexpr WaveGroup with(Formation f, float x) { return {f, 0.0f, x, false}; }
/// After the breather, opening the wave's second half.
constexpr WaveGroup rest(Formation f, float x) { return {f, 0.0f, x, true}; }

// ---------------------------------------------------------------- Tryouts

// Four acts, one for each of those who test you. In the first the targets are what matters, so little else comes.
constexpr std::array kTryouts1{
    after(3.0f, DroneColumn, 300.0f), after(4.5f, DroneColumn, 170.0f), after(4.0f, DroneColumn, 430.0f),
    rest(DroneVee, 300.0f),           after(4.0f, DartPair, 220.0f),    after(3.0f, DroneColumn, 380.0f),
};
constexpr std::array kTryouts2{
    after(0.0f, DartPair, 180.0f),    after(3.0f, DartPair, 420.0f),    after(3.0f, DroneColumn, 300.0f),
    after(3.5f, DroneVee, 220.0f),    rest(DartSweep, 300.0f),          after(4.0f, DroneCross, 300.0f),
    after(3.5f, DartPair, 480.0f),    after(3.0f, DroneVee, 380.0f),
};
// Those who shoot, because there is a shield to shoot at.
constexpr std::array kTryouts3{
    after(0.0f, FighterPair, 300.0f), after(2.5f, DroneColumn, 130.0f), with(DroneColumn, 470.0f),
    after(2.5f, DartPair, 300.0f),    rest(FighterPair, 180.0f),        after(2.0f, FighterPair, 420.0f),
    after(2.5f, DartSweep, 300.0f),   after(2.0f, DroneCross, 300.0f),
};
constexpr std::array kTryouts4{
    after(0.0f, DroneWall, 300.0f),   after(2.0f, FighterPair, 150.0f), after(2.0f, FighterPair, 450.0f),
    after(2.5f, DartPair, 300.0f),    rest(TankEscort, 300.0f),         after(2.5f, DartPair, 120.0f),
    with(DartPair, 480.0f),           after(2.5f, FighterFlank, 300.0f), after(2.5f, DroneSwarm, 300.0f),
};
constexpr std::array kTryouts5{
    after(0.0f, FighterTrio, 300.0f), after(2.5f, DroneColumn, 120.0f), with(DroneColumn, 480.0f),
    after(2.5f, SplitterDrop, 300.0f), after(2.5f, FighterPair, 420.0f), rest(TankEscort, 180.0f),
    after(2.5f, TankEscort, 420.0f),  after(3.0f, DartSweep, 300.0f),   after(2.0f, FighterPair, 200.0f),
    after(2.0f, FighterFlank, 300.0f),
};
// Tanaka's wave: plenty of everything that counts for one.
constexpr std::array kTryouts6{
    after(0.0f, DroneWall, 300.0f),   after(1.5f, DroneVee, 200.0f),    after(1.5f, DroneVee, 400.0f),
    after(2.0f, DartSweep, 300.0f),   after(2.0f, DroneSwarm, 300.0f),  after(2.0f, FighterPair, 160.0f),
    with(FighterPair, 440.0f),        after(2.5f, DroneCross, 300.0f),  after(2.0f, DroneWall, 270.0f),
    rest(DroneSwarm, 200.0f),         with(DartPair, 480.0f),           after(2.0f, DroneCross, 300.0f),
    after(2.0f, DartSweep, 300.0f),   after(2.0f, FighterTrio, 300.0f), after(2.0f, DroneWall, 330.0f),
    after(2.0f, DroneSwarm, 400.0f),  after(2.0f, DroneVee, 300.0f),    after(2.0f, DartAmbush, 300.0f),
};
constexpr std::array kTryouts7{
    after(0.0f, SowerRun, 300.0f), after(2.0f, DroneColumn, 300.0f), after(2.25f, DartPair, 160.0f),
    with(DartPair, 440.0f), rest(FighterTrio, 300.0f), after(2.5f, DroneColumn, 120.0f),
    with(DroneColumn, 480.0f), after(2.0f, DartSweep, 300.0f),
    after(2.0f, FighterFlank, 300.0f), after(1.5f, DroneSwarm, 300.0f), after(2.5f, DartAmbush, 300.0f),
};
constexpr std::array kTryouts8{
    after(0.0f, DartSweep, 300.0f), after(1.5f, DartSweep, 300.0f), after(2.0f, SplitterDrop, 160.0f),
    with(SplitterDrop, 440.0f), rest(TankEscort, 300.0f), after(2.0f, FighterPair, 140.0f),
    with(FighterPair, 460.0f), after(2.25f, DroneVee, 300.0f),
    after(2.0f, DroneCross, 300.0f), after(2.0f, StrikeGroup, 300.0f), after(3.0f, DartAmbush, 300.0f),
};
constexpr std::array kTryouts9{
    after(0.0f, TankEscort, 160.0f), after(2.0f, TankEscort, 440.0f), after(2.5f, DroneWall, 300.0f),
    after(2.0f, DartPair, 300.0f), rest(SowerRun, 300.0f), after(2.0f, FighterTrio, 300.0f),
    after(2.5f, DroneVee, 200.0f), after(1.5f, DroneVee, 400.0f),
    after(2.0f, WardenScreen, 300.0f), after(3.0f, DartAmbush, 300.0f), after(2.0f, DroneSwarm, 300.0f),
};
// All of them, and then the one who leads them.
constexpr std::array kTryouts10{
    after(0.0f, FighterTrio, 300.0f), after(2.0f, DroneWall, 300.0f), after(2.0f, SplitterDrop, 300.0f),
    after(2.5f, StrikeGroup, 300.0f), after(3.0f, DartSweep, 300.0f), after(2.0f, FighterFlank, 300.0f),
    after(2.0f, DroneSwarm, 300.0f), rest(CaptainDrop, 300.0f),
};
constexpr std::array kTryouts{
    MissionWave{1, kTryouts1}, MissionWave{2, kTryouts2}, MissionWave{3, kTryouts3}, MissionWave{4, kTryouts4},
    MissionWave{5, kTryouts5}, MissionWave{5, kTryouts6}, MissionWave{6, kTryouts7}, MissionWave{7, kTryouts8},
    MissionWave{8, kTryouts9}, MissionWave{9, kTryouts10},
};
constexpr std::array kTryoutsActs{
    MissionAct{1, "WREN'S TARGETS", "HIT 20 PAINTED TARGETS. LOOK BEHIND YOU"},
    MissionAct{3, "BEAR'S SHIELD", "STAY BY BEAR AND BRING HIM THROUGH"},
    MissionAct{6, "TANAKA'S COUNT", "SHOOT DOWN MORE THAN SHE DOES"},
    MissionAct{7, "THE REAL THING", "FOUR WAVES, AND THE ONE WHO LEADS THEM"},
};
constexpr std::array kTryoutsTasks{
    ActTask{.targets = 20},
    ActTask{.escort = true},
    ActTask{.contest = true},
    ActTask{},
};
constexpr std::array kTryoutsSquad{
    WingPlan{Wing::Bear, 3, 5}, WingPlan{Wing::Tanaka, 6, 10}, WingPlan{Wing::Bear, 7, 10}, WingPlan{Wing::Hale, 10, 10},
};

// ---------------------------------------------------------------- Home Field

// Three acts. Nearly everything comes down the middle, because what gets past the ship lands on the Perch.
// No guns yet: hold the line.
constexpr std::array kHomeField1{
    after(0.0f, DroneColumn, 300.0f), after(3.0f, DroneColumn, 200.0f), after(2.5f, DroneColumn, 400.0f),
    rest(DroneVee, 300.0f),           after(3.0f, DroneColumn, 160.0f), after(2.0f, DroneColumn, 440.0f),
    after(2.5f, DroneVee, 300.0f),
};
constexpr std::array kHomeField2{
    after(0.0f, DroneVee, 220.0f),    after(2.5f, DroneVee, 380.0f),    after(2.5f, FighterPair, 300.0f),
    rest(DroneWall, 300.0f),          after(3.0f, DroneColumn, 180.0f), with(DroneColumn, 420.0f),
    after(2.5f, DroneCross, 300.0f), after(3.0f, DroneSwarm, 300.0f),
};
constexpr std::array kHomeField3{
    after(0.0f, DartPair, 300.0f),    after(2.0f, DartPair, 180.0f),  after(2.0f, DartPair, 420.0f),
    after(2.25f, DroneColumn, 300.0f), rest(TankEscort, 300.0f),       after(3.75f, DartSweep, 300.0f),
    after(2.25f, DroneVee, 300.0f),
    after(2.5f, FighterPair, 300.0f), after(2.5f, DroneSwarm, 300.0f),
};
constexpr std::array kHomeField4{
    after(0.0f, FighterPair, 180.0f), with(FighterPair, 420.0f),     after(3.5f, DroneWall, 300.0f),
    after(2.5f, SplitterDrop, 300.0f), rest(DroneWall, 250.0f),      after(2.25f, DroneWall, 350.0f),
    after(2.5f, DartPair, 300.0f),
    after(2.5f, FighterFlank, 300.0f), after(2.5f, DroneCross, 300.0f),
};
// Wren is outside with the guns, and the raiders come for her while the rest keep the ship busy.
constexpr std::array kHomeField5{
    after(0.0f, RaidPair, 170.0f),    after(3.0f, DroneColumn, 440.0f), after(2.25f, DroneVee, 300.0f),
    after(3.0f, RaidPair, 430.0f),    after(2.5f, FighterPair, 220.0f), after(2.5f, DroneWall, 300.0f),
    after(3.0f, RaidPair, 200.0f),    after(2.5f, DartSweep, 300.0f),   after(2.5f, DroneCross, 300.0f),
    after(2.5f, RaidPair, 400.0f),
};
constexpr std::array kHomeField6{
    after(0.0f, DroneWall, 300.0f),   after(2.25f, RaidPair, 440.0f),  after(2.5f, SplitterDrop, 220.0f),
    after(3.0f, DroneColumn, 460.0f), after(2.0f, DartPair, 300.0f),   rest(RaidPair, 160.0f),
    with(RaidPair, 440.0f),           after(3.0f, DroneCross, 300.0f), after(2.5f, FighterPair, 380.0f),
    after(3.0f, DroneSwarm, 300.0f),  after(3.0f, RaidPair, 240.0f),
};
constexpr std::array kHomeField7{
    after(0.0f, TankEscort, 420.0f),  after(2.5f, RaidPair, 160.0f),   after(3.0f, DartPair, 300.0f),
    after(2.0f, DroneVee, 260.0f),    after(3.0f, RaidPair, 440.0f),   after(2.5f, FighterFlank, 300.0f),
    after(3.0f, DroneWall, 300.0f),   after(2.5f, RaidPair, 300.0f),   after(2.5f, DartSweep, 300.0f),
    after(2.5f, FighterPair, 420.0f), after(2.5f, RaidPair, 160.0f),
};
constexpr std::array kHomeField8{
    after(0.0f, RaidPair, 180.0f),    with(RaidPair, 420.0f),          after(3.0f, DroneWall, 300.0f),
    after(2.5f, FighterTrio, 300.0f), after(2.5f, DroneColumn, 180.0f), rest(TankPair, 300.0f),
    after(3.0f, RaidPair, 200.0f),    after(2.5f, DroneColumn, 440.0f), after(2.25f, SplitterDrop, 400.0f),
    after(3.0f, RaidPair, 420.0f),    after(2.5f, DroneSwarm, 300.0f),
};
constexpr std::array kHomeField9{
    after(0.0f, SowerRun, 300.0f),    after(3.0f, RaidPair, 420.0f),   after(2.5f, FighterPair, 180.0f),
    after(2.5f, DartAmbush, 300.0f),  after(3.0f, RaidPair, 160.0f),   rest(DroneVee, 300.0f),
    after(2.5f, SplitterDrop, 300.0f), after(3.0f, RaidPair, 440.0f),  with(RaidPair, 160.0f),
    after(3.0f, FighterTrio, 300.0f), after(2.5f, DroneWall, 300.0f),
};
constexpr std::array kHomeField10{
    after(0.0f, DartSweep, 300.0f),   after(2.0f, RaidPair, 300.0f),   after(2.5f, StrikeGroup, 300.0f),
    after(3.0f, RaidPair, 160.0f),    with(RaidPair, 440.0f),          after(3.0f, DroneSwarm, 300.0f),
    after(3.0f, DartPair, 180.0f),    with(DartPair, 420.0f),          after(2.5f, DroneWall, 300.0f),
    after(2.5f, FighterFlank, 300.0f), after(3.0f, RaidPair, 300.0f),
};
// Three breakers, one a wave. They start off to the side, clear of the guns.
constexpr std::array kHomeField11{
    after(0.0f, BreakerDrop, 90.0f),  after(5.0f, DroneColumn, 420.0f), after(3.0f, DartPair, 300.0f),
    after(3.5f, DroneVee, 380.0f),    after(3.5f, RaidPair, 440.0f),    after(3.0f, FighterPair, 300.0f),
    after(3.5f, DroneCross, 300.0f),  after(3.5f, DartSweep, 300.0f),
};
constexpr std::array kHomeField12{
    after(0.0f, DroneWall, 300.0f),   after(2.0f, BreakerDrop, 510.0f), after(5.0f, FighterPair, 180.0f),
    after(3.5f, RaidPair, 160.0f),    after(3.0f, DroneCross, 300.0f),  after(3.5f, DartSweep, 300.0f),
    after(3.0f, DroneColumn, 220.0f), after(3.0f, FighterFlank, 300.0f), after(3.5f, RaidPair, 440.0f),
    after(3.0f, DroneVee, 300.0f),
};
constexpr std::array kHomeField13{
    after(0.0f, SplitterDrop, 400.0f), after(2.0f, BreakerDrop, 90.0f), after(5.0f, DroneSwarm, 400.0f),
    after(3.5f, RaidPair, 160.0f),     with(RaidPair, 440.0f),          after(3.5f, FighterTrio, 300.0f),
    after(3.5f, DroneWall, 300.0f),    after(3.0f, DartPair, 180.0f),   with(DartPair, 420.0f),
    after(3.0f, WardenScreen, 300.0f), after(4.0f, RaidPair, 300.0f),   after(3.0f, DroneColumn, 160.0f),
    with(DroneColumn, 440.0f),
};
constexpr std::array kHomeField{
    MissionWave{1, kHomeField1},  MissionWave{2, kHomeField2},  MissionWave{3, kHomeField3},
    MissionWave{4, kHomeField4},  MissionWave{4, kHomeField5},  MissionWave{4, kHomeField6},
    MissionWave{5, kHomeField7},  MissionWave{5, kHomeField8},  MissionWave{5, kHomeField9},
    MissionWave{6, kHomeField10}, MissionWave{6, kHomeField11}, MissionWave{6, kHomeField12},
    MissionWave{7, kHomeField13},
};
constexpr std::array kHomeFieldActs{
    MissionAct{1, "NO GUNS", "KEEP THEM OFF THE PERCH"},
    MissionAct{5, "COVER WREN", "SHOOT THE RAIDERS WHO GO FOR HER"},
    MissionAct{11, "HEAVY SHIPS", "LEAD THEM IN FRONT OF WREN'S GUNS"},
};

// ---------------------------------------------------------------- Special Delivery

// Light, with room to chase what falls: the hunters after the drivers come on top of this. An act starts
// over until its last driver is through.
constexpr std::array kDelivery1{
    after(2.0f, DroneColumn, 300.0f), after(2.75f, DartPair, 150.0f), after(2.5f, DroneColumn, 460.0f),
    rest(DartPair, 450.0f),           after(2.75f, DroneVee, 300.0f), after(2.5f, DroneCross, 300.0f),
};
constexpr std::array kDelivery2{
    after(0.0f, FighterPair, 300.0f), after(3.0f, DroneColumn, 140.0f), after(2.75f, DartPair, 400.0f),
    rest(DroneVee, 220.0f),           after(2.75f, DartSweep, 300.0f),   after(2.5f, DroneSwarm, 300.0f),
};
constexpr std::array kDelivery3{
    after(0.0f, SplitterDrop, 300.0f), after(3.0f, DroneColumn, 460.0f), after(2.75f, DroneColumn, 140.0f),
    rest(FighterPair, 300.0f),         after(2.75f, DartPair, 300.0f),    after(2.5f, DroneCross, 300.0f),
    after(2.5f, DartSweep, 300.0f),
};
constexpr std::array kDelivery4{
    after(0.0f, DroneWall, 300.0f),    after(2.75f, FighterPair, 180.0f), after(2.75f, DartPair, 430.0f),
    rest(TankEscort, 300.0f),          after(2.75f, DroneColumn, 140.0f), after(2.5f, DartSweep, 300.0f),
};
// Crowds that the red parcels go off well in.
constexpr std::array kDelivery5{
    after(1.0f, DroneSwarm, 300.0f),   after(3.0f, FighterPair, 420.0f), after(2.75f, DroneVee, 200.0f),
    rest(DroneWall, 300.0f),           after(2.75f, SplitterDrop, 200.0f), after(2.75f, DroneSwarm, 380.0f),
};
constexpr std::array kDelivery6{
    after(0.0f, FighterTrio, 300.0f),  after(3.0f, DroneSwarm, 220.0f),  after(2.75f, DartPair, 300.0f),
    rest(DroneVee, 380.0f),            after(2.5f, DroneCross, 300.0f),  after(2.5f, FighterFlank, 300.0f),
};
constexpr std::array kDelivery7{
    after(0.0f, DroneWall, 300.0f),    after(2.5f, SplitterDrop, 420.0f), after(2.75f, DartSweep, 300.0f),
    rest(DroneSwarm, 300.0f),          after(2.75f, TankEscort, 180.0f),  after(2.75f, FighterPair, 420.0f),
};
constexpr std::array kDelivery8{
    after(0.0f, StrikeGroup, 300.0f),  after(3.0f, DroneVee, 200.0f),    after(2.5f, DartSweep, 300.0f),
    rest(FighterTrio, 300.0f),         after(2.75f, DroneSwarm, 300.0f),  after(2.75f, DartAmbush, 300.0f),
};
// The hauler takes up the top of the field, so less comes down it.
constexpr std::array kDelivery9{
    after(2.5f, DroneCross, 300.0f),   after(3.0f, DartPair, 460.0f),    after(2.75f, FighterFlank, 300.0f),
    rest(DroneColumn, 440.0f),         after(2.75f, DartAmbush, 300.0f),  after(2.75f, DroneVee, 400.0f),
};
constexpr std::array kDelivery10{
    after(0.0f, FighterPair, 440.0f),  after(3.0f, DroneCross, 300.0f),  after(2.75f, DartSweep, 300.0f),
    rest(SplitterDrop, 160.0f),        after(3.0f, FighterFlank, 300.0f), after(2.75f, DroneSwarm, 160.0f),
};
constexpr std::array kDelivery11{
    after(0.0f, DroneWall, 240.0f),    after(2.75f, DartAmbush, 300.0f),  after(2.75f, FighterPair, 160.0f),
    rest(DroneCross, 300.0f),          after(2.75f, TankEscort, 160.0f),  after(3.0f, DartSweep, 300.0f),
};
constexpr std::array kDelivery{
    MissionWave{2, kDelivery1}, MissionWave{3, kDelivery2}, MissionWave{3, kDelivery3}, MissionWave{4, kDelivery4},
    MissionWave{4, kDelivery5}, MissionWave{4, kDelivery6}, MissionWave{5, kDelivery7}, MissionWave{5, kDelivery8},
    MissionWave{5, kDelivery9}, MissionWave{6, kDelivery10}, MissionWave{6, kDelivery11},
};
constexpr std::array kDeliveryActs{
    MissionAct{1, "MOVING TARGETS", "SHOOT THE RAIDERS OFF THE DRIVERS"},
    MissionAct{5, "RETURN TO SENDER", "SHOOT THE RED ONES NEAR HIS SHIPS"},
    MissionAct{9, "THE BIG ORDER", "GET DOV'S HAULER ACROSS THE LANE"},
};
constexpr std::array kDeliveryCouriers{
    CourierRun{.launches = 12, .gap = 10.0f, .hunters = 1},
    CourierRun{.launches = 9, .abreast = 2, .gap = 13.0f, .hunters = 2},
    CourierRun{.order = 56},
};

// ---------------------------------------------------------------- Fill Her Up

// Darts and aimed shots: what makes staying in one place hard. An act starts over until its rings are full.
constexpr std::array kFillUp1{
    after(0.0f, DartPair, 180.0f),    after(2.5f, DartPair, 420.0f),  after(2.5f, FighterPair, 300.0f),
    after(3.0f, DroneColumn, 180.0f), rest(DartSweep, 300.0f),        after(3.0f, DroneColumn, 420.0f),
    after(2.5f, FighterPair, 180.0f), after(2.5f, DroneCross, 300.0f),
};
constexpr std::array kFillUp2{
    after(0.0f, FighterPair, 180.0f), with(FighterPair, 420.0f),      after(3.0f, DartSweep, 300.0f),
    after(2.75f, DroneVee, 300.0f),    rest(TankEscort, 300.0f),       after(3.0f, DartPair, 180.0f),
    with(DartPair, 420.0f),           after(2.5f, DroneColumn, 300.0f), after(2.5f, DroneSwarm, 300.0f),
};
constexpr std::array kFillUp3{
    after(0.0f, SplitterDrop, 200.0f), after(2.5f, SplitterDrop, 400.0f), after(2.75f, DroneWall, 300.0f),
    after(2.5f, DartPair, 300.0f),     rest(FighterTrio, 300.0f),         after(3.0f, DartSweep, 300.0f),
    after(2.5f, DroneColumn, 160.0f),  with(DroneColumn, 440.0f),         after(2.5f, FighterFlank, 300.0f),
};
constexpr std::array kFillUp4{
    after(0.0f, DroneWall, 300.0f),   after(2.5f, FighterPair, 180.0f), with(FighterPair, 420.0f),
    after(2.75f, DartPair, 180.0f),    with(DartPair, 420.0f),           rest(TankEscort, 180.0f),
    after(2.5f, DroneVee, 380.0f),    after(2.75f, DartSweep, 300.0f),   after(2.5f, DroneSwarm, 300.0f),
};
// The thieves come in pairs, for the rings that were full before first.
constexpr std::array kFillUp5{
    after(1.0f, DroneColumn, 300.0f), after(3.0f, ThiefPair, 160.0f),  after(4.0f, DroneVee, 400.0f),
    after(3.5f, DartPair, 180.0f),    after(3.0f, ThiefPair, 440.0f),  rest(FighterPair, 300.0f),
    after(3.0f, DroneWall, 300.0f),   after(3.5f, ThiefPair, 160.0f),
};
constexpr std::array kFillUp6{
    after(0.0f, DartSweep, 300.0f),   after(3.0f, ThiefPair, 440.0f),  after(4.0f, DroneSwarm, 300.0f),
    rest(SplitterDrop, 300.0f),       after(3.5f, ThiefPair, 160.0f),
    after(3.5f, DroneCross, 300.0f),
};
constexpr std::array kFillUp7{
    after(0.0f, ThiefPair, 160.0f),   with(ThiefPair, 440.0f),         after(4.5f, DroneWall, 300.0f),
    after(3.5f, DartPair, 300.0f),    after(3.0f, FighterPair, 300.0f), rest(DroneVee, 300.0f),
    after(3.0f, ThiefPair, 160.0f),   after(4.0f, DartSweep, 300.0f),
};
constexpr std::array kFillUp8{
    after(0.0f, DroneSwarm, 420.0f),  after(3.0f, ThiefPair, 440.0f),  after(4.0f, FighterPair, 180.0f),
    after(3.5f, ThiefPair, 160.0f),   rest(DroneColumn, 180.0f),       with(DroneColumn, 420.0f),
    after(4.0f, DartAmbush, 300.0f),
};
// Nothing holds still any more, so what comes for the ship comes from every side.
constexpr std::array kFillUp9{
    after(3.0f, DroneCross, 300.0f),  after(3.5f, ThiefPair, 440.0f),  after(4.0f, DartPair, 180.0f),
    with(DartPair, 420.0f),           after(3.0f, FighterFlank, 300.0f), rest(DroneWall, 300.0f),
    after(3.0f, ThiefPair, 160.0f),   after(4.0f, DartAmbush, 300.0f),
};
constexpr std::array kFillUp10{
    after(0.0f, FighterPair, 300.0f), after(3.5f, ThiefPair, 160.0f),  after(4.0f, DroneCross, 300.0f),
    after(3.0f, SplitterDrop, 400.0f), rest(DartSweep, 300.0f),        after(3.0f, ThiefPair, 440.0f),
    after(4.0f, FighterFlank, 300.0f), after(3.5f, DroneVee, 300.0f),
};
constexpr std::array kFillUp11{
    after(0.0f, DroneSwarm, 300.0f),  after(4.0f, ThiefPair, 440.0f),  with(ThiefPair, 160.0f),
    after(4.0f, DartAmbush, 300.0f),  after(3.5f, FighterTrio, 300.0f), rest(SowerRun, 300.0f),
    after(3.0f, ThiefPair, 160.0f),   after(4.0f, DroneCross, 300.0f),
};
constexpr std::array kFillUp{
    MissionWave{1, kFillUp1}, MissionWave{2, kFillUp2}, MissionWave{2, kFillUp3}, MissionWave{3, kFillUp4},
    MissionWave{2, kFillUp5}, MissionWave{3, kFillUp6}, MissionWave{3, kFillUp7}, MissionWave{4, kFillUp8},
    MissionWave{4, kFillUp9}, MissionWave{5, kFillUp10}, MissionWave{5, kFillUp11},
};
constexpr std::array kFillUpActs{
    MissionAct{1, "TWO TANKS", "STAY INSIDE EACH RING UNTIL IT FILLS"},
    MissionAct{5, "FREE FUEL", "KEEP FILLING, AND CUT THE THIEVES OFF"},
    MissionAct{9, "TANK ON TOW", "STAY IN THE RING THE HAULER PULLS"},
};
// One either side and at different heights, so changing rings is a flight of its own. The third is higher
// up, where there is less time to see what comes.
constexpr std::array kFillUpRings{
    RingPlan{.act = 0, .last_act = 1, .seconds = 54.0f, .at = {170.0f, 660.0f}},
    RingPlan{.act = 0, .last_act = 1, .seconds = 54.0f, .at = {430.0f, 540.0f}},
    RingPlan{.act = 1, .last_act = 1, .seconds = 62.0f, .at = {300.0f, 430.0f}},
    RingPlan{.act = 2, .last_act = 2, .seconds = 105.0f, .towed = true},
};

// ---------------------------------------------------------------- Late for Dinner

// What is in the lane, from the top of a stretch down. Two gates to a stretch, and nothing that the slowest
// ship can't get round with the lane at its fastest.
constexpr std::array kLaneSlalom{
    LaneRow{0.0f, "..G......."},  LaneRow{2.0f, "o....O...s"},  LaneRow{4.0f, "...o....O."},
    LaneRow{6.0f, "......G..."},  LaneRow{8.0f, ".O...s..o."},  LaneRow{10.0f, "o...O....s"},
};
constexpr std::array kLaneScrap{
    LaneRow{0.0f, ".....G...."},  LaneRow{1.6f, "s.s....s.o"},  LaneRow{3.2f, ".o..s.s..s"},
    LaneRow{4.8f, "s..o..s..."},  LaneRow{6.4f, ".......G.."},  LaneRow{8.0f, ".s.s.o...s"},
    LaneRow{9.6f, "o....s.s.."},
};
constexpr std::array kLaneYard{
    LaneRow{0.0f, "O.o.....oO"},  LaneRow{2.2f, "....G....."},  LaneRow{4.2f, ".O......O."},
    LaneRow{6.2f, "o...O.O..."},  LaneRow{8.4f, ".G........"},  LaneRow{10.2f, "...O...o.s"},
};
constexpr std::array kLaneNeedle{
    LaneRow{0.0f, "OO......OO"},  LaneRow{1.6f, ".Oo....oO."},  LaneRow{2.4f, "....G....."},
    LaneRow{4.2f, "s..s..s..s"},  LaneRow{6.0f, "..OO...s.."},  LaneRow{7.6f, "......G..."},
    LaneRow{9.4f, ".s..O..o.."},
};
constexpr std::array kLaneFirstWall{
    LaneRow{0.0f, "####...###"},  LaneRow{2.4f, "....G....."},  LaneRow{4.6f, "##....####"},
    LaneRow{6.8f, ".o..s....."},  LaneRow{8.0f, "......G..."},  LaneRow{10.2f, "#####...##"},
};
constexpr std::array kLanePosters{
    LaneRow{0.0f, "###====###"},  LaneRow{2.6f, "....G....."},  LaneRow{5.0f, "==#####==="},
    LaneRow{7.4f, ".......G.."},  LaneRow{9.6f, "#===##===#"},
};
constexpr std::array kLaneShortCut{  // straight on through the cloth, or the long way round
    LaneRow{0.0f, "...##===##"},  LaneRow{2.2f, "......G..."},  LaneRow{4.6f, "##===##..."},
    LaneRow{6.8f, "...G......"},  LaneRow{9.2f, "..##===###"},
};
constexpr std::array kLaneChicane{
    LaneRow{0.0f, "######...."},  LaneRow{2.6f, "....######"},  LaneRow{4.2f, ".G........"},
    LaneRow{6.2f, "#####....."},  LaneRow{8.8f, "...#######"},  LaneRow{10.2f, ".G........"},
};
constexpr std::array kLaneSwing{  // walls that slide from side to side
    LaneRow{0.0f, "###....###", 70.0f},  LaneRow{2.6f, "....G.....", 60.0f}, LaneRow{5.0f, "##....####", -70.0f},
    LaneRow{7.4f, "......G...", 60.0f},  LaneRow{9.8f, "###....###", 90.0f},
};
constexpr std::array kLaneTurnstile{
    LaneRow{0.0f, "#===#===##", 60.0f},  LaneRow{2.4f, "...G......"},         LaneRow{4.6f, "##===#...#", -60.0f},
    LaneRow{6.8f, "s..o...s.."},         LaneRow{8.2f, "......G...", 40.0f},  LaneRow{10.4f, "==##...###"},
};
constexpr std::array kLaneRubble{
    LaneRow{0.0f, "O....s...O"},  LaneRow{1.8f, "####...###"},  LaneRow{3.6f, "....G....."},
    LaneRow{5.2f, ".s.o..O..."},  LaneRow{6.8f, "##===#####"},  LaneRow{8.8f, "..G......."},
    LaneRow{10.4f, "o.s...s..O"},
};
constexpr std::array kLaneHome{  // clear ahead, with the doors in sight
    LaneRow{0.0f, "...G......"},  LaneRow{2.0f, "s....s...."},  LaneRow{4.0f, "......G..."},
};
constexpr LaneSection kSlalom{12.0f, kLaneSlalom};
constexpr LaneSection kScrap{11.5f, kLaneScrap};
constexpr LaneSection kYard{12.0f, kLaneYard};
constexpr LaneSection kNeedle{11.0f, kLaneNeedle};
constexpr LaneSection kFirstWall{12.5f, kLaneFirstWall};
constexpr LaneSection kPosters{12.0f, kLanePosters};
constexpr LaneSection kShortCut{11.5f, kLaneShortCut};
constexpr LaneSection kChicane{12.0f, kLaneChicane};
constexpr LaneSection kSwing{12.5f, kLaneSwing};
constexpr LaneSection kTurnstile{12.5f, kLaneTurnstile};
constexpr LaneSection kRubble{12.0f, kLaneRubble};
constexpr LaneSection kHome{10.0f, kLaneHome};

constexpr std::array kLaneOut{
    LaneLeg{&kSlalom},       LaneLeg{&kScrap},      LaneLeg{&kYard},   LaneLeg{&kSlalom, true},
    LaneLeg{&kNeedle},       LaneLeg{&kScrap, true}, LaneLeg{&kYard, true}, LaneLeg{&kNeedle, true},
    LaneLeg{&kSlalom},       LaneLeg{&kScrap},      LaneLeg{&kNeedle}, LaneLeg{&kYard},
};
constexpr std::array kLaneClosed{
    LaneLeg{&kFirstWall},    LaneLeg{&kPosters},        LaneLeg{&kSlalom},         LaneLeg{&kShortCut},
    LaneLeg{&kChicane},      LaneLeg{&kPosters, true},  LaneLeg{&kNeedle},         LaneLeg{&kFirstWall, true},
    LaneLeg{&kShortCut, true}, LaneLeg{&kChicane, true}, LaneLeg{&kPosters},       LaneLeg{&kScrap},
};
constexpr std::array kLaneLast{
    LaneLeg{&kSwing},        LaneLeg{&kRubble},      LaneLeg{&kTurnstile},     LaneLeg{&kChicane},
    LaneLeg{&kSwing, true},  LaneLeg{&kNeedle},      LaneLeg{&kTurnstile, true}, LaneLeg{&kRubble, true},
    LaneLeg{&kShortCut},     LaneLeg{&kSwing},       LaneLeg{&kChicane, true}, LaneLeg{&kHome},
};
constexpr std::array kDinnerLane{LanePlan{kLaneOut}, LanePlan{kLaneClosed}, LanePlan{kLaneLast}};

// Company on the way. There is enough to fly round, so it comes in small numbers, with pauses.
constexpr std::array kDinner1{
    after(1.0f, DartPair, 160.0f),     after(4.0f, DroneColumn, 300.0f), after(5.0f, FighterPair, 300.0f),
    after(5.0f, DartPair, 440.0f),     after(4.0f, DroneCross, 300.0f),
};
constexpr std::array kDinner2{
    after(0.5f, DroneVee, 300.0f),     after(5.0f, DartSweep, 300.0f),   after(5.0f, FighterPair, 180.0f),
    after(4.0f, DroneColumn, 420.0f),
};
constexpr std::array kDinner3{
    after(0.5f, SplitterDrop, 300.0f), after(5.0f, DroneCross, 300.0f),  after(4.0f, DartPair, 300.0f),
    after(4.0f, FighterTrio, 300.0f),
};
constexpr std::array kDinner4{
    after(0.5f, DroneSwarm, 300.0f),   after(5.0f, FighterPair, 420.0f), after(4.0f, DartSweep, 300.0f),
    after(4.0f, TankEscort, 300.0f),
};
// They have all turned round: from the second act on some come from behind.
constexpr std::array kDinner5{
    after(1.0f, DartAmbush, 300.0f),   after(5.0f, FighterPair, 300.0f), after(5.0f, DroneCross, 300.0f),
    after(5.0f, DartAmbush, 300.0f),
};
constexpr std::array kDinner6{
    after(0.5f, FighterFlank, 300.0f), after(5.0f, DroneVee, 300.0f),    after(5.0f, DartPair, 300.0f),
    after(4.0f, SplitterDrop, 300.0f),
};
constexpr std::array kDinner7{
    after(0.5f, DartSweep, 300.0f),    after(4.0f, FighterTrio, 300.0f), after(6.0f, DartAmbush, 300.0f),
    after(4.0f, DroneColumn, 300.0f),
};
constexpr std::array kDinner8{
    after(0.5f, TankEscort, 300.0f),   after(6.0f, DartAmbush, 300.0f),  after(4.0f, FighterPair, 180.0f),
    after(5.0f, DroneSwarm, 300.0f),
};
constexpr std::array kDinner9{
    after(1.0f, DroneColumn, 300.0f),  after(5.0f, DartPair, 180.0f),    with(DartPair, 420.0f),
    after(5.0f, DroneVee, 300.0f),     after(5.0f, DartAmbush, 300.0f),
};
constexpr std::array kDinner10{
    after(0.5f, SplitterDrop, 180.0f), with(SplitterDrop, 420.0f),       after(6.0f, FighterPair, 300.0f),
    after(5.0f, DartSweep, 300.0f),    after(4.0f, DroneCross, 300.0f),
};
constexpr std::array kDinner11{
    after(0.5f, DartAmbush, 300.0f),   after(4.0f, FighterTrio, 300.0f), after(6.0f, DartPair, 300.0f),
    after(4.0f, TankEscort, 300.0f),
};
constexpr std::array kDinner12{
    after(0.5f, DartSweep, 300.0f),    after(3.0f, DroneCross, 300.0f),  after(5.0f, FighterFlank, 300.0f),
    after(5.0f, DartAmbush, 300.0f),
};
constexpr std::array kDinner{
    MissionWave{2, kDinner1}, MissionWave{2, kDinner2},  MissionWave{3, kDinner3},  MissionWave{3, kDinner4},
    MissionWave{3, kDinner5}, MissionWave{4, kDinner6},  MissionWave{4, kDinner7},  MissionWave{5, kDinner8},
    MissionWave{4, kDinner9}, MissionWave{5, kDinner10}, MissionWave{5, kDinner11}, MissionWave{6, kDinner12},
};
constexpr std::array kDinnerActs{
    MissionAct{1, "THE SHORT WAY", "GATES ADD TIME. FLY HIGH TO GO FASTER"},
    MissionAct{5, "ROAD CLOSED", "SHOOT THROUGH KANE'S POSTERS"},
    MissionAct{9, "MIND THE GAP", "BE THROUGH THE DOORS BEFORE THEY SHUT"},
};

// ---------------------------------------------------------------- Crossfire

// Everything fires twice as fast, so nearly all of it is small and quick, and there is a lot of it: that is what
// keeps the guns charged.
constexpr std::array kCrossfire1{
    after(0.0f, DroneColumn, 180.0f), with(DroneColumn, 420.0f), after(3.0f, DroneVee, 300.0f),
    after(2.5f, DroneSwarm, 200.0f), after(2.5f, DartPair, 440.0f), after(2.0f, DroneSwarm, 400.0f),
    after(2.5f, DroneCross, 300.0f), after(2.5f, DroneWall, 300.0f), after(2.0f, DartPair, 160.0f),
    after(2.0f, DroneSwarm, 300.0f),
};
constexpr std::array kCrossfire2{
    after(0.0f, DroneSwarm, 180.0f), after(2.0f, DartPair, 460.0f), after(2.0f, DroneCross, 300.0f),
    after(2.5f, DartSweep, 300.0f), after(2.5f, DroneWall, 270.0f), after(2.0f, DroneVee, 220.0f),
    with(DartPair, 480.0f), after(2.5f, DroneSwarm, 400.0f), after(2.0f, DartAmbush, 300.0f),
    after(2.0f, DartSweep, 300.0f),
};
constexpr std::array kCrossfire3{
    after(0.0f, FighterPair, 300.0f), after(2.0f, DroneSwarm, 160.0f), with(DroneColumn, 460.0f),
    after(2.5f, FighterPair, 420.0f), after(2.0f, DroneCross, 300.0f), after(2.0f, FighterFlank, 300.0f),
    after(2.5f, DroneWall, 330.0f), after(2.0f, FighterTrio, 300.0f), after(2.0f, DartSweep, 300.0f),
    after(2.0f, DroneSwarm, 300.0f),
};
constexpr std::array kCrossfire4{
    after(0.0f, SplitterDrop, 160.0f), with(SplitterDrop, 440.0f), after(2.5f, DroneSwarm, 300.0f),
    after(2.0f, DroneVee, 200.0f), with(DartPair, 460.0f), after(2.0f, SowerRun, 300.0f),
    after(2.0f, DroneCross, 300.0f), after(2.0f, FighterPair, 300.0f), after(2.0f, DroneWall, 300.0f),
    after(2.0f, DroneSwarm, 200.0f), after(2.0f, DartAmbush, 300.0f),
};
constexpr std::array kCrossfire5{
    after(0.0f, TankEscort, 180.0f), with(DartPair, 460.0f), after(2.0f, TankEscort, 420.0f),
    after(2.5f, DroneSwarm, 300.0f), after(2.0f, SplitterDrop, 300.0f), after(2.0f, DroneWall, 300.0f),
    after(2.0f, FighterTrio, 300.0f), after(2.0f, DartAmbush, 300.0f), after(2.0f, TankPair, 300.0f),
    after(2.0f, DroneSwarm, 300.0f),
};
constexpr std::array kCrossfire6{
    after(0.0f, RiveterCrew, 300.0f), after(3.0f, DroneColumn, 180.0f), with(DroneColumn, 420.0f),
    after(2.0f, DroneVee, 300.0f), after(2.0f, DartPair, 160.0f), with(DartPair, 440.0f),
    after(2.0f, RiveterCrew, 300.0f), after(2.0f, DroneSwarm, 200.0f), after(2.0f, DroneSwarm, 400.0f),
    after(2.0f, DroneWall, 300.0f), after(2.0f, RiveterCrew, 300.0f), after(2.0f, DartSweep, 300.0f),
};
constexpr std::array kCrossfire7{
    after(0.0f, RiveterCrew, 300.0f), after(2.0f, FighterPair, 180.0f), with(FighterPair, 420.0f),
    after(2.0f, DroneCross, 300.0f), after(2.0f, RiveterCrew, 300.0f), after(2.0f, FighterFlank, 300.0f),
    after(2.0f, DroneSwarm, 300.0f), after(2.0f, RiveterCrew, 300.0f), after(2.0f, FighterTrio, 300.0f),
    after(2.0f, DroneWall, 300.0f), after(2.0f, DartSweep, 300.0f),
};
constexpr std::array kCrossfire8{
    after(0.0f, SowerRun, 300.0f), after(1.5f, RiveterCrew, 300.0f), after(2.0f, DroneSwarm, 300.0f),
    after(2.0f, DroneVee, 200.0f), with(DartPair, 460.0f), after(2.0f, RiveterCrew, 300.0f),
    after(2.0f, SowerRun, 300.0f), after(2.0f, DroneCross, 300.0f), after(2.0f, SplitterDrop, 300.0f),
    after(2.0f, RiveterCrew, 300.0f), after(2.0f, DroneSwarm, 200.0f), after(2.0f, DartAmbush, 300.0f),
};
constexpr std::array kCrossfire9{
    after(0.0f, RiveterCrew, 300.0f), after(1.5f, RiveterCrew, 300.0f), after(2.5f, TankEscort, 300.0f),
    after(2.0f, DartSweep, 300.0f), after(2.0f, RiveterCrew, 300.0f), after(2.0f, LancerPair, 300.0f),
    after(2.0f, DroneSwarm, 300.0f), after(2.0f, FighterTrio, 300.0f), after(2.0f, RiveterCrew, 300.0f),
    after(2.0f, DroneWall, 300.0f), after(2.0f, StrikeGroup, 300.0f),
};
constexpr std::array kCrossfire10{
    after(0.0f, StrikeGroup, 300.0f), after(2.0f, DroneSwarm, 160.0f), with(DartPair, 440.0f),
    after(2.0f, FighterFlank, 300.0f), after(2.0f, DroneWall, 300.0f), after(2.0f, RiveterCrew, 300.0f),
    after(2.0f, SplitterDrop, 180.0f), with(SplitterDrop, 420.0f), after(2.0f, DartSweep, 300.0f),
    after(2.0f, WardenScreen, 300.0f), after(2.0f, DroneSwarm, 300.0f),
};
constexpr std::array kCrossfire11{
    after(0.0f, TankPair, 300.0f), after(2.0f, DroneSwarm, 200.0f), with(DartPair, 480.0f),
    after(2.0f, FighterTrio, 300.0f), after(2.0f, SowerRun, 300.0f), after(2.0f, RiveterCrew, 300.0f),
    after(2.0f, DroneCross, 300.0f), after(2.0f, StrikeGroup, 300.0f), after(2.0f, DartAmbush, 300.0f),
    after(2.0f, DroneSwarm, 400.0f), after(2.0f, DartSweep, 300.0f),
};
constexpr std::array kCrossfire12{
    after(0.0f, WardenScreen, 300.0f), after(2.0f, DroneSwarm, 160.0f), with(DroneColumn, 460.0f),
    after(2.0f, FighterFlank, 300.0f), after(2.0f, RiveterCrew, 300.0f), after(2.0f, TankEscort, 300.0f),
    after(2.0f, DartSweep, 300.0f), after(2.0f, SplitterDrop, 300.0f), after(2.0f, DroneWall, 300.0f),
    after(2.0f, StrikeGroup, 300.0f),
};
constexpr std::array kCrossfire13{
    after(0.0f, DroneSwarm, 200.0f), after(1.5f, DroneSwarm, 400.0f), after(2.0f, RiveterCrew, 300.0f),
    after(2.0f, FighterTrio, 300.0f), after(2.0f, DartSweep, 300.0f), rest(SentryPair, 300.0f),
};
constexpr std::array kCrossfire{
    MissionWave{2, kCrossfire1}, MissionWave{3, kCrossfire2}, MissionWave{3, kCrossfire3}, MissionWave{4, kCrossfire4},
    MissionWave{5, kCrossfire5}, MissionWave{4, kCrossfire6}, MissionWave{5, kCrossfire7}, MissionWave{5, kCrossfire8},
    MissionWave{6, kCrossfire9}, MissionWave{6, kCrossfire10}, MissionWave{7, kCrossfire11}, MissionWave{7, kCrossfire12},
    MissionWave{7, kCrossfire13},
};
constexpr std::array kCrossfireActs{
    MissionAct{1, "OLD STOCK", "SHOOT THINGS DOWN TO CHARGE YOUR GUNS"},
    MissionAct{6, "REPAIRS", "SHOOT THROUGH THE ARMOUR PATCHES"},
    MissionAct{10, "NO SIGNAL", "GET THROUGH TO THE HEART OF THE DEPOT"},
};

// ---------------------------------------------------------------- Roll Call

constexpr std::array kRoll1{
    after(1.5f, DroneVee, 300.0f),   after(2.5f, FighterPair, 420.0f), after(2.5f, DroneColumn, 140.0f),
    rest(DartPair, 300.0f),          after(2.5f, DroneSwarm, 400.0f),  after(2.5f, FighterFlank, 300.0f),
};
constexpr std::array kRoll2{
    after(0.0f, DroneWall, 300.0f),  after(2.5f, DartSweep, 300.0f),   after(2.5f, FighterPair, 180.0f),
    rest(DroneCross, 300.0f),        after(2.5f, TankEscort, 300.0f),  after(2.5f, DartPair, 460.0f),
};
constexpr std::array kRoll3{
    after(0.0f, FighterTrio, 300.0f), after(2.5f, DroneSwarm, 180.0f), after(2.5f, DartAmbush, 300.0f),
    rest(SplitterDrop, 400.0f),       after(2.5f, DroneVee, 200.0f),   after(2.5f, FighterFlank, 300.0f),
};
// Shots that come across the field are what a bundle has to fear, so these come from the sides.
constexpr std::array kRoll4{
    after(0.0f, FighterFlank, 300.0f), after(2.5f, DroneCross, 300.0f), after(2.5f, DroneColumn, 460.0f),
    rest(FighterPair, 300.0f),         after(2.5f, DartSweep, 300.0f),  after(2.5f, DroneSwarm, 300.0f),
};
constexpr std::array kRoll5{
    after(0.0f, DroneWall, 300.0f),    after(2.5f, FighterTrio, 300.0f), after(2.5f, DroneCross, 300.0f),
    rest(SplitterDrop, 160.0f),        with(SplitterDrop, 440.0f),       after(2.5f, FighterFlank, 300.0f),
};
constexpr std::array kRoll6{
    after(0.0f, TankEscort, 180.0f),   after(2.5f, DartAmbush, 300.0f),  after(2.5f, DroneSwarm, 420.0f),
    rest(FighterFlank, 300.0f),        after(2.5f, SowerRun, 300.0f),    after(2.5f, FighterPair, 420.0f),
};
// Gunners, who go for the Ninth's recorders.
constexpr std::array kRoll7{
    after(0.0f, FighterTrio, 300.0f),  after(2.5f, DroneCross, 300.0f),  after(2.5f, FighterPair, 160.0f),
    rest(FighterFlank, 300.0f),        after(2.5f, TankPair, 300.0f),    after(2.5f, FighterPair, 440.0f),
};
constexpr std::array kRoll8{
    after(0.0f, StrikeGroup, 300.0f),  after(2.5f, FighterFlank, 300.0f), after(2.5f, DroneSwarm, 300.0f),
    rest(FighterTrio, 300.0f),         after(2.5f, DartSweep, 300.0f),    after(2.5f, FighterPair, 300.0f),
};
constexpr std::array kRoll{
    MissionWave{3, kRoll1}, MissionWave{3, kRoll2}, MissionWave{4, kRoll3}, MissionWave{4, kRoll4},
    MissionWave{5, kRoll5}, MissionWave{5, kRoll6}, MissionWave{5, kRoll7}, MissionWave{6, kRoll8},
};
constexpr std::array kRollActs{
    MissionAct{1, "SCRAP METAL", "CATCH THE RECORDERS OF THREE SQUADRONS"},
    MissionAct{4, "IN BUNDLES", "CATCH THE BUNDLES BEFORE THEY BREAK UP"},
    MissionAct{7, "THE NINTH", "THEY ARE SHOOTING AT OUR RECORDERS"},
};
constexpr std::array kRollPlans{
    RollPlan{.first = 0, .squadrons = 3, .load = 46, .gap = 4.0f, .mines = 6},
    RollPlan{.first = 3, .squadrons = 4, .load = 62, .gap = 11.0f, .bundle = 5, .mines = 4},
    // The Eighth's come down with the Ninth's, so there is one to choose.
    RollPlan{.first = 7, .squadrons = 2, .load = 46, .gap = 5.0f, .mines = 5, .shot_at = true, .last = true},
};

// ---------------------------------------------------------------- Both Wings

// They come down the side that she is working on, so there is somewhere to be.
constexpr std::array kWings1{
    after(1.5f, DroneVee, 220.0f),    after(3.0f, FighterPair, 180.0f), after(3.0f, DroneColumn, 120.0f),
    rest(DartPair, 200.0f),           after(3.0f, DroneCross, 300.0f),  after(3.0f, FighterPair, 260.0f),
};
constexpr std::array kWings2{
    after(0.0f, FighterPair, 180.0f), after(3.0f, DroneWall, 300.0f),   after(3.0f, DartPair, 140.0f),
    rest(DroneVee, 240.0f),           after(3.0f, FighterFlank, 300.0f), after(3.0f, DroneColumn, 180.0f),
};
constexpr std::array kWings3{
    after(0.0f, FighterTrio, 240.0f), after(3.0f, DroneSwarm, 200.0f),  after(3.0f, DartSweep, 300.0f),
    rest(TankEscort, 200.0f),         after(3.0f, DroneCross, 300.0f),  after(3.0f, FighterPair, 160.0f),
};
// The thieves are after the parts of the right wing.
constexpr std::array kWings4{
    after(0.0f, DroneColumn, 420.0f), after(4.0f, ThiefPair, 480.0f),   after(3.0f, FighterPair, 380.0f),
    after(4.0f, DroneVee, 380.0f),    after(3.0f, DartPair, 440.0f),    after(3.0f, ThiefPair, 120.0f),
};
constexpr std::array kWings5{
    after(0.0f, FighterPair, 420.0f), after(3.0f, ThiefPair, 120.0f),   after(3.0f, DroneCross, 300.0f),
    after(4.0f, SplitterDrop, 400.0f), after(3.0f, ThiefPair, 480.0f),  after(3.0f, FighterFlank, 300.0f),
};
constexpr std::array kWings6{
    after(0.0f, ThiefPair, 480.0f),   after(3.0f, DroneSwarm, 400.0f),  after(3.0f, FighterTrio, 360.0f),
    after(4.0f, DartSweep, 300.0f),   after(3.0f, ThiefPair, 120.0f),   after(3.0f, DroneWall, 300.0f),
};
// Raiders for her line, and everything else that Kane has left.
constexpr std::array kWings7{
    after(0.0f, RaidPair, 160.0f),    after(3.5f, FighterPair, 300.0f), after(3.5f, DroneWall, 300.0f),
    after(3.0f, RaidPair, 440.0f),    after(3.5f, DartSweep, 300.0f),   after(3.0f, DroneVee, 300.0f),
};
constexpr std::array kWings8{
    after(0.0f, FighterPair, 180.0f), after(3.0f, RaidPair, 440.0f),    after(3.5f, DroneSwarm, 300.0f),
    after(3.0f, FighterFlank, 300.0f), after(2.0f, RaidPair, 160.0f),   after(4.0f, DroneCross, 300.0f),
};
constexpr std::array kWings9{
    after(0.0f, RaidPair, 160.0f),    after(4.0f, DroneSwarm, 300.0f),  after(3.5f, DroneCross, 300.0f),
    after(3.5f, DartPair, 300.0f),    after(3.5f, RaidPair, 440.0f),    after(3.5f, FighterPair, 420.0f),
};
constexpr std::array kWings{
    MissionWave{3, kWings1}, MissionWave{3, kWings2}, MissionWave{4, kWings3}, MissionWave{4, kWings4}, MissionWave{4, kWings5},
    MissionWave{5, kWings6}, MissionWave{3, kWings7}, MissionWave{4, kWings8}, MissionWave{4, kWings9},
};
constexpr std::array kWingsActs{
    MissionAct{1, "THE LEFT ONE", "KEEP THEIR SHOTS AWAY FROM WREN"},
    MissionAct{4, "THE RIGHT ONE", "CATCH THE PARTS AND TAKE THEM TO WREN"},
    MissionAct{7, "THE LAST WELD", "SHOOT THE RAIDERS OFF HER LINE"},
};
constexpr std::array kWingsWelds{
    WeldPlan{.first = 0, .seams = 5, .seconds = 18.0f},
    WeldPlan{.first = 5, .seams = 5, .seconds = 14.0f, .parts = true},
    WeldPlan{.first = 10, .seams = 5, .seconds = 18.0f},
};

// ---------------------------------------------------------------- Keeping Count

// Beacons to put out, among wrecks at first.
constexpr std::array kLitStretch{
    LaneRow{0.0f, "..B....B.."},  LaneRow{3.0f, "o....B...s"},  LaneRow{5.5f, ".B..o....O"},
    LaneRow{8.0f, "....B..B.."},  LaneRow{10.2f, "o..s....o."},
};
constexpr std::array kLitPairs{
    LaneRow{0.0f, "B........B"},  LaneRow{2.6f, "...O..o..."},  LaneRow{4.6f, "..B...B..."},
    LaneRow{7.0f, "o.......O."},  LaneRow{9.0f, "....B....."},  LaneRow{10.8f, "s..o...s.."},
};
constexpr std::array kLitCover{  // behind something that stops a shot from straight below
    LaneRow{0.0f, "..O....O.."},  LaneRow{0.9f, "..B....B.."},  LaneRow{4.0f, ".....O...."},
    LaneRow{4.9f, ".....B...."},  LaneRow{8.0f, "o..B..B..o"},
};
constexpr std::array kLitSingles{
    LaneRow{0.0f, "......B..."},  LaneRow{2.0f, "..B......."},  LaneRow{4.0f, ".......B.."},
    LaneRow{6.0f, ".B...o...."},  LaneRow{8.0f, "....B....."},  LaneRow{10.0f, "o......B.."},
};
constexpr std::array kLitNeedle{  // tight, with one at the end of each way in
    LaneRow{0.0f, "OO......OO"},  LaneRow{1.6f, "...B......"},  LaneRow{3.4f, "O...oo...O"},
    LaneRow{5.0f, ".B......B."},  LaneRow{7.0f, "..O....O.."},  LaneRow{8.6f, "....B....."},
};
constexpr std::array kLitWall{
    LaneRow{0.0f, "####...###"},  LaneRow{1.4f, "..B....B.."},  LaneRow{4.2f, "##....####"},
    LaneRow{5.6f, "......B..."},  LaneRow{8.0f, "#####...##"},  LaneRow{9.4f, ".B......B."},
};
constexpr std::array kLitCloth{
    LaneRow{0.0f, "###====###"},  LaneRow{1.4f, "....B....."},  LaneRow{4.4f, "==#####==="},
    LaneRow{5.8f, ".B......B."},  LaneRow{8.6f, "#===##===#"},  LaneRow{10.0f, "..B....B.."},
};
constexpr std::array kLitShelf{
    LaneRow{0.0f, "...##===##"},  LaneRow{1.4f, "......B..."},  LaneRow{4.6f, "##===##..."},
    LaneRow{6.0f, "...B....B."},  LaneRow{9.2f, "..##===###"},  LaneRow{10.6f, ".....B...."},
};
constexpr std::array kLitRun{  // room to go after a messenger
    LaneRow{0.0f, "o........o"},  LaneRow{2.5f, "..B......."},  LaneRow{5.0f, ".......B.."},
    LaneRow{7.5f, "s...o....s"},  LaneRow{9.5f, "....B....."},
};
constexpr std::array kLitSwing{
    LaneRow{0.0f, "###....###", 70.0f},  LaneRow{1.6f, "....B.....", 80.0f}, LaneRow{5.0f, "##....####", -70.0f},
    LaneRow{6.6f, ".B.....B.."},         LaneRow{9.8f, "###....###", 90.0f},
};
constexpr std::array kLitTurnstile{
    LaneRow{0.0f, "#===#===##", 60.0f},  LaneRow{1.6f, "...B..B..."},         LaneRow{4.6f, "##===#...#", -60.0f},
    LaneRow{6.2f, ".B......B."},         LaneRow{8.4f, "s..o...s.."},         LaneRow{10.2f, "....B.....", 90.0f},
};
constexpr std::array kLitMast{  // the lane ends with these lamps at the top of the screen
    LaneRow{0.0f, "..B....B.."},  LaneRow{2.5f, "s....s...."},  LaneRow{4.5f, "....B....."},
    LaneRow{7.0f, "o........o"},  LaneRow{10.308f, ".L..LL..L."}, LaneRow{10.608f, "...L..L..."},
};
constexpr LaneSection kStretchLit{12.0f, kLitStretch};
constexpr LaneSection kPairsLit{12.5f, kLitPairs};
constexpr LaneSection kCoverLit{11.0f, kLitCover};
constexpr LaneSection kSinglesLit{12.0f, kLitSingles};
constexpr LaneSection kNeedleLit{10.8f, kLitNeedle};
constexpr LaneSection kWallLit{12.0f, kLitWall};
constexpr LaneSection kClothLit{12.5f, kLitCloth};
constexpr LaneSection kShelfLit{12.5f, kLitShelf};
constexpr LaneSection kRunLit{11.5f, kLitRun};
constexpr LaneSection kSwingLit{12.5f, kLitSwing};
constexpr LaneSection kTurnstileLit{12.5f, kLitTurnstile};
constexpr LaneSection kMastLit{12.0f, kLitMast};

constexpr std::array kCountFirst{
    LaneLeg{&kStretchLit},    LaneLeg{&kSinglesLit},     LaneLeg{&kCoverLit},      LaneLeg{&kPairsLit},
    LaneLeg{&kStretchLit, true}, LaneLeg{&kCoverLit, true}, LaneLeg{&kSinglesLit, true}, LaneLeg{&kNeedleLit},
    LaneLeg{&kPairsLit, true}, LaneLeg{&kStretchLit},    LaneLeg{&kCoverLit},      LaneLeg{&kSinglesLit},
};
constexpr std::array kCountSecond{
    LaneLeg{&kWallLit},       LaneLeg{&kRunLit},         LaneLeg{&kRunLit, true},  LaneLeg{&kClothLit},
    LaneLeg{&kShelfLit},      LaneLeg{&kRunLit, true},   LaneLeg{&kSinglesLit},    LaneLeg{&kWallLit, true},
    LaneLeg{&kClothLit, true}, LaneLeg{&kRunLit},        LaneLeg{&kStretchLit},    LaneLeg{&kShelfLit, true},
};
constexpr std::array kCountThird{
    LaneLeg{&kSwingLit},      LaneLeg{&kCoverLit, true}, LaneLeg{&kTurnstileLit},  LaneLeg{&kRunLit},
    LaneLeg{&kPairsLit},      LaneLeg{&kSwingLit, true}, LaneLeg{&kTurnstileLit, true}, LaneLeg{&kRunLit, true},
    LaneLeg{&kWallLit},       LaneLeg{&kSwingLit},       LaneLeg{&kStretchLit, true}, LaneLeg{&kMastLit},
};
constexpr std::array kCountLane{LanePlan{kCountFirst}, LanePlan{kCountSecond}, LanePlan{kCountThird}};
constexpr std::array kCountHeats{
    HeatPlan{.pace = 1.10f},
    HeatPlan{.runners = 3, .first_runner = 13.0f, .gap = 42.0f, .pace = 1.14f},
    HeatPlan{.runners = 2, .first_runner = 37.0f, .gap = 49.0f, .pace = 1.18f},
};

// All of it is after the ship, and none of it after Tanaka: the beacons have only reported one of the two.
constexpr std::array kCount1{
    after(2.0f, DroneVee, 300.0f),     after(5.0f, DartPair, 180.0f),    after(5.0f, DroneColumn, 420.0f),
    after(5.0f, FighterPair, 300.0f),  after(5.0f, DroneCross, 300.0f),
};
constexpr std::array kCount2{
    after(0.5f, DartSweep, 300.0f),    after(5.0f, DroneSwarm, 300.0f),  after(5.0f, FighterPair, 420.0f),
    after(5.0f, DroneColumn, 180.0f),
};
constexpr std::array kCount3{
    after(0.5f, FighterTrio, 300.0f),  after(6.0f, DartPair, 420.0f),    after(4.0f, SplitterDrop, 300.0f),
    after(5.0f, DroneVee, 300.0f),
};
constexpr std::array kCount4{
    after(0.5f, DroneCross, 300.0f),   after(5.0f, FighterFlank, 300.0f), after(5.0f, DartPair, 300.0f),
    after(5.0f, DroneSwarm, 300.0f),
};
constexpr std::array kCount5{
    after(1.0f, DartAmbush, 300.0f),   after(5.0f, DroneVee, 300.0f),    after(5.0f, FighterPair, 180.0f),
    after(5.0f, DartSweep, 300.0f),
};
constexpr std::array kCount6{
    after(0.5f, SplitterDrop, 420.0f), after(5.0f, DroneColumn, 180.0f), after(5.0f, FighterTrio, 300.0f),
    after(6.0f, DartAmbush, 300.0f),
};
constexpr std::array kCount7{
    after(0.5f, DroneSwarm, 300.0f),   after(5.0f, FighterFlank, 300.0f), after(5.0f, DartPair, 180.0f),
    after(5.0f, DroneCross, 300.0f),
};
constexpr std::array kCount8{
    after(0.5f, TankEscort, 300.0f),   after(6.0f, DartSweep, 300.0f),   after(5.0f, FighterPair, 420.0f),
    after(5.0f, DroneVee, 300.0f),
};
constexpr std::array kCount9{
    after(1.0f, FighterPair, 300.0f),  after(5.0f, DartAmbush, 300.0f),  after(4.0f, DroneCross, 300.0f),
    after(5.0f, SplitterDrop, 300.0f),
};
constexpr std::array kCount10{
    after(0.5f, DartPair, 180.0f),     with(DartPair, 420.0f),           after(4.0f, FighterTrio, 300.0f),
    after(6.0f, DroneSwarm, 300.0f),   after(5.0f, DartAmbush, 300.0f),
};
constexpr std::array kCount11{
    after(0.5f, FighterFlank, 300.0f), after(5.0f, DroneColumn, 300.0f), after(4.0f, DartSweep, 300.0f),
    after(5.0f, SplitterDrop, 180.0f), with(SplitterDrop, 420.0f),
};
constexpr std::array kCount12{
    after(0.5f, DroneCross, 300.0f),   after(4.0f, FighterPair, 300.0f), after(5.0f, DartSweep, 300.0f),
    after(5.0f, DroneSwarm, 300.0f),
};
constexpr std::array kCount{
    MissionWave{3, kCount1}, MissionWave{3, kCount2},  MissionWave{4, kCount3},  MissionWave{4, kCount4},
    MissionWave{4, kCount5}, MissionWave{5, kCount6},  MissionWave{5, kCount7},  MissionWave{6, kCount8},
    MissionWave{5, kCount9}, MissionWave{6, kCount10}, MissionWave{6, kCount11}, MissionWave{6, kCount12},
};
constexpr std::array kCountActs{
    MissionAct{1, "THE FIRST HEAT", "SHOOT OUT THE BEACONS BEFORE TANAKA DOES"},
    MissionAct{5, "THE SECOND HEAT", "CATCH KANE'S MESSENGERS. THEY COUNT THREE"},
    MissionAct{9, "THE LAST HEAT", "PUT OUT THE MAST AT THE END OF THE LANE"},
};
constexpr std::array kCountSquad{WingPlan{Wing::Tanaka, 1, 12}};

// ---------------------------------------------------------------- The Ninth Seat

// The yard: dead ships, and among them machines that are only asleep.
constexpr std::array kYardOpen{
    LaneRow{0.0f, "O.......s."},  LaneRow{2.5f, "...s....O."},  LaneRow{5.0f, ".O...s...."},
    LaneRow{7.5f, ".......o.."},  LaneRow{9.5f, "s..O.....o"},
};
constexpr std::array kYardFirst{  // the first ones are off to the sides
    LaneRow{0.0f, "O........o"},  LaneRow{2.0f, "z...s....."},  LaneRow{4.5f, "..o......z"},
    LaneRow{7.0f, "O......O.."},  LaneRow{9.0f, "z........z"},
};
constexpr std::array kYardRows{  // in rows, with a way between them to shine down
    LaneRow{0.0f, "z.O....O.z"},  LaneRow{2.0f, "z........z"},  LaneRow{4.0f, "zO......Oz"},
    LaneRow{6.5f, "..o..o...."},  LaneRow{9.0f, ".z......z."},
};
constexpr std::array kYardBend{  // the way through goes from one side to the other
    LaneRow{0.0f, "zz....O..."},  LaneRow{2.4f, ".O....zz.."},  LaneRow{4.8f, "z...O....o"},
    LaneRow{7.0f, "O......z.z"},  LaneRow{9.4f, "..z.o....."},
};
constexpr std::array kYardGap{  // hulls that lie across it
    LaneRow{0.0f, "OO....OOO."},  LaneRow{2.8f, "z........z"},  LaneRow{5.2f, ".OOO....OO"},
    LaneRow{8.0f, "z..o.....z"},  LaneRow{10.2f, "OO.....OO."},
};
constexpr std::array kYardMiddle{  // one asleep in the middle of the way
    LaneRow{0.0f, "o........O"},  LaneRow{2.4f, "....z....."},  LaneRow{5.0f, "O......s.."},
    LaneRow{7.0f, ".s...z...."},  LaneRow{9.4f, "O.......oO"},
};
constexpr std::array kYardWatch{
    LaneRow{0.0f, "W....s...."},  LaneRow{3.0f, "..O......z"},  LaneRow{6.0f, "z.....O..W"},
    LaneRow{9.0f, "..z...s..O"},
};
constexpr std::array kYardWall{  // Kane's end of it has walls
    LaneRow{0.0f, "####...###"},  LaneRow{2.5f, "z........."},  LaneRow{4.5f, "##....####"},
    LaneRow{7.0f, "W.......z."},  LaneRow{9.8f, "###...####"},
};
constexpr std::array kYardPair{  // two lights that turn towards each other
    LaneRow{0.0f, "...o......"},  LaneRow{2.5f, "W........W"},  LaneRow{5.0f, "..z..O...z"},
    LaneRow{8.0f, "O...s....."},
};
constexpr std::array kYardBerth{  // where it stops
    LaneRow{0.0f, "O........O"},  LaneRow{2.0f, "OO......OO"},  LaneRow{4.0f, "O........O"},
};
constexpr LaneSection kOpenYard{11.5f, kYardOpen};
constexpr LaneSection kFirstYard{11.5f, kYardFirst};
constexpr LaneSection kRowsYard{11.5f, kYardRows};
constexpr LaneSection kBendYard{11.5f, kYardBend};
constexpr LaneSection kGapYard{12.5f, kYardGap};
constexpr LaneSection kMiddleYard{11.5f, kYardMiddle};
constexpr LaneSection kWatchYard{11.5f, kYardWatch};
constexpr LaneSection kWallYard{12.5f, kYardWall};
constexpr LaneSection kPairYard{11.0f, kYardPair};
constexpr LaneSection kBerthYard{8.0f, kYardBerth};

constexpr std::array kSeatFirst{
    LaneLeg{&kOpenYard},        LaneLeg{&kFirstYard},      LaneLeg{&kRowsYard},        LaneLeg{&kOpenYard, true},
    LaneLeg{&kBendYard},        LaneLeg{&kFirstYard, true}, LaneLeg{&kGapYard},        LaneLeg{&kRowsYard, true},
    LaneLeg{&kBendYard, true},  LaneLeg{&kMiddleYard},     LaneLeg{&kGapYard, true},
    LaneLeg{&kOpenYard},
};
constexpr std::array kSeatSecond{
    LaneLeg{&kOpenYard, true},  LaneLeg{&kMiddleYard, true}, LaneLeg{&kFirstYard},     LaneLeg{&kGapYard, true},
    LaneLeg{&kRowsYard},        LaneLeg{&kBendYard},       LaneLeg{&kOpenYard},        LaneLeg{&kMiddleYard},
    LaneLeg{&kGapYard},         LaneLeg{&kBendYard, true}, LaneLeg{&kFirstYard, true},
    LaneLeg{&kOpenYard, true},
};
constexpr std::array kSeatThird{
    LaneLeg{&kOpenYard},        LaneLeg{&kWatchYard},      LaneLeg{&kWallYard},        LaneLeg{&kBendYard},
    LaneLeg{&kPairYard},        LaneLeg{&kMiddleYard},     LaneLeg{&kWatchYard, true}, LaneLeg{&kRowsYard, true},
    LaneLeg{&kWallYard, true},  LaneLeg{&kGapYard},        LaneLeg{&kPairYard, true},
    LaneLeg{&kBerthYard},
};
constexpr std::array kSeatLane{LanePlan{kSeatFirst}, LanePlan{kSeatSecond}, LanePlan{kSeatThird}};
constexpr std::array kSeatChases{
    ChasePlan{.pace = 1.08f},
    ChasePlan{.pace = 1.10f, .blackouts = 4, .first_blackout = 14.0f, .gap = 29.0f, .dark = 4.5f},
    ChasePlan{.pace = 1.12f, .blackouts = 3, .first_blackout = 38.0f, .gap = 34.0f, .dark = 4.0f},
};

// A few of Kane's patrols, no more: shooting at them wakes up the rest.
constexpr std::array kSeat1{after(7.0f, DroneColumn, 180.0f), after(12.0f, DroneColumn, 420.0f)};
constexpr std::array kSeat2{after(4.0f, FighterPair, 300.0f), after(12.0f, DroneColumn, 420.0f)};
constexpr std::array kSeat3{after(4.0f, DroneVee, 300.0f), after(12.0f, DartPair, 180.0f)};
constexpr std::array kSeat4{after(4.0f, FighterPair, 420.0f), after(12.0f, DroneCross, 300.0f)};
constexpr std::array kSeat5{after(7.0f, DroneVee, 220.0f), after(11.0f, FighterPair, 300.0f)};
constexpr std::array kSeat6{after(4.0f, DartPair, 420.0f), after(11.0f, FighterTrio, 300.0f)};
constexpr std::array kSeat7{after(4.0f, DroneCross, 300.0f), after(11.0f, FighterPair, 180.0f)};
constexpr std::array kSeat8{after(4.0f, FighterFlank, 300.0f), after(11.0f, DroneVee, 380.0f)};
constexpr std::array kSeat9{after(7.0f, FighterPair, 300.0f), after(10.0f, DroneCross, 300.0f)};
constexpr std::array kSeat10{after(4.0f, FighterTrio, 300.0f), after(11.0f, DroneSwarm, 300.0f)};
constexpr std::array kSeat11{after(4.0f, TankEscort, 300.0f), after(12.0f, DartPair, 300.0f)};
constexpr std::array kSeat12{after(4.0f, FighterFlank, 300.0f), after(11.0f, DroneCross, 300.0f)};
constexpr std::array kSeat{
    MissionWave{3, kSeat1}, MissionWave{3, kSeat2},  MissionWave{4, kSeat3},  MissionWave{4, kSeat4},
    MissionWave{4, kSeat5}, MissionWave{5, kSeat6},  MissionWave{5, kSeat7},  MissionWave{5, kSeat8},
    MissionWave{5, kSeat9}, MissionWave{6, kSeat10}, MissionWave{6, kSeat11}, MissionWave{6, kSeat12},
};
constexpr std::array kSeatActs{
    MissionAct{1, "LIGHTS LOW", "FOLLOW THE SHIP. LET THE REST SLEEP"},
    MissionAct{5, "LIGHTS OUT", "FOLLOW THE GLOW WHEN ITS LIGHTS GO OUT"},
    MissionAct{9, "KANE'S END OF THE YARD", "KEEP OUT OF THE LIGHTS THAT TURN"},
};

// ---------------------------------------------------------------- Bring It Back

// First what flies into him, to learn how he swings, then the raiders with their torches, then the mines.
constexpr std::array kBring1{after(6.0f, DroneColumn, 200.0f), after(6.0f, DroneColumn, 400.0f), after(6.0f, DroneVee, 300.0f)};
constexpr std::array kBring2{after(2.0f, FighterPair, 300.0f), after(6.0f, DroneCross, 300.0f), after(7.0f, DartPair, 180.0f)};
constexpr std::array kBring3{after(2.0f, DroneSwarm, 300.0f), after(7.0f, FighterTrio, 300.0f), after(7.0f, DartPair, 420.0f)};
constexpr std::array kBring4{after(2.0f, TankEscort, 300.0f), after(8.0f, DroneWall, 300.0f), after(6.0f, FighterPair, 200.0f)};
constexpr std::array kBring5{after(6.0f, RaidPair, 120.0f), after(9.0f, DroneVee, 380.0f), after(7.0f, FighterPair, 200.0f)};
constexpr std::array kBring6{after(3.0f, RaidPair, 480.0f), after(5.0f, DroneCross, 300.0f), after(9.0f, FighterFlank, 300.0f)};
constexpr std::array kBring7{after(3.0f, FighterTrio, 300.0f), after(5.0f, RaidPair, 120.0f), after(9.0f, DartSweep, 300.0f)};
constexpr std::array kBring8{after(3.0f, RaidPair, 120.0f), after(4.0f, RaidPair, 480.0f), after(9.0f, TankEscort, 300.0f)};
constexpr std::array kBring9{after(4.0f, DroneColumn, 180.0f), after(9.0f, FighterPair, 300.0f), after(8.0f, DroneColumn, 420.0f)};
constexpr std::array kBring10{after(3.0f, RaidPair, 480.0f), after(8.0f, FighterPair, 420.0f), after(8.0f, DroneVee, 300.0f)};
constexpr std::array kBring11{after(3.0f, FighterFlank, 300.0f), after(8.0f, DroneSwarm, 300.0f), after(8.0f, DartPair, 300.0f)};
constexpr std::array kBring12{after(3.0f, RaidPair, 120.0f), after(7.0f, DartSweep, 300.0f), after(9.0f, DroneCross, 300.0f)};
constexpr std::array kBring{
    MissionWave{3, kBring1}, MissionWave{3, kBring2},  MissionWave{3, kBring3},  MissionWave{4, kBring4},
    MissionWave{4, kBring5}, MissionWave{4, kBring6},  MissionWave{4, kBring7},  MissionWave{5, kBring8},
    MissionWave{5, kBring9}, MissionWave{5, kBring10}, MissionWave{5, kBring11}, MissionWave{5, kBring12},
};
constexpr std::array kBringActs{
    MissionAct{1, "THE HOOK", "HOOK BEAR ON AND SWING HIM AT THINGS"},
    MissionAct{5, "CUTTERS", "KEEP THE RAIDERS OFF THE LINE"},
    MissionAct{9, "KANE'S CHAIN", "GO DOWN, SO THAT BEAR HITS THE MINES"},
};
constexpr std::array kBringTows{
    TowPlan{.seconds = 95.0f, .rocks = 4.2f},
    TowPlan{.seconds = 105.0f, .rocks = 7.0f},
    TowPlan{.seconds = 110.0f, .mines = 15.0f, .first_mines = 9.0f},
};

// ---------------------------------------------------------------- Blackout

// Light company, since the relay itself shoots. In the first act it comes down the sides or in low, so that not every
// shot at it ends in a gun that is under power.
constexpr std::array kDark1{after(8.0f, DroneColumn, 90.0f), after(9.0f, DroneColumn, 510.0f), after(9.0f, DartPair, 300.0f)};
constexpr std::array kDark2{after(4.0f, DroneCross, 300.0f), after(9.0f, FighterPair, 300.0f), after(10.0f, DroneVee, 300.0f)};
constexpr std::array kDark3{after(4.0f, DartSweep, 300.0f), after(9.0f, DroneSwarm, 300.0f), after(9.0f, FighterPair, 420.0f)};
constexpr std::array kDark4{after(4.0f, DroneColumn, 180.0f), after(8.0f, DartPair, 420.0f), after(9.0f, TankEscort, 300.0f)};
constexpr std::array kDark5{after(9.0f, DroneColumn, 75.0f), after(9.0f, DroneColumn, 525.0f), after(9.0f, DartPair, 300.0f)};
constexpr std::array kDark6{after(5.0f, DroneCross, 300.0f), after(9.0f, DartSweep, 300.0f), after(9.0f, DroneColumn, 525.0f)};
constexpr std::array kDark7{after(5.0f, DartPair, 180.0f), after(8.0f, DroneSwarm, 300.0f), after(9.0f, DartPair, 420.0f)};
constexpr std::array kDark8{after(5.0f, DroneColumn, 75.0f), after(8.0f, DroneCross, 300.0f), after(9.0f, DartSweep, 300.0f)};
constexpr std::array kDark9{after(7.0f, FighterPair, 300.0f), after(11.0f, DroneSwarm, 300.0f), after(11.0f, DartPair, 180.0f)};
constexpr std::array kDark10{after(4.0f, DroneVee, 300.0f), after(11.0f, FighterPair, 300.0f), after(11.0f, DartSweep, 300.0f)};
constexpr std::array kDark11{after(4.0f, FighterFlank, 300.0f), after(11.0f, DroneCross, 300.0f), after(11.0f, DartPair, 420.0f)};
constexpr std::array kDark12{after(4.0f, DartAmbush, 300.0f), after(11.0f, FighterPair, 180.0f), after(11.0f, DroneSwarm, 300.0f)};
constexpr std::array kDark{
    MissionWave{4, kDark1}, MissionWave{4, kDark2},  MissionWave{4, kDark3},  MissionWave{4, kDark4},
    MissionWave{4, kDark5}, MissionWave{4, kDark6},  MissionWave{4, kDark7},  MissionWave{5, kDark8},
    MissionWave{5, kDark9}, MissionWave{5, kDark10}, MissionWave{5, kDark11}, MissionWave{5, kDark12},
};
constexpr std::array kDarkActs{
    MissionAct{1, "THE FUSES", "BREAK A FUSE, THEN THE GUNS IT FED"},
    MissionAct{5, "THE RING", "SHOOT THE CORE THROUGH THE GAPS"},
    MissionAct{9, "THE CORE", "BREAK THREE LOCKS, ONE AFTER ANOTHER"},
};
constexpr std::array kDarkRelays{RelayPlan{RelayStage::Fuses}, RelayPlan{RelayStage::Ring}, RelayPlan{RelayStage::Core}};

// ---------------------------------------------------------------- Straight Through

// Raiders for the freighters all the way, and something from the front to look after as well.
constexpr std::array kThrough1{after(5.0f, DroneColumn, 200.0f), after(6.0f, RaidPair, 120.0f), after(8.0f, DroneVee, 300.0f)};
constexpr std::array kThrough2{after(3.0f, FighterPair, 300.0f), after(7.0f, RaidPair, 480.0f), after(8.0f, DroneCross, 300.0f)};
constexpr std::array kThrough3{after(3.0f, RaidPair, 120.0f), after(6.0f, DartPair, 300.0f), after(7.0f, FighterPair, 420.0f)};
constexpr std::array kThrough4{after(3.0f, RaidPair, 480.0f), after(3.0f, RaidPair, 120.0f), after(9.0f, TankEscort, 300.0f)};
constexpr std::array kThrough5{after(8.0f, DroneColumn, 120.0f), after(10.0f, RaidPair, 480.0f), after(9.0f, DartPair, 300.0f)};
constexpr std::array kThrough6{after(4.0f, RaidPair, 120.0f), after(9.0f, DroneVee, 300.0f), after(9.0f, FighterPair, 180.0f)};
constexpr std::array kThrough7{after(4.0f, DroneCross, 300.0f), after(8.0f, RaidPair, 480.0f), after(9.0f, DartSweep, 300.0f)};
constexpr std::array kThrough8{after(4.0f, RaidPair, 120.0f), after(9.0f, FighterPair, 420.0f), after(9.0f, DroneSwarm, 300.0f)};
constexpr std::array kThrough9{after(5.0f, FighterPair, 300.0f), after(7.0f, RaidPair, 480.0f), after(8.0f, DroneVee, 300.0f)};
constexpr std::array kThrough10{after(3.0f, RaidPair, 120.0f), after(6.0f, DartSweep, 300.0f), after(8.0f, FighterFlank, 300.0f)};
constexpr std::array kThrough11{after(3.0f, RaidPair, 480.0f), after(6.0f, TankEscort, 300.0f), after(8.0f, DroneCross, 300.0f)};
constexpr std::array kThrough12{after(3.0f, RaidPair, 120.0f), after(4.0f, RaidPair, 480.0f), after(9.0f, FighterPair, 300.0f)};
constexpr std::array kThrough{
    MissionWave{3, kThrough1}, MissionWave{3, kThrough2},  MissionWave{4, kThrough3},  MissionWave{4, kThrough4},
    MissionWave{4, kThrough5}, MissionWave{4, kThrough6},  MissionWave{4, kThrough7},  MissionWave{4, kThrough8},
    MissionWave{5, kThrough9}, MissionWave{5, kThrough10}, MissionWave{5, kThrough11}, MissionWave{5, kThrough12},
};
constexpr std::array kThroughActs{
    MissionAct{1, "OUT OF THE GATE", "THEY ONLY MOVE WHILE YOU ARE CLOSE"},
    MissionAct{5, "THE TOLL", "GO AHEAD, BEHIND THE CURTAIN"},
    MissionAct{9, "THE LAST MILE", "STAY WITH THE ONE THAT IS HURT"},
};
constexpr std::array kThroughWay{
    ConvoyPlan{.seconds = 95.0f},
    ConvoyPlan{.seconds = 90.0f, .gates = 4, .first_gate = 5.0f, .gate_every = 22.0f},
    ConvoyPlan{.seconds = 90.0f, .lame = true},
};

// ---------------------------------------------------------------- Victory Lap

constexpr std::array kLap1{
    after(0.0f, DroneWall, 300.0f),   after(2.0f, FighterPair, 180.0f), with(FighterPair, 420.0f),
    after(2.5f, DartPair, 300.0f),    rest(TankEscort, 300.0f),         after(2.5f, DroneVee, 300.0f),
    after(2.0f, DartSweep, 300.0f),
    after(2.0f, FighterFlank, 300.0f), after(2.0f, DroneSwarm, 300.0f),
};
constexpr std::array kLap2{
    after(0.0f, DartSweep, 300.0f),    after(2.0f, DroneColumn, 120.0f), with(DroneColumn, 480.0f),
    after(2.0f, SplitterDrop, 300.0f), rest(FighterTrio, 300.0f),        after(2.5f, DroneWall, 300.0f),
    after(2.0f, DartPair, 180.0f),     with(DartPair, 420.0f),
    after(2.0f, DartAmbush, 300.0f), after(2.0f, DroneCross, 300.0f), after(2.0f, FighterPair, 300.0f),
};
constexpr std::array kLap3{
    after(0.0f, TankPair, 300.0f),    after(2.5f, FighterPair, 300.0f), after(2.0f, DroneVee, 220.0f),
    rest(TankEscort, 180.0f),         after(2.0f, SplitterDrop, 420.0f), after(2.5f, FighterTrio, 300.0f),
    after(2.0f, DroneWall, 300.0f),
    after(2.0f, DroneSwarm, 300.0f), after(2.0f, DartAmbush, 300.0f),
};
constexpr std::array kLap4{
    after(0.0f, SowerRun, 300.0f), after(2.0f, DartPair, 300.0f), after(2.0f, DroneColumn, 160.0f),
    with(DroneColumn, 440.0f), rest(SplitterDrop, 180.0f), with(SplitterDrop, 420.0f),
    after(2.5f, FighterPair, 300.0f), after(2.0f, DartSweep, 300.0f),
    after(2.0f, FighterFlank, 300.0f), after(2.0f, StrikeGroup, 300.0f),
};
constexpr std::array kLap5{
    after(0.0f, FighterPair, 160.0f), with(FighterPair, 440.0f), after(2.25f, DroneWall, 300.0f),
    after(2.0f, TankEscort, 300.0f), rest(DartSweep, 300.0f), after(2.0f, TankPair, 300.0f),
    after(2.5f, DroneVee, 200.0f), with(DartPair, 480.0f), after(2.0f, DroneWall, 300.0f),
    after(2.0f, WardenScreen, 300.0f), after(2.0f, LancerPair, 300.0f), after(2.0f, DroneSwarm, 300.0f),
};
constexpr std::array kLap6{
    after(0.0f, DroneCross, 300.0f), after(2.0f, FighterTrio, 300.0f), after(2.5f, SplitterDrop, 300.0f),
    after(2.0f, DartSweep, 300.0f), rest(StrikeGroup, 300.0f), after(3.0f, SowerRun, 300.0f),
    after(2.0f, FighterFlank, 300.0f), after(2.5f, DroneWall, 300.0f), after(2.0f, DartAmbush, 300.0f),
};
constexpr std::array kLap{
    MissionWave{5, kLap1}, MissionWave{6, kLap2}, MissionWave{7, kLap3}, MissionWave{6, kLap4},
    MissionWave{7, kLap6}, MissionWave{8, kLap5}, MissionWave{5, {}, true},
};
constexpr std::array kLapActs{
    MissionAct{1, "THE OPENING ACT", "KANE'S RAIDERS, IN FRONT OF A CROWD"},
    MissionAct{4, "THE LIGHTS", "SHOOT OUT HIS SIX SHOW LIGHTS"},
    MissionAct{7, "THE STAR", "BEAT THE VICTORY"},
};
constexpr std::array kLapTasks{
    ActTask{},
    ActTask{.lights = 6},
    ActTask{},
};
constexpr std::array kLapSquad{
    WingPlan{Wing::Tanaka, 1, 6}, WingPlan{Wing::Bear, 1, 3}, WingPlan{Wing::Hale, 4, 6},
};

// ---------------------------------------------------------------- Hale's Hour

constexpr QuietThing hulk(float at, float x, float size) { return {.at = at, .kind = QuietThing::Kind::Hulk, .x = x, .size = size}; }
constexpr QuietThing post(float at, float x, float angle, float swing) { return {.at = at, .kind = QuietThing::Kind::Post, .x = x, .angle = angle, .swing = swing}; }
constexpr QuietThing across(float at, float x, float y) { return {.at = at, .kind = QuietThing::Kind::Across, .x = x, .y = y}; }
constexpr QuietThing down(float at, float x, float y) { return {.at = at, .kind = QuietThing::Kind::Down, .x = x, .y = y}; }
constexpr QuietThing wall(float at, bool up) { return {.at = at, .kind = QuietThing::Kind::Wall, .y = up ? 1.0f : 0.0f}; }

// Lights that only swing, and time in between.
constexpr std::array kHourOut{
    hulk(2.0f, 130.0f, 44.0f), hulk(5.0f, 470.0f, 28.0f), post(7.0f, 60.0f, 130.0f, 35.0f), hulk(14.0f, 330.0f, 44.0f),
    post(17.0f, 540.0f, 230.0f, 35.0f), hulk(25.0f, 120.0f, 28.0f), post(27.0f, 300.0f, 180.0f, 45.0f),
    hulk(35.0f, 440.0f, 44.0f), hulk(38.0f, 210.0f, 16.0f), post(41.0f, 60.0f, 110.0f, 30.0f), post(44.0f, 540.0f, 250.0f, 30.0f),
    hulk(53.0f, 300.0f, 44.0f), post(57.0f, 150.0f, 180.0f, 40.0f), hulk(62.0f, 480.0f, 28.0f),
    post(66.0f, 450.0f, 180.0f, 40.0f), hulk(72.0f, 200.0f, 44.0f),
};
// Machines that turn round and come back, and wrecks to have between them and the ship.
constexpr std::array kHourPatrol{
    hulk(1.0f, 150.0f, 44.0f), across(3.0f, 0.0f, 380.0f), hulk(8.0f, 420.0f, 44.0f), down(14.0f, 300.0f, 560.0f),
    hulk(18.0f, 120.0f, 28.0f), hulk(20.0f, 500.0f, 44.0f), across(26.0f, 600.0f, 450.0f), hulk(31.0f, 280.0f, 44.0f),
    post(34.0f, 60.0f, 120.0f, 30.0f), across(40.0f, 0.0f, 330.0f), hulk(43.0f, 460.0f, 44.0f), across(46.0f, 600.0f, 560.0f),
    hulk(52.0f, 150.0f, 44.0f), down(56.0f, 160.0f, 600.0f), down(60.0f, 440.0f, 500.0f), hulk(64.0f, 330.0f, 28.0f),
    across(70.0f, 0.0f, 480.0f), hulk(73.0f, 480.0f, 44.0f), post(78.0f, 540.0f, 240.0f, 30.0f), hulk(82.0f, 200.0f, 44.0f),
};
// Hardly a wreck, and walls of light that there is no way round.
constexpr std::array kHourLate{
    wall(3.0f, false), post(11.0f, 60.0f, 115.0f, 35.0f), post(14.0f, 540.0f, 245.0f, 35.0f), wall(22.0f, true),
    wall(29.0f, false), across(34.0f, 0.0f, 420.0f), hulk(37.0f, 420.0f, 28.0f), across(41.0f, 600.0f, 560.0f),
    wall(49.0f, false), wall(52.0f, true), post(57.0f, 300.0f, 180.0f, 60.0f), post(61.0f, 120.0f, 160.0f, 40.0f),
    post(63.0f, 480.0f, 200.0f, 40.0f), wall(71.0f, true), wall(77.0f, false),
};
constexpr std::array kHourPlaces{
    QuietPlan{.seconds = 85.0f, .things = kHourOut, .from = 20, .to = 38},
    QuietPlan{.seconds = 95.0f, .things = kHourPatrol, .from = 38, .to = 58},
    QuietPlan{.seconds = 87.0f, .things = kHourLate, .from = 58, .to = 74},
};
constexpr std::array kHour{MissionWave{1, {}}, MissionWave{1, {}}, MissionWave{1, {}}};
constexpr std::array kHourActs{
    MissionAct{1, "OUT", "LET GO, AND THEY TAKE YOU FOR A WRECK"},
    MissionAct{2, "THE PATROL", "THEY COME BACK. WRECKS STOP THEIR LIGHT"},
    MissionAct{3, "21:14", "BE COLD WHEN THE WALL OF LIGHT COMES"},
};

// ---------------------------------------------------------------- the list

// What has to be beaten before a mission opens. What a boss needs is in progress.cpp.
constexpr std::array<std::string_view, 1> kAfterTryouts{"tryouts"};
constexpr std::array<std::string_view, 1> kAfterHomeField{"home_field"};
constexpr std::array<std::string_view, 1> kAfterBring{"bring_it_back"};
constexpr std::array<std::string_view, 1> kAfterFillHerUp{"fill_her_up"};
constexpr std::array<std::string_view, 1> kAfterDelivery{"special_delivery"};
constexpr std::array<std::string_view, 1> kAfterDinner{"late_for_dinner"};
constexpr std::array<std::string_view, 1> kAfterRollCall{"roll_call"};
constexpr std::array<std::string_view, 3> kAfterFriends{"roll_call", "both_wings", "keeping_count"};

constexpr std::array kMissions{
    MissionSpec{.id = "tryouts",
                .name = "TRYOUTS",
                .kind = MissionKind::Waves,
                .briefing = "BEAT TEN WAVES OF RAIDERS AND YOU'RE IN THE NINTH. TANAKA'S MONEY IS ON WAVE SIX.",
                .chart = {56.0f, 306.0f},
                .waves = kTryouts,
                .acts = kTryoutsActs,
                .tasks = kTryoutsTasks,
                .squad = kTryoutsSquad,
                .bonus = {"SHOOT DOWN MORE THAN TANAKA", 30},
                .place = {2, 1.7f, {96.0f, 300.0f}, {0.72f, 0.88f, 1.2f}},
                .xp = 250,
                .salvage = 40},
    MissionSpec{.id = "home_field",
                .name = "HOME FIELD",
                .kind = MissionKind::Defend,
                .briefing = "WREN HAS THE PERCH'S GUNS IN PIECES ON THE FLOOR, AND KANE HAS NOTICED.",
                .chart = {56.0f, 206.0f},
                .after = kAfterTryouts,
                .waves = kHomeField,
                .acts = kHomeFieldActs,
                .bonus = {"KEEP THE PERCH ABOVE A THIRD", 30},
                .place = {4, 1.9f, {486.0f, 330.0f}, {0.62f, 0.95f, 1.12f}},
                .xp = 300,
                .salvage = 50,
                .station_hp = 360,
                .gun_seconds = 24.0f},
    MissionSpec{.id = "special_delivery",
                .name = "SPECIAL DELIVERY",
                .kind = MissionKind::Catch,
                .briefing = "DOV DROPS OUR SUPPLIES ON THE MOVE. THE RED ONES ARE FROM KANE.",
                .chart = {78.0f, 120.0f},
                .after = kAfterHomeField,
                .waves = kDelivery,
                .acts = kDeliveryActs,
                .bonus = {"BRING EVERY DRIVER THROUGH", 30},
                .place = {1, 1.8f, {520.0f, 640.0f}, {0.7f, 0.95f, 1.15f}},
                .xp = 300,
                .salvage = 0,
                .parcels_needed = 110,
                .couriers = kDeliveryCouriers},
    MissionSpec{.id = "fill_her_up",
                .name = "FILL HER UP",
                .kind = MissionKind::Hold,
                .role = MissionRole::Contract,
                .briefing = "DOV WANTS HIS FUEL RINGS FILLED. HE SAYS IT'S EASY, SO WHY IS HE PAYING?",
                .chart = {236.0f, 306.0f},
                .after = kAfterTryouts,
                .waves = kFillUp,
                .acts = kFillUpActs,
                .bonus = {"NO THIEF GETS AWAY WITH ANY FUEL", 30},
                .place = {0, 2.1f, {70.0f, 330.0f}, {1.18f, 0.86f, 0.68f}},
                .xp = 300,
                .salvage = 50,
                .rings = kFillUpRings},
    MissionSpec{.id = "late_for_dinner",
                .name = "LATE FOR DINNER",
                .kind = MissionKind::Race,
                .role = MissionRole::Contract,
                .briefing = "BE THROUGH THE LANE BEFORE THE GATE SHUTS, AND BEFORE BEAR STARTS.",
                .chart = {360.0f, 214.0f},
                .after = kAfterFillHerUp,
                .waves = kDinner,
                .acts = kDinnerActs,
                .bonus = {"BE THERE BEFORE TANAKA", 30},
                .place = {3, 1.7f, {512.0f, 300.0f}, {1.12f, 0.66f, 0.8f}},
                .xp = 350,
                .salvage = 60,
                .clock = 60.0f,
                .par = 370.0f,
                .lane = kDinnerLane},
    MissionSpec{.id = "crossfire",
                .name = "CROSSFIRE",
                .kind = MissionKind::Waves,
                .role = MissionRole::Contract,
                .briefing = "KANE HAS OPENED A DEPOT FROM THE WAR AND ARMS HIS RAIDERS THERE. BURN IT.",
                .chart = {150.0f, 66.0f},
                .after = kAfterDelivery,
                .waves = kCrossfire,
                .acts = kCrossfireActs,
                .tempo = 2.0f,
                .overdrive = {.points = 45, .surges = 12},
                .bonus = {"CHARGE YOUR GUNS FULL TWELVE TIMES", 30},
                .place = {2, 2.2f, {520.0f, 560.0f}, {0.82f, 1.05f, 0.86f}},
                .xp = 350,
                .salvage = 60},
    MissionSpec{.id = "roll_call",
                .name = "ROLL CALL",
                .kind = MissionKind::Catch,
                .role = MissionRole::Character,
                .briefing = "KANE IS SCRAPPING THE FLIGHT RECORDERS OF THE LOST SQUADRONS. CATCH THEM.",
                .chart = {288.0f, 188.0f},
                .after = kAfterDinner,
                .waves = kRoll,
                .acts = kRollActs,
                .bonus = {"LOSE NONE OF THE NINTH'S RECORDERS", 30},
                .place = {1, 2.0f, {80.0f, 640.0f}, {1.22f, 0.86f, 0.9f}},
                .xp = 350,
                .salvage = 60,
                .rolls = kRollPlans},
    MissionSpec{.id = "both_wings",
                .name = "BOTH WINGS",
                .kind = MissionKind::Defend,
                .role = MissionRole::Character,
                .briefing = "WREN IS WELDING THE WINGS ON A FIFTH SHIP. SHE WON'T COME IN FOR A RAID.",
                .chart = {130.0f, 252.0f},
                .after = kAfterHomeField,
                .waves = kWings,
                .acts = kWingsActs,
                .bonus = {"WREN STOPS NO MORE THAN 10 TIMES", 30},
                .place = {4, 1.8f, {470.0f, 250.0f}, {0.8f, 0.9f, 1.15f}},
                .xp = 350,
                .salvage = 60,
                .welds = kWingsWelds},
    MissionSpec{.id = "keeping_count",
                .name = "KEEPING COUNT",
                .kind = MissionKind::Race,
                .role = MissionRole::Character,
                .briefing = "PUT OUT KANE'S BEACONS BEFORE THEY WARN HIM. TANAKA MEANS TO PUT OUT MORE.",
                .chart = {322.0f, 288.0f},
                .after = kAfterDinner,
                .waves = kCount,
                .acts = kCountActs,
                .squad = kCountSquad,
                .bonus = {"WIN TWO HEATS OF THE THREE", 30},
                .place = {0, 1.9f, {90.0f, 260.0f}, {0.74f, 0.8f, 1.2f}},
                .xp = 350,
                .salvage = 60,
                .clock = 60.0f,
                .lane = kCountLane,
                .heats = kCountHeats},
    MissionSpec{.id = "ninth_seat",
                .name = "THE NINTH SEAT",
                .kind = MissionKind::Race,
                .role = MissionRole::Hidden,
                .briefing = "SOMEBODY LEAVES PARTS FOR WREN AT NIGHT. FOLLOW THEM. DON'T FRIGHTEN THEM.",
                .chart = {218.0f, 232.0f},
                .after = kAfterFriends,
                .waves = kSeat,
                .acts = kSeatActs,
                .bonus = {"KEEP THE SIGNAL ABOVE HALF", 30},
                .place = {2, 2.1f, {500.0f, 300.0f}, {0.62f, 0.72f, 0.95f}},
                .xp = 400,
                .salvage = 80,
                .lane = kSeatLane,
                .chases = kSeatChases},
    MissionSpec{.id = "bring_it_back",
                .name = "BRING IT BACK",
                .kind = MissionKind::Tow,
                .briefing = "KANE FAKED A DISTRESS CALL AND BEAR WENT. HE NEEDS A TOW HOME, FOR ONCE.",
                .chart = {64.0f, 46.0f},
                .after = kAfterDelivery,
                .waves = kBring,
                .acts = kBringActs,
                .bonus = {"NOBODY CUTS THE LINE", 30},
                .place = {3, 1.9f, {110.0f, 330.0f}, {0.95f, 0.80f, 0.72f}},
                .xp = 380,
                .salvage = 70,
                .tows = kBringTows},
    MissionSpec{.id = "blackout",
                .name = "BLACKOUT",
                .kind = MissionKind::Crack,
                .briefing = "A RELAY FROM THE WAR FEEDS KANE'S GUNS. TURN IT OFF, AND HE FIGHTS ALONE.",
                .chart = {222.0f, 84.0f},
                .after = kAfterBring,
                .waves = kDark,
                .acts = kDarkActs,
                .bonus = {"SET OFF NO POWER SURGE", 30},
                .place = {0, 1.0f, {300.0f, 300.0f}, {0.62f, 0.66f, 0.80f}},
                .xp = 420,
                .salvage = 70,
                .relays = kDarkRelays},
    MissionSpec{.id = "straight_through",
                .name = "STRAIGHT THROUGH",
                .kind = MissionKind::Escort,
                .role = MissionRole::Character,
                .briefing = "KANE HAS CLOSED THE LANE TO A TOWN. BEAR FLIES THEM FOOD, AND WON'T GO ROUND.",
                .chart = {180.0f, 158.0f},
                .after = kAfterBring,
                .waves = kThrough,
                .acts = kThroughActs,
                .bonus = {"ALL THREE FREIGHTERS ARRIVE", 30},
                .place = {1, 1.3f, {470.0f, 250.0f}, {0.92f, 0.86f, 0.74f}},
                .xp = 380,
                .salvage = 60,
                .convoys = kThroughWay},
    MissionSpec{.id = "hales_hour",
                .name = "HALE'S HOUR",
                .kind = MissionKind::Quiet,
                .role = MissionRole::Character,
                .briefing = "HE FLIES OUT ALONE EVERY WEEK, WITH THE RADIO OFF. FOLLOW HIM, AND STAY UNSEEN.",
                .chart = {366.0f, 124.0f},
                .after = kAfterRollCall,
                .waves = kHour,
                .acts = kHourActs,
                .bonus = {"NOTHING EVER SEES YOU", 30},
                .place = {2, 1.5f, {120.0f, 760.0f}, {0.50f, 0.60f, 0.80f}},
                .xp = 400,
                .salvage = 60,
                .quiets = kHourPlaces},
    MissionSpec{.id = "victory_lap",
                .name = "VICTORY LAP",
                .kind = MissionKind::Boss,
                .briefing = "KANE IN THE VICTORY, HIS FLAGSHIP. HE HAS INVITED PEOPLE.",
                .chart = {328.0f, 42.0f},
                .waves = kLap,
                .acts = kLapActs,
                .tasks = kLapTasks,
                .squad = kLapSquad,
                .show = true,
                .bonus = {"LEAVE NO SHOW LIGHT ON", 30},
                .place = {4, 2.4f, {300.0f, 250.0f}, {1.25f, 0.98f, 0.62f}},
                .xp = 500,
                .salvage = 80,
                .boss = BossKind::Victory},
};

}  // namespace

std::span<const MissionSpec> missions() { return kMissions; }

const MissionSpec* find_mission(std::string_view id) {
    const auto it = std::ranges::find(kMissions, id, &MissionSpec::id);
    return it == kMissions.end() ? nullptr : &*it;
}

std::string_view region_name(int region) { return region == 1 ? "VICTORY LANE" : ""; }

std::string_view mission_kind_name(MissionKind kind) {
    switch (kind) {
        case MissionKind::Waves: return "WAVES";
        case MissionKind::Defend: return "DEFEND";
        case MissionKind::Catch: return "CATCH";
        case MissionKind::Hold: return "HOLD";
        case MissionKind::Race: return "RACE";
        case MissionKind::Tow: return "TOW";
        case MissionKind::Escort: return "ESCORT";
        case MissionKind::Quiet: return "QUIET";
        case MissionKind::Crack: return "CRACK";
        case MissionKind::Boss: return "BOSS";
    }
    return "";
}

std::string_view mission_role_name(MissionRole role) {
    switch (role) {
        case MissionRole::Story: return "STORY";
        case MissionRole::Contract: return "CONTRACT";
        case MissionRole::Character: return "CHARACTER";
        case MissionRole::Hidden: return "HIDDEN";
    }
    return "";
}

std::string mission_objective(const MissionSpec& spec) {
    switch (spec.kind) {
        case MissionKind::Waves: return std::format("SURVIVE {} WAVES", spec.waves.size());
        case MissionKind::Defend:
            if (!spec.welds.empty()) {
                return "COVER WREN WHILE SHE WELDS BOTH WINGS ON";
            }
            return std::format("KEEP THE PERCH STANDING FOR {} WAVES", spec.waves.size());
        case MissionKind::Catch:
            if (!spec.rolls.empty()) {
                return "CATCH THE RECORDERS OF NINE SQUADRONS";
            }
            return std::format("CATCH {} PARCELS AND SAVE THE BIG ORDER", spec.parcels_needed);
        case MissionKind::Hold: return "STAY INSIDE EACH RING UNTIL IT FILLS";
        case MissionKind::Race:
            if (!spec.heats.empty()) {
                return "SHOOT OUT THE BEACONS BEFORE TANAKA DOES";
            }
            if (!spec.chases.empty()) {
                return "KEEP IT IN SIGHT. DON'T GO CLOSE";
            }
            return "GATES ADD TIME. FLY HIGH TO GO FASTER";
        case MissionKind::Tow: return "TOW BEAR HOME";
        case MissionKind::Escort: return "SEE THE FREIGHTERS THROUGH TO THE TOWN";
        case MissionKind::Quiet: return "FOLLOW HALE WITHOUT BEING SEEN";
        case MissionKind::Crack: return "TURN OFF KANE'S RELAY";
        case MissionKind::Boss: return std::format("BEAT {}", boss_spec(spec.boss).name);
    }
    return {};
}

std::string opening_objective(const MissionSpec& spec) {
    const bool targets = !spec.tasks.empty() && spec.tasks.front().targets > 0;
    return !spec.acts.empty() && (targets || spec.overdrive.points > 0 || !spec.tows.empty() || !spec.relays.empty() || !spec.convoys.empty() || !spec.quiets.empty()) ? std::string(spec.acts.front().objective) : mission_objective(spec);
}

int act_starting(const MissionSpec& spec, int wave) {
    const auto it = std::ranges::find(spec.acts, wave, &MissionAct::first_wave);
    return it == spec.acts.end() ? -1 : static_cast<int>(it - spec.acts.begin());
}

std::string_view mission_loss_text(MissionState::Loss loss) {
    switch (loss) {
        case MissionState::Loss::None: return "";
        case MissionState::Loss::ShipLost: return "NO SHIPS LEFT";
        case MissionState::Loss::StationLost: return "THE PERCH IS OUT OF ACTION";
        case MissionState::Loss::OutOfParcels: return "NOT ENOUGH PARCELS CAUGHT";
        case MissionState::Loss::OutOfTime: return "OUT OF TIME";
        case MissionState::Loss::OrderLost: return "THE BIG ORDER IS LOST";
        case MissionState::Loss::BearDown: return "BEAR WAS SHOT DOWN";
        case MissionState::Loss::ConvoyLost: return "THE TOWN GOT NOTHING TO EAT";
        case MissionState::Loss::HaleTurnedBack: return "HALE TURNED BACK TO GET YOU";
        case MissionState::Loss::HaleLost: return "YOU LOST HIM IN THE DARK";
        case MissionState::Loss::BearAdrift: return "BEAR DRIFTED OUT OF REACH";
        case MissionState::Loss::WrenIn: return "WREN HAD TO COME IN";
        case MissionState::Loss::AlarmRaised: return "THE ALARM GOT THROUGH TO KANE";
        case MissionState::Loss::QuarryLost: return "YOU LOST IT IN THE DARK";
        case MissionState::Loss::RecordersLost: return "TOO MANY RECORDERS LOST";
    }
    return "";
}

namespace {

float whole_lane(const MissionSpec& spec) {
    float total = 0.0f;
    for (const LanePlan& plan : spec.lane) {
        total += lane_seconds(plan);
    }
    return std::max(total, 1.0f);
}

}  // namespace

float MissionState::lane_done() const { return std::clamp((lane.behind + lane.run) / whole_lane(*spec), 0.0f, 1.0f); }

float MissionState::rival_done() const { return std::clamp(lane.time / std::max(spec->par, 1.0f), 0.0f, 1.0f); }

std::optional<Vec2> MissionState::flyby() const {
    const float t = (show_time - kFlybyStart) / kFlybySeconds;
    if (!spec->show || t <= 0.0f || t >= 1.0f) {
        return std::nullopt;
    }
    constexpr float kOut = 170.0f;  // from well outside one side to well outside the other
    return Vec2{lerp(-kOut, kFieldWidth + kOut, t), 250.0f - 26.0f * std::sin(t * std::numbers::pi_v<float>)};
}

int MissionState::parcels_to_come() const {
    int total = 0;
    for (const CourierRun& run : spec->couriers.subspan(std::min(static_cast<std::size_t>(act) + 1, spec->couriers.size()))) {
        total += run.launches * run.abreast * (Courier::kThrows - Courier::kGifts) + run.order;
    }
    return total;
}

bool MissionState::order_pending() const {
    const auto now = static_cast<std::size_t>(act);
    return std::ranges::any_of(spec->couriers.subspan(std::min(now, spec->couriers.size())),
                               [](const CourierRun& run) { return run.order > 0; }) &&
           !(hauler && hauler->gone());
}

int MissionState::parcels_left() const {
    int left = parcels_to_come();
    if (static_cast<std::size_t>(act) < spec->couriers.size()) {
        const CourierRun& run = spec->couriers[static_cast<std::size_t>(act)];
        left += run.order > 0 ? (hauler ? hauler->parcels : 0)
                              : (run.launches - launches) * run.abreast * (Courier::kThrows - Courier::kGifts);
    }
    for (const Courier& r : couriers) {
        left += Courier::kThrows - r.thrown;
        left -= r.thrown <= r.gift_at ? 1 : 0;  // one of those is its gift
    }
    left += static_cast<int>(std::ranges::count_if(parcels, [](const Parcel& t) { return !t.gift && !t.taken; }));
    return left;
}

}  // namespace shooter
