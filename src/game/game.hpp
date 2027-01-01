#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/attempts.hpp"
#include "game/background.hpp"
#include "game/hangar.hpp"
#include "game/pilot.hpp"
#include "game/settings.hpp"
#include "game/sound.hpp"
#include "game/story.hpp"
#include "game/world.hpp"

namespace shooter {

/// Top-level flow: title menu, pilots, creating a pilot, the hangar, the run, pause, game
/// over, options and controls. Everything here is plain logic driven by PlayerInput, so it is
/// tested without SDL.
/// The slot the loadout moves to from `slot` for a step `dx` or `dy` round the ship.
[[nodiscard]] int loadout_neighbour(int slot, int dx, int dy);

class Game {
public:
    enum class Screen {
        Title,
        Pilots,
        Create,
        Hangar,
        Loadout,
        Cargo,
        Skills,
        Missions,
        Scene,  // people talking, before or after a mission
        Playing,
        Trader,
        Paused,
        GameOver,
        Options,
        Controls,
    };

    /// The lines of the hangar screen, top to bottom.
    enum class HangarRow { Loadout, Cargo, Skills, Paint, Engine, Challenge, Missions, Launch };
    static constexpr int kHangarRows = 8;

    /// The lines of the new-pilot screen, top to bottom.
    enum class CreateRow { Class, Name, Paint, Engine, Create };
    static constexpr int kCreateRows = 5;

    /// Bulk-dismantle rarity buttons under the 8 x 3 cargo grid (Scrap, Standard, Tuned).
    static constexpr int kDismantleButtons = 3;

    /// Summary of the last completed or failed run, shown on the result screen.
    struct RunResult {
        std::uint64_t score = 0;
        int wave = 1;
        int bosses = 0;
        std::int64_t salvage = 0;
        std::int64_t xp = 0;
        std::int64_t xp_bonus = 0;
        int level_before = 1;
        int level_after = 1;
        std::vector<Part> loot;  // parts kept from crates and traders this run
        int lost = 0;            // crate parts dropped because cargo was full
        bool mission_cleared = false;
        const MissionSpec* mission = nullptr;  // what was flown; nothing for the endless run
        MissionState::Loss loss = MissionState::Loss::None;
        int seconds = 0;  // how long a mission that was won took
        bool retried = false;  // it was flown from a later act
        bool bonus = false;    // its bonus was done
        WinResult win;    // what winning it changed on the map
        Charge charge;    // the Board's notice for it
        int rank_before = 0;  // the pilot's place on the Board
        int rank_after = 0;
    };

    /// The name keyboard: the letters of kNameChars, then Delete and Done, in rows of kKeyColumns.
    static constexpr int kKeyColumns = 10;
    static constexpr int kKeyDelete = static_cast<int>(kNameChars.size());
    static constexpr int kKeyDone = kKeyDelete + 1;
    static constexpr int kKeyCount = kKeyDone + 1;
    static_assert(kKeyCount % kKeyColumns == 0, "the name keyboard is a full grid");

    /// What a menu line does when confirmed.
    enum class Action {
        Start,        // title: to the pilots
        OpenOptions,   // title, pause
        OpenControls,  // title, pause
        Quit,         // title: leave the game
        Resume,       // pause
        Restart,      // pause: a new run with the same pilot
        QuitToTitle,  // pause, game over
        Retry,        // game over: the same run or mission again with the same pilot
        RetryAct,     // after a mission that was lost: the same, from the act it had reached
        FlyAgain,     // the same, after a mission that was won
        OpenMissions,  // after a mission: to the mission screen
        ChangePilot,  // game over: to the pilots
        OpenHangar,   // game over: to the same pilot's hangar
        Fullscreen,   // options: toggle
        Rumble,       // options: toggle
        SoundVolume,  // options: the effects, louder or quieter
        MusicVolume,  // options: the same for the music
        Graphics,     // options: how much is drawn, where Options::graphics asks for the line
        Back,         // options, controls
    };

