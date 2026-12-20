#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/background.hpp"
#include "game/hangar.hpp"
#include "game/settings.hpp"
#include "game/world.hpp"

namespace shooter {

/// Top-level flow: title menu, ship select, the run, pause, game over, options and controls.
/// Everything here is plain logic driven by PlayerInput, so it is tested without SDL.
class Game {
public:
    enum class Screen { Title, Select, Hangar, Playing, Paused, GameOver, Options, Controls };

    /// The lines of the hangar screen, top to bottom.
    enum class HangarRow { Speed, Armour, Firepower, Special, Paint, Engine, Launch };
    static constexpr int kHangarRows = 7;

    /// What a menu line does when confirmed.
    enum class Action {
        Start,        // title: to ship select
        OpenOptions,   // title, pause
        OpenControls,  // title, pause
        Quit,         // title: leave the game
        Resume,       // pause
        Restart,      // pause: a new run with the same hull
        QuitToTitle,  // pause, game over
        Retry,        // game over: a new run with the same hull
        ChangeHull,   // game over: to ship select
        OpenHangar,   // game over: to the hangar with the same hull
        Fullscreen,   // options: toggle
        Rumble,       // options: toggle
        Back,         // options, controls
    };

    struct Options {
        std::uint64_t seed = 1;
        std::optional<Hull> start_hull{};  // skip the menus and start straight away
        bool auto_restart = false;       // after game over, restart instead of showing the game-over menu
        int start_wave = 1;              // first wave of each run (for trying out later waves and bosses)
        Settings settings{};
        Profile profile{};  // the hangar as saved; menu-driven runs fly the selected hull's outfit
    };

    explicit Game(const Options& options);

    void tick(const PlayerInput& input);

    /// Pause a run in progress (window lost focus, gamepad unplugged). Does nothing elsewhere,
    /// including the game-over countdown. Returns true if it paused; the caller should then drop
    /// input edges latched this frame, so a press made as the window lost focus can't resume.
    bool pause();

    /// Seconds the game-over screen waits before its menu shows and takes input.
    static constexpr float kGameOverMenuDelay = 0.5f;

    [[nodiscard]] Screen screen() const { return screen_; }
    [[nodiscard]] Hull selected() const { return selected_; }
    /// The current run. Valid while playing, paused, on game over, and on options or controls
    /// opened from the pause menu.
    [[nodiscard]] const World& world() const { return *world_; }
    [[nodiscard]] World& world() { return *world_; }
    [[nodiscard]] bool has_world() const { return world_.has_value(); }
    /// True when the current screen is drawn over the frozen run rather than the menu backdrop.
    [[nodiscard]] bool over_run() const;
    /// Backdrop for the menus.
    [[nodiscard]] const BackgroundSim& menu_background() const { return menu_background_; }
    /// Seconds on the current screen, for menu animation.
    [[nodiscard]] float screen_time() const { return screen_time_; }

    /// The menu lines of the current screen (empty on Select and Playing) and the highlighted one.
    [[nodiscard]] std::span<const Action> menu() const;
    [[nodiscard]] int cursor() const { return cursor_; }

    /// The highlighted hangar line (on the hangar screen).
    [[nodiscard]] HangarRow hangar_row() const { return static_cast<HangarRow>(cursor_); }
    [[nodiscard]] const Profile& profile() const { return profile_; }
    /// Bumped on every hangar change (an upgrade, paint, salvage banked), so the platform layer
    /// knows to save it.
    [[nodiscard]] std::uint32_t profile_version() const { return profile_version_; }
    /// Salvage the last run banked, for the game-over screen.
    [[nodiscard]] std::int64_t last_salvage() const { return last_salvage_; }
    /// Seconds since the hangar last refused a purchase (no salvage, or at the cap), for a flash.
    [[nodiscard]] float hangar_refused() const { return hangar_refused_; }

    [[nodiscard]] const Settings& settings() const { return settings_; }
    /// Bumped on every settings change, so the platform layer knows to apply and save them.
    [[nodiscard]] std::uint32_t settings_version() const { return settings_version_; }
    /// Fullscreen toggled outside the menus (F11): keep the setting in step.
    void set_fullscreen(bool on);

    [[nodiscard]] bool quit_requested() const { return quit_; }

    /// Moves the current run's salvage into the profile, once per run. The game does this when
    /// a run ends or is left; the platform layer also calls it when the window closes mid-run.
    void bank_salvage();

    /// The strongest rumble the run asked for since the last call, if rumble is on.
    [[nodiscard]] std::optional<World::Rumble> take_rumble();

private:
    /// `held` is the input on the confirming tick; buttons held then aren't fresh presses.
    void start_run(Hull hull, const PlayerInput& held);
    void go(Screen screen, const PlayerInput& input, int cursor = 0);
    void confirm(Action action, const PlayerInput& input);
    void back(const PlayerInput& input);
    void tick_select(const PlayerInput& input, float dt);
    void tick_hangar(const PlayerInput& input, float dt);
    void tick_menu(const PlayerInput& input, float dt);
    [[nodiscard]] bool confirm_pressed(const PlayerInput& input) const;

    Options options_;
    Settings settings_;
    std::uint32_t settings_version_ = 0;
    Profile profile_;
    std::uint32_t profile_version_ = 0;
    std::int64_t last_salvage_ = 0;
    bool banked_ = true;  // the current run's salvage is in the profile (or there is no run)
    float hangar_refused_ = 1e9f;
    Screen screen_ = Screen::Title;
    Screen return_to_ = Screen::Title;  // where Back leaves options and controls
    Hull selected_ = Hull::Lance;
    std::optional<World> world_;
    BackgroundSim menu_background_;
    PlayerInput prev_;
    float screen_time_ = 0.0f;
    float repeat_x_ = 0.0f;  // ship select and the hangar
    float repeat_y_ = 0.0f;  // menu lines
    int cursor_ = 0;
    std::uint64_t runs_ = 0;
    bool armed_ = false;  // fire must be released once on a screen before it can confirm
    bool quit_ = false;
};

[[nodiscard]] std::string_view action_label(Game::Action action, const Settings& settings);

}  // namespace shooter
