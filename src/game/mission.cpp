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

// ---------------------------------------------------------------- The Reading of the Will

constexpr std::array kWill1{
    after(0.0f, DroneColumn, 300.0f), after(4.0f, DroneColumn, 150.0f), after(3.0f, DroneColumn, 450.0f),
    rest(DroneVee, 300.0f),           after(3.5f, DroneColumn, 220.0f), after(2.0f, DroneColumn, 380.0f),
};
constexpr std::array kWill2{
    after(0.0f, DartPair, 180.0f),    after(2.5f, DartPair, 420.0f), after(2.5f, DroneColumn, 300.0f),
    after(3.0f, DartPair, 300.0f),    rest(DartSweep, 300.0f),       after(3.5f, DroneVee, 220.0f),
    after(2.5f, DartPair, 480.0f),
};
constexpr std::array kWill3{
    after(0.0f, FighterPair, 300.0f), after(4.0f, DroneColumn, 130.0f), with(DroneColumn, 470.0f),
    after(4.0f, DartPair, 300.0f),    rest(FighterPair, 180.0f),        after(2.5f, DroneVee, 400.0f),
    after(3.0f, DartSweep, 300.0f),
};
constexpr std::array kWill4{
    after(0.0f, DroneWall, 300.0f),   after(3.0f, DroneWall, 260.0f), after(3.0f, DroneWall, 340.0f),
    after(3.0f, FighterPair, 300.0f), rest(TankEscort, 300.0f),       after(4.0f, DartPair, 120.0f),
    with(DartPair, 480.0f),
};
constexpr std::array kWill5{
    after(0.0f, SplitterDrop, 300.0f), after(3.5f, DroneColumn, 120.0f), with(DroneColumn, 480.0f),
    after(3.0f, FighterPair, 220.0f),  after(3.0f, DartSweep, 300.0f),   rest(TankEscort, 200.0f),
    after(3.0f, DroneVee, 400.0f),     after(3.0f, FighterPair, 400.0f),
};
constexpr std::array kWill6{
    after(0.0f, DroneWall, 300.0f),   after(2.5f, FighterPair, 160.0f), with(FighterPair, 440.0f),
    after(4.0f, DartSweep, 300.0f),   after(3.0f, DroneVee, 300.0f),    rest(TankPair, 300.0f),
    after(4.0f, DroneColumn, 100.0f), with(DroneColumn, 500.0f),        after(3.0f, FighterTrio, 300.0f),
};
constexpr std::array kWill7{
    after(0.0f, SowerRun, 300.0f), after(3.0f, DroneColumn, 300.0f), after(3.5f, DartPair, 160.0f),
    with(DartPair, 440.0f), rest(FighterTrio, 300.0f), after(4.0f, DroneColumn, 120.0f),
    with(DroneColumn, 480.0f), after(3.0f, DartSweep, 300.0f),
};
constexpr std::array kWill8{
    after(0.0f, DartSweep, 300.0f), after(2.5f, DartSweep, 300.0f), after(3.0f, SplitterDrop, 160.0f),
    with(SplitterDrop, 440.0f), rest(TankEscort, 300.0f), after(3.0f, FighterPair, 140.0f),
    with(FighterPair, 460.0f), after(3.5f, DroneVee, 300.0f),
};
constexpr std::array kWill9{
    after(0.0f, TankEscort, 160.0f), after(3.0f, TankEscort, 440.0f), after(4.0f, DroneWall, 300.0f),
    after(3.0f, DartPair, 300.0f), rest(SowerRun, 300.0f), after(3.0f, FighterTrio, 300.0f),
    after(4.0f, DroneVee, 200.0f), after(2.5f, DroneVee, 400.0f),
};
constexpr std::array kWill10{
    after(0.0f, FighterTrio, 300.0f), after(3.0f, DroneWall, 300.0f), after(3.0f, DroneWall, 300.0f),
    after(3.0f, SplitterDrop, 300.0f), rest(TankPair, 300.0f), after(3.0f, DartSweep, 300.0f),
    after(3.0f, FighterPair, 140.0f), with(FighterPair, 460.0f), after(4.0f, DroneColumn, 200.0f),
    with(DroneColumn, 400.0f), after(3.0f, DroneVee, 300.0f),
};
constexpr std::array kWill{
    MissionWave{1, kWill1}, MissionWave{2, kWill2}, MissionWave{2, kWill3}, MissionWave{3, kWill4},
    MissionWave{3, kWill5}, MissionWave{4, kWill6}, MissionWave{4, kWill7}, MissionWave{5, kWill8},
    MissionWave{5, kWill9}, MissionWave{6, kWill10},
};