    struct Options {
        std::uint64_t seed = 1;
        std::optional<Hull> start_hull{};  // skip the menus and fly a stock ship, with no pilot
        bool auto_restart = false;       // after game over, restart instead of showing the game-over menu
        const MissionSpec* start_mission = nullptr;  // with start_hull: fly this instead of the endless run
        int start_act = 0;               // and from this act of it, from 0 (for trying out later acts)
        int start_wave = 1;              // first wave of each run (for trying out later waves and bosses)
        Settings settings{};
        Roster roster{};  // the pilots as saved
        bool graphics = false;  // whether the options have a line for Settings::graphics
    };

    explicit Game(const Options& options);

    void tick(const PlayerInput& input);

    /// Pause a run in progress (window lost focus, gamepad unplugged). Does nothing elsewhere,
    /// including the game-over countdown. Returns true if it paused; the caller should then drop
    /// input edges latched this frame, so a press made as the window lost focus can't resume.
    bool pause();

    /// Seconds the game-over screen waits before its menu shows and takes input.
    static constexpr float kGameOverMenuDelay = 0.5f;
    /// Seconds a scene takes no input after it opens, so a button from the flight skips nothing,
    /// and how fast its lines are written out.
    static constexpr float kSceneDelay = 0.4f;
    static constexpr float kSceneCharacters = 70.0f;

    [[nodiscard]] Screen screen() const { return screen_; }
    /// The current run. Valid while playing, paused, on game over, and on options or controls
    /// opened from the pause menu.
    [[nodiscard]] const World& world() const { return *world_; }
    [[nodiscard]] World& world() { return *world_; }
    [[nodiscard]] bool has_world() const { return world_.has_value(); }
    /// How many flights have been started, restarts included.
    [[nodiscard]] std::uint64_t flights() const { return runs_; }
    /// True when the current screen is drawn over the frozen run rather than the menu backdrop.
    [[nodiscard]] bool over_run() const;
    /// Backdrop for the menus.
    [[nodiscard]] const BackgroundSim& menu_background() const { return menu_background_; }
    /// Seconds on the current screen, for menu animation.
    [[nodiscard]] float screen_time() const { return screen_time_; }

    /// The menu lines of the current screen (empty on the pilot screens and in play) and the
    /// highlighted one. On the pilots screen the cursor is the highlighted slot.
    [[nodiscard]] std::span<const Action> menu() const;
    [[nodiscard]] int cursor() const { return cursor_; }

    [[nodiscard]] const Roster& roster() const { return roster_; }
    /// Bumped whenever a slot's pilot changes (created, deleted, upgraded, repainted, salvage
    /// banked), so the platform layer knows to save that slot.
    [[nodiscard]] std::uint32_t pilot_version(int slot) const { return pilot_versions_.at(static_cast<std::size_t>(slot)); }
    /// The pilot in the hangar or flying, if any (a --hull run has none).
    [[nodiscard]] const Pilot* pilot() const;
    [[nodiscard]] std::optional<int> pilot_slot() const { return slot_; }
    /// On the pilots screen: asking whether to delete the highlighted pilot.
    [[nodiscard]] bool deleting() const { return deleting_; }

    /// The pilot being made on the new-pilot screen, its highlighted line, whether the name
    /// keyboard is open and its highlighted key.
    [[nodiscard]] const Pilot& draft() const { return draft_; }
    [[nodiscard]] CreateRow create_row() const { return static_cast<CreateRow>(cursor_); }
    [[nodiscard]] bool naming() const { return naming_; }
    [[nodiscard]] int key() const { return key_; }

