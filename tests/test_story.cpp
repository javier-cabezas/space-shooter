#include <algorithm>
#include <cstddef>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include <catch2/catch_test_macros.hpp>

#include "game/game.hpp"
#include "game/mission.hpp"
#include "game/pilot.hpp"
#include "game/progress.hpp"
#include "game/story.hpp"
#include "map_steps.hpp"

using namespace shooter;

namespace {

constexpr std::string_view kFont = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -:.+%/<>_?!,'";

/// The rows `text` takes when broken at spaces, as the renderer does it.
std::size_t rows(std::string_view text, std::size_t per_row) {
    std::size_t n = 0;
    while (!text.empty()) {
        std::size_t take = text.size();
        if (take > per_row) {
            take = text.rfind(' ', per_row);
            if (take == std::string_view::npos || take == 0) {
                take = per_row;
            }
        }
        text.remove_prefix(take);
        while (!text.empty() && text.front() == ' ') {
            text.remove_prefix(1);
        }
        ++n;
    }
    return n;
}

void check_text(std::string_view text, std::size_t per_row, std::size_t max_rows) {
    INFO(text);
    CHECK_FALSE(text.empty());
    CHECK(text.find_first_not_of(kFont) == std::string_view::npos);
    CHECK(rows(text, per_row) <= max_rows);
}

using Screen = Game::Screen;

const MissionSpec& mission(std::string_view id) {
    const MissionSpec* spec = find_mission(id);
    REQUIRE(spec != nullptr);
    return *spec;
}

void press(Game& game, bool PlayerInput::* button) {
    PlayerInput in;
    in.*button = true;
    game.tick(in);
    game.tick({});
}

void fire(Game& game) {
    PlayerInput in;
    in.fire = in.fire_pressed = true;
    game.tick(in);
    game.tick({});
}

void wait(Game& game, float seconds) {
    for (int i = 0; i < static_cast<int>(seconds / World::kTickSeconds); ++i) {
        game.tick({});
    }
}

/// On the map, with what is next for `pilot` highlighted.
Game on_map(const Pilot& pilot) {
    Game::Options options;
    options.roster.pilots[0] = pilot;
    Game game(options);
    fire(game);
    fire(game);
    while (game.hangar_row() != Game::HangarRow::Missions) {
        press(game, &PlayerInput::up_pressed);
    }
    fire(game);
    REQUIRE(game.screen() == Screen::Missions);
    return game;
}

/// Reads on: the first press finishes the line, the second goes to the next.
void next_line(Game& game) {
    wait(game, 0.5f);
    fire(game);
    if (game.scene_line() != nullptr && game.screen() == Screen::Scene && game.scene_said() == game.scene_line()->text.size()) {
        fire(game);
    }
}

/// On the map of a pilot who has only beaten the first mission, at Fill Her Up.
Game on_fill_up() {
    Pilot pilot = new_pilot(Hull::Lance, "NOVA");
    record_win(pilot.missions, mission("tryouts"), {1, 1});
    Game game = on_map(pilot);
    go_to(game, "fill_her_up");
    return game;
}

/// Flies on until the run is over.
void fly_out(Game& game) {
    for (int guard = 0; guard < 2000 && game.screen() == Screen::Playing; ++guard) {
        game.tick({});
    }
    REQUIRE(game.screen() != Screen::Playing);
}

/// Wins the Hold mission in flight.
void fill_rings(Game& game) {
    REQUIRE(game.screen() == Screen::Playing);
    REQUIRE(game.world().mission()->rings.size() == 2);
    for (int i = 0; i < 5; ++i) {
        for (HoldRing& ring : game.world().mission()->rings) {
            ring.held = ring.need;  // those of every act as they come
        }
        game.tick({});
    }
}

/// And flies on until it is over.
void win_fill_up(Game& game) {
    fill_rings(game);
    fly_out(game);
}

/// To the line `action` of the result screen, and confirms it.
void choose(Game& game, Game::Action action) {
    REQUIRE(game.screen() == Screen::GameOver);
    wait(game, 0.6f);
    while (game.menu()[static_cast<std::size_t>(game.cursor())] != action) {
        press(game, &PlayerInput::down_pressed);
    }
    fire(game);
}

}  // namespace