// ---------------------------------------------------------------- Opening Hours

// Nearly everything here comes down the middle: what gets past the ship lands on the bar.
constexpr std::array kHours1{
    after(0.0f, DroneColumn, 300.0f), after(4.0f, DroneColumn, 200.0f), after(3.5f, DroneColumn, 400.0f),
    rest(DroneVee, 300.0f),           after(4.0f, DroneColumn, 160.0f), after(2.5f, DroneColumn, 440.0f),
};
constexpr std::array kHours2{
    after(0.0f, DroneVee, 220.0f),    after(3.5f, DroneVee, 380.0f),    after(3.5f, FighterPair, 300.0f),
    rest(DroneWall, 300.0f),          after(4.0f, DroneColumn, 180.0f), with(DroneColumn, 420.0f),
};
constexpr std::array kHours3{
    after(0.0f, DartPair, 300.0f),    after(2.5f, DartPair, 180.0f),  after(2.5f, DartPair, 420.0f),
    after(3.0f, DroneColumn, 300.0f), rest(TankEscort, 300.0f),       after(5.0f, DartSweep, 300.0f),
    after(3.0f, DroneVee, 300.0f),
};
constexpr std::array kHours4{
    after(0.0f, FighterPair, 180.0f), with(FighterPair, 420.0f),     after(4.5f, DroneWall, 300.0f),
    after(3.5f, SplitterDrop, 300.0f), rest(DroneWall, 250.0f),      after(3.0f, DroneWall, 350.0f),
    after(3.5f, DartPair, 300.0f),
};
constexpr std::array kHours5{
    after(0.0f, TankEscort, 200.0f),  after(4.0f, DroneColumn, 440.0f), after(3.0f, FighterPair, 400.0f),
    after(3.0f, DroneVee, 260.0f),    rest(TankPair, 300.0f),           after(5.0f, DartSweep, 300.0f),
    after(3.0f, DroneColumn, 160.0f), with(DroneColumn, 440.0f),        after(3.0f, FighterPair, 300.0f),
};
constexpr std::array kHours6{
    after(0.0f, DroneWall, 300.0f), after(3.0f, DroneWall, 300.0f), after(3.0f, FighterPair, 160.0f),
    with(FighterPair, 440.0f), after(4.0f, DartPair, 300.0f), rest(SplitterDrop, 220.0f),
    after(3.0f, SplitterDrop, 380.0f), after(4.0f, DroneVee, 300.0f),
};
constexpr std::array kHours7{
    after(0.0f, TankEscort, 300.0f), after(4.0f, DartSweep, 300.0f), after(3.0f, DroneColumn, 220.0f),
    with(DroneColumn, 380.0f), rest(FighterTrio, 300.0f), after(4.0f, DroneWall, 300.0f),
    after(3.0f, DartPair, 200.0f), with(DartPair, 400.0f),
};
constexpr std::array kHours8{
    after(0.0f, SplitterDrop, 300.0f), after(3.0f, DroneWall, 260.0f), after(3.0f, DroneWall, 340.0f),
    after(3.5f, FighterPair, 300.0f), rest(TankPair, 300.0f), after(4.0f, DroneVee, 300.0f),
    after(3.0f, DartSweep, 300.0f), after(3.0f, DroneColumn, 200.0f), with(DroneColumn, 400.0f),
    after(3.0f, DroneWall, 300.0f),
};
constexpr std::array kHours{
    MissionWave{1, kHours1}, MissionWave{2, kHours2}, MissionWave{3, kHours3}, MissionWave{3, kHours4},
    MissionWave{4, kHours5}, MissionWave{4, kHours6}, MissionWave{5, kHours7}, MissionWave{5, kHours8},
};

// ---------------------------------------------------------------- The Tab

// Light and steady, with room to chase what falls. The script repeats until the last regular.
constexpr std::array kTab1{
    after(4.0f, DroneColumn, 300.0f), after(6.0f, DartPair, 150.0f), after(5.0f, DroneColumn, 460.0f),
    rest(DartPair, 450.0f),           after(5.0f, DroneVee, 300.0f),
};
constexpr std::array kTab2{
    after(0.0f, FighterPair, 300.0f), after(6.0f, DroneColumn, 140.0f), after(5.0f, DartPair, 400.0f),
    rest(DroneVee, 220.0f),           after(5.0f, DartSweep, 300.0f),
};
constexpr std::array kTab3{
    after(0.0f, SplitterDrop, 300.0f), after(6.0f, DroneColumn, 460.0f), after(4.0f, DroneColumn, 140.0f),
    rest(FighterPair, 300.0f),         after(5.0f, DartPair, 300.0f),
};
constexpr std::array kTab{MissionWave{1, kTab1}, MissionWave{2, kTab2}, MissionWave{3, kTab3}};