    /// On the mission screen: the highlighted mission, open or not.
    [[nodiscard]] const MissionSpec& highlighted_mission() const;
    /// On the scene screen: the line being said (nothing while the pilot is choosing a reply),
    /// the two replies to choose from (the cursor is on one), and the mission it is about.
    [[nodiscard]] const Speech* scene_line() const;
    /// How many characters of it have been said so far.
    [[nodiscard]] std::size_t scene_said() const;
    [[nodiscard]] std::span<const Reply> scene_replies() const;
    /// The last of the scene's lines, for the face the pilot answers to.
    [[nodiscard]] const Speech* scene_last_line() const { return scene_.lines.empty() ? nullptr : &scene_.lines.back(); }
    /// Which part of the scene this is, from 0, and how many it has: a reply and its answer are one.
    [[nodiscard]] std::pair<std::size_t, std::size_t> scene_progress() const {
        return {scene_at_, scene_.lines.size() + (scene_.replies.empty() ? 0 : 1)};
    }
    [[nodiscard]] const MissionSpec* scene_mission() const { return scene_mission_; }
    /// Whether Back leaves for the map, where skipping goes on: to the flight or the debrief.
    [[nodiscard]] bool scene_leaves_for_map() const {
        return after_scene_ == AfterScene::Fly || after_scene_ == AfterScene::Debrief;
    }
    /// The highlighted hangar line (on the hangar screen).
    [[nodiscard]] HangarRow hangar_row() const { return static_cast<HangarRow>(cursor_); }
    /// On the loadout screen: the highlighted slot (the cursor); whether the list of spares
    /// that fit it is open; and the spare highlighted there (nothing while it is closed).
    [[nodiscard]] int loadout_slot() const { return cursor_; }
    [[nodiscard]] bool choosing_spare() const { return choosing_spare_; }
    [[nodiscard]] int spare_line() const { return offer_index_; }
    [[nodiscard]] const Part* offer() const;
    /// On the cargo screen: highlighted cell (0..kMaxSpares-1) or bulk dismantle button (>= kMaxSpares).
    [[nodiscard]] bool on_cargo_dismantle() const { return screen_ == Screen::Cargo && cursor_ >= kMaxSpares; }
    [[nodiscard]] Rarity cargo_dismantle_rarity() const;
    [[nodiscard]] const Part* cargo_part() const;
    /// The slot `part` would be fitted into from the cargo grid (first empty module bay if Module).
    [[nodiscard]] int cargo_install_slot(const Part& part) const;
    /// Where closing the cargo hold returns (Hangar, Loadout, Trader, Paused or Playing).
    [[nodiscard]] Screen cargo_return() const { return cargo_return_; }
    /// On the skills screen: true when the cursor is on the Respec All button below the 3x6 tree.
    [[nodiscard]] bool on_skill_respec() const { return screen_ == Screen::Skills && cursor_ == kClassSkillCount; }
    /// On the skills screen: asking whether to respec, since it costs salvage.
    [[nodiscard]] bool respeccing() const { return respeccing_; }
    /// The loadout was opened from a trader stop: the run waits, and leaving goes back to it.
    [[nodiscard]] bool docked() const { return docked_; }
    /// The pilot's spare parts that fit `slot`, as indices into their spares.
    [[nodiscard]] std::vector<std::size_t> spares_for(int slot) const;
    /// Full summary of the last run, for the result screen.
    [[nodiscard]] const RunResult& last_result() const { return last_result_; }
    /// Parts the last run brought home, for the game-over/result screen.
    [[nodiscard]] int last_parts() const { return last_parts_; }
    /// On the trader screen: the highlighted line: offers, then Hangar, Leave, and (after a boss) End Mission.
    [[nodiscard]] int trader_line() const { return cursor_; }
    [[nodiscard]] int trader_hangar_line() const;
    [[nodiscard]] bool trader_can_extract() const;
    /// Salvage the last run banked, for the game-over/result screen.
    [[nodiscard]] std::int64_t last_salvage() const { return last_salvage_; }
    /// Seconds since the screen last refused a press (a purchase with no salvage or at the cap,
    /// a locked save slot, a full name), for a flash.
    [[nodiscard]] float refused() const { return refused_; }

    [[nodiscard]] const Settings& settings() const { return settings_; }
    /// Bumped on every settings change, so the platform layer knows to apply and save them.
    [[nodiscard]] std::uint32_t settings_version() const { return settings_version_; }
    /// Fullscreen toggled outside the menus (F11): keep the setting in step.
    void set_fullscreen(bool on);