TEST_CASE("every mission has its story, and every story its mission") {
    CHECK(stories().size() == missions().size());
    for (const MissionSpec& m : missions()) {
        INFO(m.id);
        CHECK(find_story(m.id) != nullptr);
    }
    CHECK(find_story("no_such_mission") == nullptr);
}

TEST_CASE("everything said fits its screen, in characters the font has") {
    std::set<std::string_view> said;
    const auto once = [&](std::string_view text) {
        INFO(text);
        CHECK(said.insert(text).second);  // no joke is told twice
    };
    for (const Speaker who : {Speaker::Hale, Speaker::Tanaka, Speaker::Bear, Speaker::Wren, Speaker::Dov, Speaker::Finch, Speaker::Kane}) {
        check_text(speaker_name(who), kSceneRow, 1);
    }
    for (const MissionStory& s : stories()) {
        INFO(s.id);
        CHECK(s.briefing.replies.size() == 2);
        CHECK(s.debrief.replies.empty());
        for (const Scene* scene : {&s.briefing, &s.debrief}) {
            CHECK(scene->lines.size() >= 3);
            CHECK(scene->lines.size() <= 5);
            for (const Speech& line : scene->lines) {
                check_text(line.text, kSceneRow, kSceneRows);
                once(line.text);
            }
            for (const Reply& reply : scene->replies) {
                check_text(reply.text, kReplyRow, 1);
                once(reply.text);
                check_text(reply.answer.text, kSceneRow, kSceneRows);
                once(reply.answer.text);
            }
        }
        for (const RadioCall& call : s.radio) {
            once(call.line.text);
        }
        for (const Speech& line : s.guns) {
            once(line.text);
        }
        for (const Speech& line : s.mishap) {
            check_text(line.text, kRadioRow, kRadioRows);
            once(line.text);
        }
        for (const CueLine& c : s.cues) {
            check_text(c.line.text, kRadioRow, kRadioRows);
            once(c.line.text);
            CHECK(cue_call(s.id, c.cue) == &c.line);
        }
        for (const Speech& line : s.calls) {
            check_text(line.text, kRadioRow, kRadioRows);
            once(line.text);
        }
        check_text(s.charge, kChargeRow, 1);
        once(s.charge);
        CHECK(s.amount > 0);
    }
}

TEST_CASE("a boss has a line for each of its cues, that fits on the radio") {
    for (const MissionStory& s : stories()) {
        INFO(s.id);
        const MissionSpec* m = find_mission(s.id);
        REQUIRE(m != nullptr);
        CHECK(s.boss.size() == (m->kind == MissionKind::Boss ? kBossCues : 0U));
        for (const Speech& line : s.boss) {
            check_text(line.text, kRadioRow, kRadioRows);
        }
    }
    CHECK(boss_call("victory_lap", BossCue::SecondPhase) != nullptr);
    CHECK(boss_call("tryouts", BossCue::FirstGun) == nullptr);
    CHECK(boss_call("nowhere", BossCue::FirstGun) == nullptr);
}

TEST_CASE("Wren has a line for each gun she mends, that fits on the radio") {
    const std::size_t count = Station::kGunX.size();
    for (std::size_t i = 0; i < count; ++i) {
        const Speech* line = gun_call("home_field", static_cast<int>(i));
        REQUIRE(line != nullptr);
        CHECK(line->who == Speaker::Wren);
        check_text(line->text, kRadioRow, kRadioRows);
    }
    CHECK(gun_call("home_field", static_cast<int>(count)) == nullptr);
    CHECK(gun_call("tryouts", 0) == nullptr);
    CHECK(gun_call("home_field", -1) == nullptr);
}

TEST_CASE("the radio calls once at most as a wave starts, and never over a boss") {
    for (const MissionStory& s : stories()) {
        INFO(s.id);
        const MissionSpec* m = find_mission(s.id);
        REQUIRE(m != nullptr);
        int last = 0;
        for (const RadioCall& call : s.radio) {
            INFO("wave " << call.wave);
            CHECK(call.wave > last);
            last = call.wave;
            REQUIRE(call.wave <= static_cast<int>(m->waves.size()));
            CHECK_FALSE(m->waves[static_cast<std::size_t>(call.wave - 1)].boss);
            check_text(call.line.text, kRadioRow, kRadioRows);
            CHECK(radio_call(s.id, call.wave) == &call.line);
        }
        CHECK(radio_call(s.id, 0) == nullptr);
        CHECK(radio_call(s.id, last + 1) == nullptr);
    }
    CHECK(radio_call("no_such_mission", 1) == nullptr);
}

