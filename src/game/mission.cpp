#include "game/mission.hpp"

#include <algorithm>
#include <array>
#include <format>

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

constexpr std::array kTryouts1{
    after(0.0f, DroneColumn, 300.0f), after(2.5f, DroneColumn, 150.0f), after(2.0f, DroneColumn, 450.0f),
    rest(DroneVee, 300.0f),           after(2.25f, DroneColumn, 220.0f), after(1.5f, DroneColumn, 380.0f),
    after(2.5f, DroneVee, 300.0f),
};
constexpr std::array kTryouts2{
    after(0.0f, DartPair, 180.0f),    after(1.5f, DartPair, 420.0f), after(1.5f, DroneColumn, 300.0f),
    after(2.0f, DartPair, 300.0f),    rest(DartSweep, 300.0f),       after(2.25f, DroneVee, 220.0f),
    after(1.5f, DartPair, 480.0f),
    after(2.5f, DroneCross, 300.0f), after(3.0f, DroneSwarm, 300.0f),
};
constexpr std::array kTryouts3{
    after(0.0f, FighterPair, 300.0f), after(2.5f, DroneColumn, 130.0f), with(DroneColumn, 470.0f),
    after(2.5f, DartPair, 300.0f),    rest(FighterPair, 180.0f),        after(1.5f, DroneVee, 400.0f),
    after(2.0f, DartSweep, 300.0f),
    after(2.0f, DroneCross, 300.0f), after(3.0f, FighterPair, 420.0f),
};
constexpr std::array kTryouts4{
    after(0.0f, DroneWall, 300.0f),   after(2.0f, DroneWall, 260.0f), after(2.0f, DroneWall, 340.0f),
    after(2.0f, FighterPair, 300.0f), rest(TankEscort, 300.0f),       after(2.5f, DartPair, 120.0f),
    with(DartPair, 480.0f),
    after(2.0f, DroneSwarm, 300.0f), after(2.5f, DartAmbush, 300.0f),
};
constexpr std::array kTryouts5{
    after(0.0f, SplitterDrop, 300.0f), after(2.25f, DroneColumn, 120.0f), with(DroneColumn, 480.0f),
    after(2.0f, FighterPair, 220.0f),  after(2.0f, DartSweep, 300.0f),   rest(TankEscort, 200.0f),
    after(2.0f, DroneVee, 400.0f),     after(2.0f, FighterPair, 400.0f),
    after(2.0f, FighterFlank, 300.0f), after(2.0f, DroneSwarm, 300.0f),
};
constexpr std::array kTryouts6{
    after(0.0f, DroneWall, 300.0f),   after(1.5f, FighterPair, 160.0f), with(FighterPair, 440.0f),
    after(2.5f, DartSweep, 300.0f),   after(2.0f, DroneVee, 300.0f),    rest(TankPair, 300.0f),
    after(2.5f, DroneColumn, 100.0f), with(DroneColumn, 500.0f),        after(2.0f, FighterTrio, 300.0f),
    after(2.0f, DartAmbush, 300.0f), after(2.0f, DroneSwarm, 300.0f),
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
constexpr std::array kTryouts10{
    after(0.0f, FighterTrio, 300.0f), after(2.0f, DroneWall, 300.0f), after(2.0f, DroneWall, 300.0f),
    after(2.0f, SplitterDrop, 300.0f), rest(TankPair, 300.0f), after(2.0f, DartSweep, 300.0f),
    after(2.0f, FighterPair, 140.0f), with(FighterPair, 460.0f), after(2.5f, DroneColumn, 200.0f),
    with(DroneColumn, 400.0f), after(2.0f, DroneVee, 300.0f),
    after(2.0f, FighterFlank, 300.0f), after(2.0f, StrikeGroup, 300.0f), after(3.0f, LancerPair, 300.0f),
};
constexpr std::array kTryouts{
    MissionWave{1, kTryouts1}, MissionWave{2, kTryouts2}, MissionWave{3, kTryouts3}, MissionWave{4, kTryouts4},
    MissionWave{4, kTryouts5}, MissionWave{5, kTryouts6}, MissionWave{5, kTryouts7}, MissionWave{6, kTryouts8},
    MissionWave{7, kTryouts9}, MissionWave{8, kTryouts10},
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

// No breathers: the clock doesn't stop for them.
constexpr std::array kDinner1{
    after(0.0f, DroneColumn, 180.0f), with(DroneColumn, 420.0f),   after(1.5f, DroneVee, 300.0f),
    after(1.5f, DartPair, 160.0f),    with(DartPair, 440.0f),      after(1.5f, DroneWall, 300.0f),
};
constexpr std::array kDinner2{
    after(0.0f, FighterPair, 180.0f), with(FighterPair, 420.0f),   after(1.5f, DroneVee, 300.0f),
    after(1.5f, DartSweep, 300.0f),   after(1.5f, DroneWall, 300.0f), after(1.5f, DroneColumn, 300.0f),
};
constexpr std::array kDinner3{
    after(0.0f, TankEscort, 300.0f),  after(2.0f, DartPair, 120.0f),  with(DartPair, 480.0f),
    after(1.5f, DroneWall, 300.0f),   after(1.5f, FighterPair, 300.0f), after(1.5f, DroneCross, 300.0f),
};
constexpr std::array kDinner4{
    after(0.0f, SplitterDrop, 160.0f), with(SplitterDrop, 440.0f),    after(2.0f, DartSweep, 300.0f),
    after(1.5f, FighterTrio, 300.0f),  after(2.0f, DroneWall, 300.0f), after(1.5f, DroneSwarm, 300.0f),
};
constexpr std::array kDinner5{
    after(0.0f, TankPair, 300.0f),    after(2.0f, DroneColumn, 120.0f), with(DroneColumn, 480.0f),
    after(1.5f, FighterPair, 180.0f), with(FighterPair, 420.0f),        after(2.0f, DartSweep, 300.0f),
    after(1.5f, FighterFlank, 300.0f),    after(1.5f, DroneWall, 300.0f),
};
constexpr std::array kDinner6{
    after(0.0f, DartSweep, 300.0f), after(1.25f, DartSweep, 300.0f), after(2.0f, FighterPair, 180.0f),
    with(FighterPair, 420.0f), after(2.0f, DroneVee, 300.0f), after(1.5f, SplitterDrop, 300.0f),
    after(1.5f, DartAmbush, 300.0f),
};
constexpr std::array kDinner7{
    after(0.0f, TankEscort, 160.0f), with(TankEscort, 440.0f), after(2.5f, DartPair, 300.0f),
    after(1.5f, DroneWall, 300.0f), after(1.5f, FighterTrio, 300.0f), after(2.0f, DartAmbush, 300.0f),
    after(1.5f, StrikeGroup, 300.0f),
};
constexpr std::array kDinner8{
    after(0.0f, FighterTrio, 300.0f), after(1.5f, DroneWall, 300.0f), after(1.5f, SplitterDrop, 160.0f),
    with(SplitterDrop, 440.0f), after(2.5f, TankPair, 300.0f), after(2.0f, DartSweep, 300.0f),
    after(1.5f, DroneColumn, 120.0f), with(DroneColumn, 480.0f), after(1.5f, FighterPair, 300.0f),
    after(1.5f, DroneWall, 300.0f),
};
constexpr std::array kDinner{
    MissionWave{2, kDinner1}, MissionWave{3, kDinner2}, MissionWave{4, kDinner3}, MissionWave{5, kDinner4},
    MissionWave{5, kDinner5}, MissionWave{6, kDinner6}, MissionWave{7, kDinner7}, MissionWave{8, kDinner8},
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
constexpr std::array kLap{
    MissionWave{4, kLap1}, MissionWave{5, kLap2}, MissionWave{6, kLap3}, MissionWave{6, kLap4},
    MissionWave{7, kLap5}, MissionWave{5, {}, true},
};

// ---------------------------------------------------------------- the list

// What has to be beaten before a mission opens. What a boss needs is in progress.cpp.
constexpr std::array<std::string_view, 1> kAfterTryouts{"tryouts"};
constexpr std::array<std::string_view, 1> kAfterHomeField{"home_field"};
constexpr std::array<std::string_view, 1> kAfterFillHerUp{"fill_her_up"};

constexpr std::array kMissions{
    MissionSpec{.id = "tryouts",
                .name = "TRYOUTS",
                .kind = MissionKind::Waves,
                .briefing = "BEAT TEN WAVES OF RAIDERS AND YOU'RE IN THE NINTH. TANAKA'S MONEY IS ON WAVE SIX.",
                .chart = {86.0f, 290.0f},
                .waves = kTryouts,
                .xp = 250,
                .salvage = 40},
    MissionSpec{.id = "home_field",
                .name = "HOME FIELD",
                .kind = MissionKind::Defend,
                .briefing = "WREN HAS THE PERCH'S GUNS IN PIECES ON THE FLOOR, AND KANE HAS NOTICED.",
                .chart = {112.0f, 186.0f},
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
                .chart = {214.0f, 104.0f},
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
                .chart = {236.0f, 268.0f},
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
                .chart = {350.0f, 212.0f},
                .after = kAfterFillHerUp,
                .waves = kDinner,
                .xp = 350,
                .salvage = 60,
                .clock = 180.0f},
    MissionSpec{.id = "victory_lap",
                .name = "VICTORY LAP",
                .kind = MissionKind::Boss,
                .briefing = "KANE IN THE VICTORY, HIS FLAGSHIP. HE HAS INVITED PEOPLE.",
                .chart = {356.0f, 74.0f},
                .waves = kLap,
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
        case MissionKind::Boss: return "BOSS";
    }
    return "";
}

std::string_view mission_role_name(MissionRole role) {
    switch (role) {
        case MissionRole::Story: return "STORY";
        case MissionRole::Contract: return "CONTRACT";
    }
    return "";
}

std::string mission_objective(const MissionSpec& spec) {
    switch (spec.kind) {
        case MissionKind::Waves: return std::format("SURVIVE {} WAVES", spec.waves.size());
        case MissionKind::Defend: return std::format("KEEP THE PERCH STANDING FOR {} WAVES", spec.waves.size());
        case MissionKind::Catch: return std::format("CATCH {} PARCELS AND SAVE THE BIG ORDER", spec.parcels_needed);
        case MissionKind::Hold: return "STAY INSIDE EACH RING UNTIL IT FILLS";
        case MissionKind::Race: {
            const int seconds = static_cast<int>(spec.clock);
            return std::format("CLEAR {} WAVES IN {}:{:02}", spec.waves.size(), seconds / 60, seconds % 60);
        }
        case MissionKind::Boss: return std::format("BEAT {}", boss_spec(spec.boss).name);
    }
    return {};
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
    }
    return "";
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