// ---------------------------------------------------------------- Two Drink Minimum

// Darts and aimed shots: what makes staying in one place hard.
constexpr std::array kDrink1{
    after(0.0f, DartPair, 180.0f),    after(3.0f, DartPair, 420.0f),  after(3.0f, FighterPair, 300.0f),
    after(4.0f, DroneColumn, 180.0f), rest(DartSweep, 300.0f),        after(4.0f, DroneColumn, 420.0f),
    after(3.0f, FighterPair, 180.0f),
};
constexpr std::array kDrink2{
    after(0.0f, FighterPair, 180.0f), with(FighterPair, 420.0f),      after(5.0f, DartSweep, 300.0f),
    after(4.0f, DroneVee, 300.0f),    rest(TankEscort, 300.0f),       after(4.0f, DartPair, 180.0f),
    with(DartPair, 420.0f),           after(3.0f, DroneColumn, 300.0f),
};
constexpr std::array kDrink3{
    after(0.0f, SplitterDrop, 200.0f), after(3.0f, SplitterDrop, 400.0f), after(4.0f, DroneWall, 300.0f),
    after(3.0f, DartPair, 300.0f),     rest(FighterTrio, 300.0f),         after(4.0f, DartSweep, 300.0f),
    after(3.0f, DroneColumn, 160.0f),  with(DroneColumn, 440.0f),
};
constexpr std::array kDrink4{
    after(0.0f, DroneWall, 300.0f), after(3.0f, FighterPair, 180.0f), with(FighterPair, 420.0f),
    after(4.0f, DartPair, 180.0f), with(DartPair, 420.0f), rest(TankEscort, 180.0f),
    after(3.0f, DroneVee, 420.0f), after(4.0f, DartSweep, 300.0f),
};
constexpr std::array kDrink5{
    after(0.0f, SowerRun, 300.0f), after(4.0f, DartSweep, 300.0f), after(3.0f, FighterTrio, 300.0f),
    rest(SplitterDrop, 300.0f), after(3.0f, DroneColumn, 160.0f), with(DroneColumn, 440.0f),
    after(3.0f, DartPair, 300.0f),
};
constexpr std::array kDrinks{
    MissionWave{2, kDrink1}, MissionWave{3, kDrink2}, MissionWave{4, kDrink3}, MissionWave{4, kDrink4},
    MissionWave{5, kDrink5},
};

// ---------------------------------------------------------------- Last Orders