TEST_CASE("the Board has a notice for every way a mission can end") {
    using Loss = MissionState::Loss;
    const MissionSpec& m = missions().front();
    std::set<std::string> texts;
    const auto notice = [&](const FlightReport& flight) {
        const Charge c = mission_charge(m, flight);
        check_text(c.text, kChargeRow, 1);
        CHECK(c.amount > 0);
        INFO(c.text);
        CHECK(texts.insert(c.text).second);
        return c;
    };
    // The first win has the mission's own, however it was flown.
    const Charge first = notice({.wins = 1, .hull_hits = 3, .hull_left = 1});
    CHECK(first.text == find_story(m.id)->charge);
    CHECK(first.amount == find_story(m.id)->amount);
    CHECK(mission_charge(m, {.wins = 1, .hull_left = 4}).text == first.text);
    // After that it depends on how often, and on how.
    const auto expect = [&](const FlightReport& flight, std::string_view text, std::int64_t amount) {
        const Charge c = notice(flight);
        CHECK(c.text == text);
        CHECK(c.amount == amount);
    };
    expect({.wins = 2, .hull_hits = 2, .hull_left = 2}, "AGGRAVATED SHOWING OFF.", 90);
    expect({.wins = 3, .hull_hits = 2, .hull_left = 2}, "WINNING IT AGAIN. WE HAD FILED IT.", 70);
    expect({.wins = 4, .hull_hits = 2, .hull_left = 2}, "REPEATED EXCELLENCE. STOP THAT.", 110);
    expect({.wins = 9, .hull_hits = 2, .hull_left = 2}, "THE SAME CRIME. WE KEPT THE FORM.", 85);
    expect({.wins = 5, .hull_left = 4}, "FIFTH WIN. YOU MAY KEEP THE PEN.", 5);
    expect({.wins = 6, .hull_left = 4}, "NOT ONE SCRATCH. MOST SUSPICIOUS.", 150);
    expect({.wins = 6, .hull_hits = 3, .hull_left = 1}, "FLYING WHAT WAS LEFT OF A SHIP.", 130);
    const auto text = [&](const FlightReport& flight) { return mission_charge(m, flight).text; };
    CHECK(text({.wins = 6, .hull_hits = 2, .hull_left = 2}) == text({.wins = 2, .hull_hits = 2, .hull_left = 2}));
    CHECK_FALSE(text({.wins = kMaxWins, .hull_hits = 2, .hull_left = 2}).empty());
    // The fifth is the fifth however it was flown, and no scratch counts for more than one point left.
    CHECK(text({.wins = 5, .hull_hits = 3, .hull_left = 1}) == text({.wins = 5, .hull_left = 4}));
    CHECK(text({.wins = 6, .hull_left = 1}) == text({.wins = 6, .hull_left = 4}));
    expect({.hull_hits = 1, .loss = Loss::ShipLost}, "LITTERING. ONE WHOLE SHIP.", 240);
    expect({.hull_hits = 1, .loss = Loss::StationLost}, "MISPLACING A STATION.", 180);
    expect({.hull_hits = 1, .loss = Loss::OutOfParcels}, "REFUSING DELIVERY. REPEATEDLY.", 60);
    expect({.hull_hits = 1, .loss = Loss::OutOfTime}, "SIGHTSEEING DURING A DOGFIGHT.", 45);
    expect({.hull_hits = 1, .loss = Loss::AlarmRaised}, "SETTING OFF AN ALARM. SLOWLY.", 55);
    expect({.hull_hits = 1, .loss = Loss::QuarryLost}, "LOITERING IN A SCRAPYARD AT NIGHT.", 35);
    expect({.hull_hits = 1, .loss = Loss::HaleTurnedBack}, "WAKING MACHINES THAT WERE BUSY.", 65);
    expect({.hull_hits = 1, .loss = Loss::HaleLost}, "MISLAYING A COMMANDER.", 50);
    expect({.hull_hits = 1, .loss = Loss::ConvoyLost}, "SPILLING A LOT OF FLOUR.", 90);
    expect({.hull_hits = 1, .loss = Loss::OrderLost}, "SPILLING A LORRY.", 130);
    expect({.hull_hits = 1, .loss = Loss::BearDown}, "RETURNING A BEAR IN PIECES.", 170);
    expect({.hull_hits = 1, .loss = Loss::RecordersLost}, "LITTERING WITH MILITARY RECORDS.", 70);
    CHECK(mission_charge(m, {}).text.empty());  // left early
    CHECK(mission_charge(m, {}).amount == 0);
}