    [[nodiscard]] bool quit_requested() const { return quit_; }

    /// Moves the current run's salvage to its pilot, once per run. The game does this when a
    /// run ends or is left; the platform layer also calls it when the window closes mid-run.
    void bank_salvage(bool extracted = false);

    /// The strongest rumble the run asked for since the last call, if rumble is on.
    [[nodiscard]] std::optional<World::Rumble> take_rumble();

    /// How much one step of a volume is, in percent.
    static constexpr int kSoundStep = 10;
    /// The music that goes with the screen.
    [[nodiscard]] Music music() const;
    /// That, and the sounds the run and the menus asked for since the last call.
    [[nodiscard]] SoundFrame take_sounds();

    /// The mission attempts that have ended since the last call, for the file kept of them.
    [[nodiscard]] std::vector<Attempt> take_attempts() { return std::exchange(attempts_, {}); }

private:
    /// `held` is the input on the confirming tick; buttons held then aren't fresh presses.
    void start_run(const PlayerInput& held, const World::Checkpoint* from = nullptr);
    /// Starts a run of `mission`, or of the endless mode if it is nullptr.
    void launch(const MissionSpec* mission, const PlayerInput& held);
    void open_missions(const PlayerInput& input);
    /// What follows a scene: the flight, the debrief (reading it all again), the map or the
    /// result of the flight just won.
    enum class AfterScene { Fly, Debrief, Map, Result };
    /// Plays `scene` of `mission`'s story, then goes on to `after`.
    void play_scene(const MissionSpec& mission, const Scene& scene, AfterScene after, const PlayerInput& input);
    /// On to what follows the scene, all of it said or the rest skipped.
    void end_scene(const PlayerInput& input);
    void tick_scene(const PlayerInput& input, float dt);
    /// To the mission screen, with `at` highlighted.
    void show_on_map(const MissionSpec& at, const PlayerInput& input);
    void go(Screen screen, const PlayerInput& input, int cursor = 0);
    void confirm(Action action, const PlayerInput& input);
    void back(const PlayerInput& input);
    void tick_pilots(const PlayerInput& input, float dt);
    void begin_create(int slot, const PlayerInput& input);
    void tick_create(const PlayerInput& input, float dt);
    void finish_create(const PlayerInput& input);
    void tick_naming(const PlayerInput& input, float dt);
    void close_naming();
    void tick_hangar(const PlayerInput& input, float dt);
    void tick_loadout(const PlayerInput& input, float dt);
    void tick_cargo(const PlayerInput& input, float dt);
    void tick_skills(const PlayerInput& input, float dt);
    void tick_missions(const PlayerInput& input, float dt);
    void tick_trader(const PlayerInput& input, float dt);
    void tick_spares(Pilot& p, const PlayerInput& input, float dt);
    void close_spares();
    /// Moves parts found so far in the current run into the pilot's spares and records them.
    void stow_run_found();
    /// Opens the 8x3 cargo hold from any screen where a pilot is active.
    void open_cargo(const PlayerInput& input);
    /// Closes the cargo hold back to `cargo_return_` (or flies on when `fly_on` is true).
    void close_cargo(const PlayerInput& input, bool fly_on = false);
    /// From a trader stop to the loadout, the run waiting; the hold's parts join the spares.
    void dock(const PlayerInput& input);
    /// Out of the loadout: flying on, or back to the trader.
    void undock(const PlayerInput& input, bool fly_on);
    /// Ends a trader stop: the ship takes the parts it was refitted with and the run goes on.
    void leave_stop(const PlayerInput& input);
    Pilot* current();
    /// A panel opened or closed, or a fresh screen: held directions wait a full repeat delay
    /// and no refusal flash carries over.
    void fresh_panel();
    void touch(int slot) { ++pilot_versions_.at(static_cast<std::size_t>(slot)); }
    /// Up/down and left/right steps this tick (a tap, or a held stick or key that repeats).
    /// Left/right waits while up/down steps, and a step up or down restarts its repeat.
    [[nodiscard]] std::pair<int, int> nav(const PlayerInput& input, float dt);
    void tick_menu(const PlayerInput& input, float dt);
    /// `volume` is one of the settings.
    void set_graphics(Settings::Graphics graphics);
    void set_volume(int Settings::* volume, int percent);
    /// Does what the input asks for on the current screen.
    void step(const PlayerInput& input);
    /// What of the menus a press can change, to tell from before and after what it did.
    struct MenuState {
        Screen screen = Screen::Title;
        std::array<int, 3> at{};  // the cursor, the key and the spare part
        std::array<bool, 4> open{};  // naming, choosing a spare and the two questions
        const Speech* line = nullptr;
        std::uint32_t settings = 0;
        std::array<std::uint32_t, kPilotSlots> pilots{};
        std::array<int, 3> draft{};
        std::string name;
        std::size_t bought = 0;
        bool operator==(const MenuState&) const = default;
    };
    [[nodiscard]] MenuState menu_state() const;
    /// Asks for the sound of what has changed since `before`.
    void sound_menus(const MenuState& before, const PlayerInput& input);
    [[nodiscard]] bool confirm_pressed(const PlayerInput& input) const;

