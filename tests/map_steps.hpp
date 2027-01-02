#pragma once

#include <array>
#include <string_view>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "game/game.hpp"
#include "game/mission.hpp"
#include "game/progress.hpp"

namespace shooter {

/// On the map, to the mission with this id by the shortest way there is, wherever its marker is.
inline void go_to(Game& game, std::string_view id) {
    using Button = bool PlayerInput::*;
    struct Step {
        int dx;
        int dy;
        Button button;
    };
    static constexpr std::array<Step, 4> kSteps{{{-1, 0, &PlayerInput::left_pressed}, {1, 0, &PlayerInput::right_pressed},
                                                 {0, -1, &PlayerInput::up_pressed}, {0, 1, &PlayerInput::down_pressed}}};
    const auto list = missions();
    const MissionSpec* want = find_mission(id);
    REQUIRE(want != nullptr);
    // Breadth first, from where it is to go back to where it starts.
    std::vector<std::pair<int, Button>> next(list.size(), {-1, nullptr});
    std::vector<int> reached{static_cast<int>(want - list.data())};
    for (std::size_t k = 0; k < reached.size(); ++k) {
        for (int from = 0; from < static_cast<int>(list.size()); ++from) {
            for (const Step& s : kSteps) {
                auto& way = next[static_cast<std::size_t>(from)];
                if (from != reached.front() && way.second == nullptr && mission_neighbour(from, s.dx, s.dy, game.pilot()->missions) == reached[k]) {
                    way = {reached[k], s.button};
                    reached.push_back(from);
                }
            }
        }
    }
    for (std::size_t guard = 0; guard < list.size() && &game.highlighted_mission() != want; ++guard) {
        const Button button = next[static_cast<std::size_t>(&game.highlighted_mission() - list.data())].second;
        REQUIRE(button != nullptr);
        PlayerInput in;
        in.*button = true;
        game.tick(in);
        game.tick({});
    }
    REQUIRE(&game.highlighted_mission() == want);
}

}  // namespace shooter