// No breathers: the clock doesn't stop for them.
constexpr std::array kOrders1{
    after(0.0f, DroneColumn, 180.0f), with(DroneColumn, 420.0f),   after(2.0f, DroneVee, 300.0f),
    after(2.0f, DartPair, 160.0f),    with(DartPair, 440.0f),      after(2.0f, DroneWall, 300.0f),
};
constexpr std::array kOrders2{
    after(0.0f, FighterPair, 180.0f), with(FighterPair, 420.0f),   after(2.0f, DroneVee, 300.0f),
    after(2.0f, DartSweep, 300.0f),   after(2.0f, DroneWall, 300.0f), after(2.0f, DroneColumn, 300.0f),
};
constexpr std::array kOrders3{
    after(0.0f, TankEscort, 300.0f),  after(2.5f, DartPair, 120.0f),  with(DartPair, 480.0f),
    after(2.0f, DroneWall, 300.0f),   after(2.0f, FighterPair, 300.0f), after(2.0f, DroneVee, 300.0f),
};
constexpr std::array kOrders4{
    after(0.0f, SplitterDrop, 160.0f), with(SplitterDrop, 440.0f),    after(2.5f, DartSweep, 300.0f),
    after(2.0f, FighterTrio, 300.0f),  after(2.5f, DroneWall, 300.0f), after(2.0f, DroneWall, 300.0f),
};
constexpr std::array kOrders5{
    after(0.0f, TankPair, 300.0f),    after(2.5f, DroneColumn, 120.0f), with(DroneColumn, 480.0f),
    after(2.0f, FighterPair, 180.0f), with(FighterPair, 420.0f),        after(2.5f, DartSweep, 300.0f),
    after(2.0f, DroneVee, 300.0f),    after(2.0f, DroneWall, 300.0f),
};
constexpr std::array kOrders6{
    after(0.0f, DartSweep, 300.0f), after(1.5f, DartSweep, 300.0f), after(2.5f, FighterPair, 180.0f),
    with(FighterPair, 420.0f), after(2.5f, DroneVee, 300.0f), after(2.0f, SplitterDrop, 300.0f),
    after(2.0f, DroneWall, 300.0f),
};
constexpr std::array kOrders7{
    after(0.0f, TankEscort, 160.0f), with(TankEscort, 440.0f), after(3.0f, DartPair, 300.0f),
    after(2.0f, DroneWall, 300.0f), after(2.0f, FighterTrio, 300.0f), after(2.5f, DroneVee, 200.0f),
    after(2.0f, DroneVee, 400.0f),
};
constexpr std::array kOrders8{
    after(0.0f, FighterTrio, 300.0f), after(2.0f, DroneWall, 300.0f), after(2.0f, SplitterDrop, 160.0f),
    with(SplitterDrop, 440.0f), after(3.0f, TankPair, 300.0f), after(2.5f, DartSweep, 300.0f),
    after(2.0f, DroneColumn, 120.0f), with(DroneColumn, 480.0f), after(2.0f, FighterPair, 300.0f),
    after(2.0f, DroneWall, 300.0f),
};
constexpr std::array kOrders{
    MissionWave{2, kOrders1}, MissionWave{3, kOrders2}, MissionWave{3, kOrders3}, MissionWave{4, kOrders4},
    MissionWave{4, kOrders5}, MissionWave{5, kOrders6}, MissionWave{5, kOrders7}, MissionWave{6, kOrders8},
};

// ---------------------------------------------------------------- First Reminder

constexpr std::array kReminder1{
    after(0.0f, DroneWall, 300.0f),   after(3.0f, FighterPair, 180.0f), with(FighterPair, 420.0f),
    after(4.0f, DartPair, 300.0f),    rest(TankEscort, 300.0f),         after(4.0f, DroneVee, 300.0f),
    after(3.0f, DartSweep, 300.0f),
};
constexpr std::array kReminder2{
    after(0.0f, DartSweep, 300.0f),    after(3.0f, DroneColumn, 120.0f), with(DroneColumn, 480.0f),
    after(3.0f, SplitterDrop, 300.0f), rest(FighterTrio, 300.0f),        after(4.0f, DroneWall, 300.0f),
    after(3.0f, DartPair, 180.0f),     with(DartPair, 420.0f),
};
constexpr std::array kReminder3{
    after(0.0f, TankPair, 300.0f),    after(4.0f, FighterPair, 300.0f), after(3.0f, DroneVee, 220.0f),
    rest(TankEscort, 180.0f),         after(3.0f, SplitterDrop, 420.0f), after(4.0f, FighterTrio, 300.0f),
    after(3.0f, DroneWall, 300.0f),
};
constexpr std::array kReminder4{
    after(0.0f, SowerRun, 300.0f), after(3.0f, DartPair, 300.0f), after(3.0f, DroneColumn, 160.0f),
    with(DroneColumn, 440.0f), rest(SplitterDrop, 180.0f), with(SplitterDrop, 420.0f),
    after(4.0f, FighterPair, 300.0f), after(3.0f, DartSweep, 300.0f),
};
constexpr std::array kReminder5{
    after(0.0f, FighterPair, 160.0f), with(FighterPair, 440.0f), after(3.5f, DroneWall, 300.0f),
    after(3.0f, TankEscort, 300.0f), rest(DartSweep, 300.0f), after(3.0f, TankPair, 300.0f),
    after(4.0f, DroneVee, 200.0f), with(DartPair, 480.0f), after(3.0f, DroneWall, 300.0f),
};
constexpr std::array kReminder{
    MissionWave{3, kReminder1}, MissionWave{3, kReminder2}, MissionWave{4, kReminder3}, MissionWave{4, kReminder4},
    MissionWave{5, kReminder5}, MissionWave{5, {}, true},
};

// ---------------------------------------------------------------- the list

// What has to be beaten before a mission opens. A boss also needs most of its region.
constexpr std::array<std::string_view, 1> kAfterWill{"reading_of_the_will"};
constexpr std::array<std::string_view, 1> kAfterHours{"opening_hours"};
constexpr std::array<std::string_view, 1> kAfterDrinks{"two_drink_minimum"};