    Options options_;
    Settings settings_;
    std::uint32_t settings_version_ = 0;
    Roster roster_;
    std::array<std::uint32_t, kPilotSlots> pilot_versions_{};
    std::optional<int> slot_;  // the pilot in the hangar or flying
    Hull run_hull_ = Hull::Lance;  // a run with no pilot (--hull)
    bool deleting_ = false;
    bool respeccing_ = false;
    Pilot draft_;
    int create_slot_ = 0;
    bool trail_chosen_ = false;  // the engine colour was picked, so a class change keeps it
    bool naming_ = false;
    int key_ = 0;
    std::uint64_t names_offered_ = 0;
    int offer_index_ = -1;  // into spares_for(slot) while choosing a spare
    bool choosing_spare_ = false;
    bool docked_ = false;
    int last_parts_ = 0;
    int kept_ = 0;  // parts bought or stowed while docked this run, already in the spares
    std::vector<Part> run_loot_;  // parts kept during the current run (bought or stowed while docked)
    std::int64_t last_salvage_ = 0;
    RunResult last_result_;
    std::vector<Attempt> attempts_;  // not taken yet
    bool banked_ = true;  // the current run's salvage is with its pilot (or there is no run)
    float refused_ = 1e9f;
    Screen screen_ = Screen::Title;
    Screen return_to_ = Screen::Title;     // where Back leaves options and controls
    Screen cargo_return_ = Screen::Hangar;  // where Back or the Cargo key leaves the cargo hold
    int cargo_return_cursor_ = 0;
    int skill_branch_ = 0;                  // remembered branch column when stepping onto Respec
    const MissionSpec* mission_ = nullptr;  // what the current or last run flew; nothing for endless
    const MissionSpec* scene_mission_ = nullptr;
    Scene scene_;
    AfterScene after_scene_ = AfterScene::Map;
    std::size_t scene_at_ = 0;             // which line; past the last one it is the reply's turn
    const Speech* scene_answer_ = nullptr;  // what the chosen reply got back
    std::optional<World> world_;
    BackgroundSim menu_background_;
    SoundQueue menu_sounds_;
    PlayerInput prev_;
    float screen_time_ = 0.0f;
    float since_run_ = 0.0f;  // seconds since the last run was over
    float repeat_x_ = 0.0f;  // left and right
    float repeat_y_ = 0.0f;  // up and down
    int cursor_ = 0;
    std::uint64_t runs_ = 0;
    bool armed_ = false;  // fire must be released once on a screen before it can confirm
    bool quit_ = false;
};

[[nodiscard]] std::string action_label(Game::Action action, const Settings& settings);

}  // namespace shooter
