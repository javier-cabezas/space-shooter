#include <algorithm>
#include <cstddef>
#include <set>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "game/mission.hpp"
#include "game/story.hpp"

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
    for (const MissionStory& s : stories()) {
        INFO(s.id);
        for (const Scene* scene : {&s.briefing, &s.debrief}) {
            CHECK(scene->lines.size() >= 3);
            CHECK(scene->lines.size() <= 5);
            for (const Line& line : scene->lines) {
                check_text(line.text, kSceneRow, kSceneRows);
                once(line.text);
            }
            CHECK((scene->replies.empty() || scene->replies.size() == 2));
            for (const Reply& reply : scene->replies) {
                check_text(reply.text, kReplyRow, 1);
                check_text(reply.answer.text, kSceneRow, kSceneRows);
                once(reply.answer.text);
            }
        }
        check_text(s.charge, kChargeRow, 1);
        CHECK(s.amount > 0);
    }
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

TEST_CASE("the Statement charges for every way a mission can end") {
    using Loss = MissionState::Loss;
    const MissionSpec& m = missions().front();
    const Charge first = mission_charge(m, true, true, Loss::None);
    CHECK(first.text == find_story(m.id)->charge);
    CHECK(first.amount == find_story(m.id)->amount);
    CHECK(mission_charge(m, true, false, Loss::None).text != first.text);
    std::set<std::string> texts;
    for (const Loss loss : {Loss::ShipLost, Loss::StationLost, Loss::OutOfTabs, Loss::OutOfTime}) {
        const Charge c = mission_charge(m, false, false, loss);
        check_text(c.text, kChargeRow, 1);
        CHECK(c.amount > 0);
        CHECK(texts.insert(c.text).second);
    }
    CHECK(mission_charge(m, false, false, Loss::None).text.empty());  // left early
    CHECK(mission_charge(m, false, false, Loss::None).amount == 0);
}

TEST_CASE("amounts are printed in thousands") {
    CHECK(amount_text(0) == "0");
    CHECK(amount_text(999) == "999");
    CHECK(amount_text(1000) == "1,000");
    CHECK(amount_text(kFirstSum) == "49,200");
    CHECK(amount_text(kMaxOwed) == "999,999,999");
    CHECK(amount_text(-1234) == "-1,234");
}