TEST_CASE("the notice for a win after the first answers how the ship was flown") {
    // The amount for the win after `before` of them, with `shielded` hits on the shield and then
    // hits on the hull until only `left` of it is left.
    const auto amount = [](int before, int shielded, int left) {
        Pilot pilot = new_pilot(Hull::Lance, "NOVA");
        record_win(pilot.missions, mission("tryouts"), {1, 1});
        for (int i = 0; i < before; ++i) {
            record_win(pilot.missions, mission("fill_her_up"), {1, 1});
        }
        Game game = on_map(pilot);
        go_to(game, "fill_her_up");
        fire(game);
        REQUIRE(game.screen() == Screen::Playing);
        World& w = game.world();
        w.loadout().shield_hits = shielded;
        const auto hit = [&] {
            for (int guard = 0; guard < 1000 && w.player().invulnerable(); ++guard) {
                game.tick({});
            }
            Bullet b;
            b.kind = BulletKind::EnemyOrb;
            b.radius = 5.0f;
            b.pos = w.player().position();
            w.add_bullet(b);
            game.tick({});
        };
        for (int i = 0; i < shielded; ++i) {
            hit();
        }
        CHECK(w.loadout().shield_hits == 0);
        CHECK(w.mission()->hull_hits == 0);
        const int full = w.player().hp();
        while (w.player().hp() > left && w.player().alive()) {
            hit();
        }
        CHECK(w.mission()->hull_hits == full - w.player().hp());
        win_fill_up(game);
        REQUIRE(game.screen() == Screen::GameOver);
        CHECK(w.mission()->hull_left == std::min(left, full));
        return game.last_result().charge.amount;
    };
    constexpr int kUnhurt = 99;
    CHECK(amount(1, 0, kUnhurt) == 150);
    CHECK(amount(1, 1, kUnhurt) == 150);  // the shield took it
    CHECK(amount(1, 0, 2) == 90);
    CHECK(amount(2, 0, 2) == 70);
    CHECK(amount(1, 0, 1) == 130);
    CHECK(amount(4, 0, 1) == 5);
}