constexpr std::array kMissions{
    MissionSpec{.id = "reading_of_the_will",
                .name = "TRYOUTS",
                .kind = MissionKind::Waves,
                .briefing = "BEAT TEN WAVES OF RAIDERS AND YOU'RE IN THE NINTH. TANAKA'S MONEY IS ON WAVE SIX.",
                .chart = {86.0f, 290.0f},
                .waves = kWill,
                .xp = 250,
                .salvage = 40},
    MissionSpec{.id = "opening_hours",
                .name = "OPENING HOURS",
                .kind = MissionKind::Defend,
                .briefing = "HOLD THE BAR WHILE THE REGULARS ARGUE OVER WHETHER TO HAVE A PLAN.",
                .chart = {112.0f, 186.0f},
                .after = kAfterWill,
                .waves = kHours,
                .xp = 300,
                .salvage = 50,
                .station_hp = 60},
    MissionSpec{.id = "the_tab",
                .name = "THE TAB",
                .kind = MissionKind::Catch,
                .briefing = "REGULARS PAY WHAT THEY OWE GUS BY THROWING IT OUT OF MOVING SHIPS.",
                .chart = {214.0f, 104.0f},
                .after = kAfterHours,
                .waves = kTab,
                .xp = 300,
                .salvage = 0,
                .tabs_needed = 75,
                .regulars = 24},
    MissionSpec{.id = "two_drink_minimum",
                .name = "TWO DRINK MINIMUM",
                .kind = MissionKind::Hold,
                .briefing = "KEEP TWO SUPPLY RINGS OPEN THROUGH A RUSH.",
                .chart = {236.0f, 268.0f},
                .after = kAfterWill,
                .waves = kDrinks,
                .xp = 300,
                .salvage = 50,
                .ring_seconds = 100.0f},
    MissionSpec{.id = "last_orders",
                .name = "LAST ORDERS",
                .kind = MissionKind::Race,
                .briefing = "CLEAR THE LANE BEFORE THE BAR SHUTS.",
                .chart = {350.0f, 212.0f},
                .after = kAfterDrinks,
                .waves = kOrders,
                .xp = 350,
                .salvage = 60,
                .clock = 165.0f},
    MissionSpec{.id = "first_reminder",
                .name = "FIRST REMINDER",
                .kind = MissionKind::Boss,
                .briefing = "RECEIVER CRABBE BRINGS THE FINAL NOTICE IN PERSON. THE REPAIRS GO ON YOUR BILL.",
                .chart = {356.0f, 74.0f},
                .waves = kReminder,
                .xp = 500,
                .salvage = 80,
                .boss_name = "FIRST REMINDER"},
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

std::string mission_objective(const MissionSpec& spec) {
    switch (spec.kind) {
        case MissionKind::Waves: return std::format("SURVIVE {} WAVES", spec.waves.size());
        case MissionKind::Defend: return std::format("KEEP HALFWAY STANDING FOR {} WAVES", spec.waves.size());
        case MissionKind::Catch: return std::format("CATCH {} TABS AND LEAVE THE RED BILLS", spec.tabs_needed);
        case MissionKind::Hold: return "STAY INSIDE EACH RING UNTIL IT FILLS";
        case MissionKind::Race: {
            const int seconds = static_cast<int>(spec.clock);
            return std::format("CLEAR {} WAVES IN {}:{:02}", spec.waves.size(), seconds / 60, seconds % 60);
        }
        case MissionKind::Boss: return std::format("BEAT THE {}", spec.boss_name);
    }
    return {};
}

std::string_view mission_loss_text(MissionState::Loss loss) {
    switch (loss) {
        case MissionState::Loss::None: return "";
        case MissionState::Loss::ShipLost: return "NO SHIPS LEFT";
        case MissionState::Loss::StationLost: return "HALFWAY IS OUT OF ACTION";
        case MissionState::Loss::OutOfTabs: return "NOT ENOUGH TABS CAUGHT";
        case MissionState::Loss::OutOfTime: return "OUT OF TIME";
    }
    return "";
}

int MissionState::tabs_left() const {
    int left = regulars_left * (Regular::kThrows - Regular::kBills);
    for (const Regular& r : regulars) {
        left += Regular::kThrows - r.thrown;
        left -= r.thrown <= r.bill_at ? 1 : 0;  // one of those is its bill
    }
    left += static_cast<int>(std::ranges::count_if(tabs, [](const Tab& t) { return !t.bill && !t.taken; }));
    return left;
}

}  // namespace shooter
