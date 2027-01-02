#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>

#include "game/game.hpp"
#include "game/saves.hpp"

/// The player's pilots, settings and mission times, in the same files as the SDL version has them in, so that one goes on
/// where the other left off.
class Keeper {
public:
    /// Reads them. With `keep` off there are none, and nothing is ever written.
    void open(bool keep);
    [[nodiscard]] const shooter::Settings& settings() const { return saved_; }
    [[nodiscard]] const shooter::Roster& roster() const { return pilots_.roster; }
    /// Takes `game` as it is now for saved.
    void follow(const shooter::Game& game);
    /// Writes what has changed since. At the `last` time also what couldn't be written before.
    void keep(shooter::Game& game, bool last);

private:
    void keep_settings(const shooter::Game& game, bool last);
    void keep_pilots(const shooter::Game& game, bool last);
    void keep_attempts(shooter::Game& game, bool last);

    std::filesystem::path dir_;
    shooter::LoadedRoster pilots_;
    std::array<std::uint32_t, shooter::kPilotSlots> seen_{};
    std::array<bool, shooter::kPilotSlots> dirty_{};
    shooter::Settings saved_;
    std::uint32_t settings_seen_ = 0;
    bool settings_dirty_ = false;
    bool can_save_settings_ = false;
    shooter::Settings last_;  // as they were last, with what --full and --graphics asked for. Of those two only a change is kept
    std::string attempts_;  // lines that aren't in the file yet
};