TEST_CASE("amounts are printed in thousands") {
    CHECK(amount_text(0) == "0");
    CHECK(amount_text(999) == "999");
    CHECK(amount_text(1000) == "1,000");
    CHECK(amount_text(49'200) == "49,200");
    CHECK(amount_text(kMaxBounty) == "999,999,999");
    CHECK(amount_text(-1234) == "-1,234");
}

// ---------------------------------------------------------------- the scenes

TEST_CASE("a mission not beaten yet is briefed, with a reply, and then flown") {
    Game game = on_map(new_pilot(Hull::Lance, "NOVA"));
    const MissionStory* story = find_story("tryouts");
    REQUIRE(story != nullptr);
    fire(game);
    REQUIRE(game.screen() == Screen::Scene);
    CHECK(game.scene_leaves_for_map());
    CHECK(game.music() == Music::Hangar);
    CHECK(game.scene_mission() == &mission("tryouts"));
    CHECK(game.scene_line() == &story->briefing.lines[0]);
    CHECK(game.scene_said() < 5);  // it is written out
    CHECK(game.scene_replies().empty());
    CHECK(game.scene_progress() == std::pair{std::size_t{0}, story->briefing.lines.size() + 1});

    fire(game);  // too soon after it opened: ignored
    CHECK(game.scene_said() < story->briefing.lines[0].text.size());
    wait(game, Game::kSceneDelay);
    fire(game);  // finishes the line
    CHECK(game.scene_line() == &story->briefing.lines[0]);
    CHECK(game.scene_said() == story->briefing.lines[0].text.size());
    fire(game);  // and on
    CHECK(game.scene_line() == &story->briefing.lines[1]);
    CHECK(game.scene_said() < 5);
    for (std::size_t i = 1; i < story->briefing.lines.size(); ++i) {
        next_line(game);
    }
    REQUIRE(game.scene_line() == nullptr);
    REQUIRE(game.scene_replies().size() == 2);
    CHECK(game.scene_last_line() == &story->briefing.lines.back());
    CHECK(game.cursor() == 0);
    press(game, &PlayerInput::down_pressed);
    CHECK(game.cursor() == 1);
    press(game, &PlayerInput::down_pressed);
    CHECK(game.cursor() == 0);
    press(game, &PlayerInput::up_pressed);
    CHECK(game.cursor() == 1);
    fire(game);
    CHECK(game.scene_line() == &story->briefing.replies[1].answer);
    CHECK(game.scene_replies().empty());
    next_line(game);
    REQUIRE(game.screen() == Screen::Playing);
    CHECK(game.world().mission()->spec == &mission("tryouts"));
}

TEST_CASE("a briefing can be skipped, or left for the map") {
    for (const auto button : {&PlayerInput::start_pressed, &PlayerInput::bomb_pressed}) {
        Game game = on_map(new_pilot(Hull::Lance, "NOVA"));
        fire(game);
        wait(game, 0.5f);
        press(game, button);
        CHECK(game.screen() == Screen::Playing);
    }
    Game game = on_map(new_pilot(Hull::Lance, "NOVA"));
    fire(game);
    wait(game, 0.5f);
    press(game, &PlayerInput::back_pressed);
    CHECK(game.screen() == Screen::Missions);
    CHECK_FALSE(game.has_world());
    CHECK(&game.highlighted_mission() == &mission("tryouts"));
    fire(game);  // it was never flown, so it is briefed again
    REQUIRE(game.screen() == Screen::Scene);
    for (const auto button : {&PlayerInput::back_pressed, &PlayerInput::bomb_pressed, &PlayerInput::start_pressed}) {
        press(game, button);  // too soon after it opened: ignored
        CHECK(game.screen() == Screen::Scene);
    }
}

TEST_CASE("a win skipped into its debrief keeps its fanfare") {
    Game game = on_fill_up();
    fire(game);
    wait(game, 0.5f);
    press(game, &PlayerInput::bomb_pressed);
    REQUIRE(game.screen() == Screen::Playing);
    fill_rings(game);
    REQUIRE(game.world().mission_won());
    while (game.world().beaten_age() < MissionState::kSkipAfter) {
        game.tick({});
    }
    press(game, &PlayerInput::start_pressed);
    REQUIRE(game.screen() == Screen::Scene);
    CHECK(game.music() == Music::None);
    wait(game, World::kJingleSeconds - MissionState::kSkipAfter + 0.05f);
    REQUIRE(game.screen() == Screen::Scene);
    CHECK(game.music() == Music::Victory);
    wait(game, 0.3f);
    CHECK(game.music() == Music::Hangar);
}

TEST_CASE("the first win is talked over before the result, and later ones are not") {
    Game game = on_fill_up();
    fire(game);
    wait(game, 0.5f);
    press(game, &PlayerInput::bomb_pressed);
    win_fill_up(game);
    const MissionStory* story = find_story("fill_her_up");
    REQUIRE(game.screen() == Screen::Scene);
    CHECK_FALSE(game.scene_leaves_for_map());
    CHECK(game.scene_line() == &story->debrief.lines[0]);
    CHECK(mission_beaten(mission("fill_her_up"), game.pilot()->missions));  // banked already
    CHECK(game.pilot()->bounty == story->amount);
    CHECK(game.last_result().charge.text == story->charge);
    for (std::size_t i = 0; i < story->debrief.lines.size(); ++i) {
        CHECK(game.scene_line() == &story->debrief.lines[i]);
        next_line(game);
    }
    REQUIRE(game.screen() == Screen::GameOver);
    CHECK(game.last_result().mission_cleared);

    choose(game, Game::Action::FlyAgain);
    win_fill_up(game);
    CHECK(game.screen() == Screen::GameOver);
    CHECK(game.pilot()->bounty == story->amount + game.last_result().charge.amount);
    CHECK(game.last_result().charge.text != story->charge);
}

TEST_CASE("skipping a debrief, also with Back, goes to the result") {
    for (const auto button : {&PlayerInput::back_pressed, &PlayerInput::bomb_pressed, &PlayerInput::start_pressed}) {
        Game game = on_fill_up();
        fire(game);
        wait(game, 0.5f);
        press(game, &PlayerInput::start_pressed);
        win_fill_up(game);
        REQUIRE(game.screen() == Screen::Scene);
        press(game, button);  // too soon
        REQUIRE(game.screen() == Screen::Scene);
        wait(game, 0.5f);
        press(game, button);
        CHECK(game.screen() == Screen::GameOver);
    }
}

TEST_CASE("a mission just lost is flown again without its briefing, and the loss is charged") {
    Pilot pilot = new_pilot(Hull::Lance, "NOVA");
    record_win(pilot.missions, mission("tryouts"), {1, 1});
    Game game = on_map(pilot);
    fire(game);
    wait(game, 0.5f);
    press(game, &PlayerInput::start_pressed);
    const auto version = game.pilot_version(0);
    game.world().mission()->station.hp = 0;
    fly_out(game);
    REQUIRE(game.screen() == Screen::GameOver);  // nobody talks over a loss
    CHECK(game.pilot()->bounty == mission_charge(mission("home_field"), {.loss = MissionState::Loss::StationLost}).amount);
    CHECK(game.pilot_version(0) != version);  // and it is saved
    choose(game, Game::Action::OpenMissions);
    REQUIRE(&game.highlighted_mission() == &mission("home_field"));
    fire(game);
    CHECK(game.screen() == Screen::Playing);
}

TEST_CASE("the story can be read again from the map: all of it once the mission is beaten") {
    Pilot pilot = new_pilot(Hull::Lance, "NOVA");
    Game fresh = on_map(pilot);
    press(fresh, &PlayerInput::bomb_pressed);
    REQUIRE(fresh.screen() == Screen::Scene);
    CHECK_FALSE(fresh.scene_leaves_for_map());
    wait(fresh, 0.5f);
    press(fresh, &PlayerInput::bomb_pressed);
    CHECK(fresh.screen() == Screen::Missions);  // only read, not flown

    press(fresh, &PlayerInput::up_pressed);
    REQUIRE_FALSE(mission_open(fresh.highlighted_mission(), pilot.missions));
    press(fresh, &PlayerInput::bomb_pressed);  // a locked one gives nothing away
    CHECK(fresh.screen() == Screen::Missions);
    CHECK(fresh.refused() < 0.1f);

    for (const MissionSpec& m : missions()) {
        record_win(pilot.missions, m, {1, 1});
    }
    Game done = on_map(pilot);
    const MissionStory* story = find_story(done.highlighted_mission().id);
    press(done, &PlayerInput::bomb_pressed);
    CHECK(done.scene_line() == &story->briefing.lines[0]);
    wait(done, 0.5f);
    press(done, &PlayerInput::bomb_pressed);
    CHECK(done.scene_line() == &story->debrief.lines[0]);
    wait(done, 0.5f);
    press(done, &PlayerInput::bomb_pressed);
    CHECK(done.screen() == Screen::Missions);

    // Back leaves for the map without the debrief, and reading to the end comes to it as well.
    press(done, &PlayerInput::bomb_pressed);
    wait(done, 0.5f);
    CHECK(done.scene_leaves_for_map());
    press(done, &PlayerInput::back_pressed);
    CHECK(done.screen() == Screen::Missions);
    press(done, &PlayerInput::bomb_pressed);
    for (std::size_t i = 0; i < story->briefing.lines.size(); ++i) {
        next_line(done);
    }
    REQUIRE(done.scene_replies().size() == 2);
    fire(done);
    next_line(done);
    CHECK(done.scene_line() == &story->debrief.lines[0]);
    CHECK_FALSE(done.scene_leaves_for_map());
    for (std::size_t i = 0; i < story->debrief.lines.size(); ++i) {
        next_line(done);
    }
    CHECK(done.screen() == Screen::Missions);
    fire(done);
    CHECK(done.screen() == Screen::Playing);  // beaten before: straight off
}

TEST_CASE("the radio speaks as a wave starts, for a while, and stops when the mission is decided") {
    World world(Hull::Lance, 1);
    world.begin_mission(mission("home_field"));
    REQUIRE(world.mission()->radio == radio_call("home_field", 1));
    REQUIRE(world.mission()->radio != nullptr);
    const auto fly_for = [&](float seconds) {
        for (int i = 0; i < static_cast<int>(seconds / World::kTickSeconds); ++i) {
            world.tick({});
        }
    };
    fly_for(MissionState::kRadioSeconds - 0.1f);
    CHECK(world.mission()->radio != nullptr);
    fly_for(0.2f);
    CHECK(world.mission()->radio == nullptr);

    world.start_wave(3);
    CHECK(world.mission()->radio == radio_call("home_field", 3));
    CHECK(world.mission()->radio != nullptr);
    world.start_wave(4);  // nobody has anything to say about this one, and wave 3 is over
    CHECK(world.mission()->radio == nullptr);

    World lost(Hull::Lance, 1);
    lost.begin_mission(mission("home_field"));
    lost.tick({});
    REQUIRE(lost.mission()->radio != nullptr);
    lost.mission()->station.hp = 0;
    lost.tick({});
    REQUIRE(lost.mission()->outcome == MissionState::Outcome::Lost);
    CHECK(lost.mission()->radio == nullptr);

    World won(Hull::Lance, 1);
    won.begin_mission(mission("fill_her_up"));
    won.tick({});
    REQUIRE(won.mission()->radio != nullptr);
    for (int i = 0; i < 5 && won.mission()->outcome == MissionState::Outcome::Flying; ++i) {
        REQUIRE(won.mission()->radio != nullptr);
        for (HoldRing& ring : won.mission()->rings) {
            ring.held = ring.need;
        }
        won.tick({});
    }
    REQUIRE(won.mission()->outcome == MissionState::Outcome::Won);
    CHECK(won.mission()->radio == nullptr);
}

TEST_CASE("a script that starts over does not repeat its radio lines") {
    for (const std::string_view id : {"special_delivery", "fill_her_up"}) {
        INFO(id);
        World world(Hull::Lance, 1);
        world.begin_mission(mission(id));
        const int count = mission(id).acts[1].first_wave - 1;  // the waves of the first act
        for (int wave = count + 1; wave <= 2 * count; ++wave) {
            world.start_wave(wave);
            CHECK(world.mission()->radio == nullptr);
        }
    }
}

TEST_CASE("a pilot's bounty is saved, and a damaged amount is clamped") {
    Pilot p = new_pilot(Hull::Wisp, "NOVA");
    p.bounty = 1'234;
    CHECK(format_pilot(p).find("owed=1234\n") != std::string::npos);
    CHECK(parse_pilot(format_pilot(p)) == p);
    const std::string head = "class=wisp\nname=NOVA\n";
    CHECK(parse_pilot(head)->bounty == 0);
    CHECK(parse_pilot(head + "owed=-5\n")->bounty == 0);
    CHECK(parse_pilot(head + "owed=lots\n")->bounty == 0);
    CHECK(parse_pilot(head + "owed=\n")->bounty == 0);
    CHECK(parse_pilot(head + "owed=99999999999999\n")->bounty == kMaxBounty);
    CHECK(parse_pilot(head + "owed=1200\nowed=lots\n")->bounty == 1'200);  // the damaged line is passed over
    CHECK(parse_pilot(head + "owed=99999999999999999999\n")->bounty == kMaxBounty);
    CHECK(parse_pilot(head + "owed=-99999999999999999999\n")->bounty == 0);

    // A pilot from before the bounty has none yet and keeps what they have beaten.
    record_win(p.missions, mission("tryouts"), {100, 90});
    std::string old = format_pilot(p);
    const auto drop = [&](std::string_view from, std::string_view to) {
        const auto at = old.find(from);
        REQUIRE(at != std::string::npos);
        old.replace(at, from.size(), to);
    };
    drop("version=8\n", "version=5\n");
    drop("owed=1234\n", "");
    const auto loaded = parse_pilot(old);
    REQUIRE(loaded.has_value());
    CHECK(loaded->bounty == 0);
    CHECK(loaded->missions == p.missions);
}
