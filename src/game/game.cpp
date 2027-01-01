#include "game/game.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <utility>

namespace shooter {

namespace {

constexpr float kRepeatDelay = 0.25f;  // seconds between steps while a stick or key is held
constexpr float kStickThreshold = 0.5f;

using enum Game::Action;
constexpr std::array kTitleMenu{Start, OpenOptions, OpenControls, Quit};
constexpr std::array kPauseMenu{Resume, Restart, OpenOptions, OpenControls, QuitToTitle};
constexpr std::array kGameOverMenu{Retry, OpenHangar, ChangePilot, QuitToTitle};
constexpr std::array kMissionWonMenu{OpenMissions, FlyAgain, OpenHangar, QuitToTitle};
constexpr std::array kMissionLostMenu{Retry, OpenMissions, OpenHangar, QuitToTitle};
constexpr std::array kActLostMenu{RetryAct, Restart, OpenMissions, OpenHangar, QuitToTitle};
constexpr std::array kOptionsMenu{Fullscreen, Rumble, SoundVolume, MusicVolume, Back};
constexpr std::array kOptionsMenu3d{Fullscreen, Graphics, Rumble, SoundVolume, MusicVolume, Back};
constexpr std::array kControlsMenu{Back};

std::string volume_label(std::string_view what, int percent) {
    return percent > 0 ? std::format("{}: {}%", what, percent) : std::format("{}: OFF", what);
}

/// The setting a line of the options turns up and down.
int Settings::* volume_of(Game::Action line) { return line == MusicVolume ? &Settings::music : &Settings::sound; }

int axis_step(float v) { return v > kStickThreshold ? 1 : (v < -kStickThreshold ? -1 : 0); }

/// -1, 0 or +1 along one axis: a tap steps at once, a held stick or key steps, then repeats.
int nav_step(int tapped, float now, float before, float& repeat_timer, float dt) {
    const int step = axis_step(now);
    if (tapped != 0 || (step != 0 && step != axis_step(before))) {
        repeat_timer = kRepeatDelay;  // fresh press: move at once
        return tapped != 0 ? tapped : step;
    }
    if (step != 0 && (repeat_timer -= dt) <= 0.0f) {
        repeat_timer = kRepeatDelay;  // held: repeat
        return step;
    }
    return 0;
}

template <std::size_t N>
int index_of(const std::array<Game::Action, N>& menu, Game::Action action) {
    for (std::size_t i = 0; i < N; ++i) {
        if (menu[i] == action) {
            return static_cast<int>(i);
        }
    }
    return 0;
}

}  // namespace

std::string action_label(Game::Action action, const Settings& settings) {
    switch (action) {
        case Start: return "START";
        case OpenOptions: return "OPTIONS";
        case OpenControls: return "CONTROLS";
        case Quit: return "QUIT";
        case Resume: return "RESUME";
        case Restart: return "RESTART";
        case QuitToTitle: return "QUIT TO TITLE";
        case Retry: return "RETRY";
        case RetryAct: return "RETRY THIS ACT";
        case FlyAgain: return "FLY AGAIN";
        case OpenMissions: return "MISSIONS";
        case ChangePilot: return "CHANGE PILOT";
        case OpenHangar: return "HANGAR";
        case Fullscreen: return settings.fullscreen ? "FULLSCREEN: ON" : "FULLSCREEN: OFF";
        case Rumble: return settings.rumble ? "RUMBLE: ON" : "RUMBLE: OFF";
        case SoundVolume: return volume_label("EFFECTS", settings.sound);
        case MusicVolume: return volume_label("MUSIC", settings.music);
        case Graphics:
            switch (settings.graphics) {
                case Settings::Graphics::Low: return "GRAPHICS: LOW";
                case Settings::Graphics::Medium: return "GRAPHICS: MEDIUM";
                case Settings::Graphics::High: return "GRAPHICS: HIGH";
            }
            return "";
        case Back: return "BACK";
    }
    return "";
}

Game::Game(const Options& options)
    : options_(options), settings_(options.settings), roster_(options.roster), menu_background_(options.seed) {
    for (std::size_t i = 0; i < roster_.pilots.size(); ++i) {
        if (roster_.locked[i]) {
            roster_.pilots[i].reset();  // a locked slot is never flown or saved
        }
    }
    if (options_.start_hull) {
        run_hull_ = *options_.start_hull;
        launch(options_.start_mission, {});
    }
}

const Pilot* Game::pilot() const {
    return slot_ ? (roster_.pilots[static_cast<std::size_t>(*slot_)] ? &*roster_.pilots[static_cast<std::size_t>(*slot_)] : nullptr)
                 : nullptr;
}

Pilot* Game::current() { return const_cast<Pilot*>(std::as_const(*this).pilot()); }

std::span<const Game::Action> Game::menu() const {
    switch (screen_) {
        case Screen::Title: return kTitleMenu;
        case Screen::Paused: return kPauseMenu;
        case Screen::GameOver:
            if (mission_ != nullptr && pilot() != nullptr) {
                if (last_result_.mission_cleared) {
                    return kMissionWonMenu;
                }
                return world_ && world_->checkpoint() ? std::span<const Action>(kActLostMenu)
                                                      : std::span<const Action>(kMissionLostMenu);
            }
            return kGameOverMenu;
        case Screen::Options: return options_.graphics ? std::span<const Action>(kOptionsMenu3d) : std::span<const Action>(kOptionsMenu);
        case Screen::Controls: return kControlsMenu;
        case Screen::Pilots:
        case Screen::Create:
        case Screen::Hangar:
        case Screen::Loadout:
        case Screen::Cargo:
        case Screen::Skills:
        case Screen::Missions:
        case Screen::Scene:
        case Screen::Playing:
        case Screen::Trader: break;
    }
    return {};
}

bool Game::over_run() const {
    switch (screen_) {
        case Screen::Playing:
        case Screen::Trader:
        case Screen::Paused:
        case Screen::GameOver: return has_world();
        case Screen::Options:
        case Screen::Controls: return return_to_ == Screen::Paused && has_world();
        case Screen::Title:
        case Screen::Pilots:
        case Screen::Create:
        case Screen::Hangar:
        case Screen::Loadout:
        case Screen::Skills:
        case Screen::Missions:
        case Screen::Scene: break;
        case Screen::Cargo:
            return has_world() &&
                   (cargo_return_ == Screen::Playing || cargo_return_ == Screen::Paused ||
                    cargo_return_ == Screen::Trader || docked_);
    }
    return false;
}

void Game::bank_salvage(bool extracted) {
    if (banked_ || !world_) {
        return;
    }
    banked_ = true;
    last_salvage_ = world_->salvage();
    last_parts_ = 0;
    last_result_ = {};
    last_result_.score = world_->score();
    last_result_.wave = world_->wave().number;
    last_result_.bosses = world_->bosses_defeated();
    last_result_.salvage = last_salvage_;
    // A mission is cleared by its own objective, and pays its bonus as it is won.
    const auto& mission = world_->mission();
    std::int64_t bonus_xp = 0;
    std::int64_t gained_xp = world_->xp();
    if (mission) {
        last_result_.mission = mission->spec;
        last_result_.loss = mission->loss;
        last_result_.retried = mission->retried;
        last_result_.mission_cleared = world_->mission_won();
        bonus_xp = world_->mission_won() ? mission->spec->xp : 0;
        if (world_->mission_won()) {
            last_result_.seconds = std::clamp(mission->seconds, 1, kMaxBestSeconds);
            last_result_.bonus = mission->bonus_won;
        }
    } else {
        last_result_.mission_cleared = extracted || world_->bosses_defeated() > 0;
        bonus_xp = mission_xp_bonus(world_->bosses_defeated(), extracted);
        gained_xp += bonus_xp;
    }
    last_result_.xp = gained_xp;
    last_result_.xp_bonus = bonus_xp;
    if (Pilot* p = current(); p != nullptr) {
        last_result_.level_before = p->level();
        p->xp = std::min(p->xp + gained_xp, kMaxPilotXp);
        last_result_.level_after = p->level();
        add_salvage(p->salvage, last_salvage_);
        const bool won = mission && world_->mission_won();
        last_result_.rank_before = board_rank(p->missions);
        if (won) {
            last_result_.win = record_win(p->missions, *mission->spec,
                                          {.score = last_result_.score,
                                           .seconds = last_result_.seconds,
                                           .from_start = !mission->retried,
                                           .bonus = mission->bonus_won});
        }
        last_result_.rank_after = board_rank(p->missions);
        const auto& found = world_->found();
        const int stowed = stow_parts(p->spares, found);
        last_result_.loot = run_loot_;
        for (int i = 0; i < stowed; ++i) {
            last_result_.loot.push_back(found[static_cast<std::size_t>(i)]);
        }
        last_result_.lost = static_cast<int>(found.size()) - stowed + world_->parts_left_behind();
        last_parts_ = kept_ + stowed;  // parts bought or stowed while docked were saved then
        if (mission) {
            const bool decided = mission->outcome != MissionState::Outcome::Flying;
            attempts_.push_back({.pilot = p->name,
                                 .hull = p->hull,
                                 .level = last_result_.level_before,
                                 .mission = mission->spec->id,
                                 .won = won,
                                 .loss = mission->loss,
                                 .seconds = decided ? mission->seconds : static_cast<int>(world_->run_time()),
                                 .wave = last_result_.wave,
                                 .act = mission->first_act + 1});
            FlightReport flight{.hull_hits = mission->hull_hits, .hull_left = mission->hull_left, .loss = mission->loss};
            if (const MissionRecord* r = won ? find_record(p->missions, mission->spec->id) : nullptr) {
                flight.wins = r->wins;
            }
            last_result_.charge = mission_charge(*mission->spec, flight);
            p->bounty = std::min(p->bounty + last_result_.charge.amount, kMaxBounty);
        }
        if (last_salvage_ > 0 || stowed > 0 || gained_xp > 0 || won || last_result_.charge.amount > 0) {
            touch(*slot_);
        }
    }
}

const MissionSpec& Game::highlighted_mission() const {
    const auto list = missions();
    const int last = static_cast<int>(list.size()) - 1;
    return list[static_cast<std::size_t>(std::clamp(screen_ == Screen::Missions ? cursor_ : 0, 0, last))];
}

void Game::launch(const MissionSpec* mission, const PlayerInput& held) {
    mission_ = mission;
    start_run(held);
}

void Game::open_missions(const PlayerInput& input) {
    // On what the last flight opened, or else what it flew; and with neither, on what is next.
    const MissionSpec* at = mission_;
    if (at != nullptr && last_result_.mission == at && !last_result_.win.opened.empty()) {
        at = last_result_.win.opened.front();
    }
    const Pilot* p = pilot();
    if (at != nullptr) {
        show_on_map(*at, input);
    } else {
        go(Screen::Missions, input, p != nullptr ? next_mission(p->missions) : 0);
    }
}

void Game::show_on_map(const MissionSpec& at, const PlayerInput& input) {
    const auto it = std::ranges::find(missions(), at.id, &MissionSpec::id);
    go(Screen::Missions, input, it != missions().end() ? static_cast<int>(it - missions().begin()) : 0);
}

const Speech* Game::scene_line() const {
    if (screen_ != Screen::Scene) {
        return nullptr;
    }
    return scene_answer_ != nullptr ? scene_answer_ : (scene_at_ < scene_.lines.size() ? &scene_.lines[scene_at_] : nullptr);
}

std::size_t Game::scene_said() const {
    const Speech* line = scene_line();
    return line != nullptr ? std::min(static_cast<std::size_t>(screen_time_ * kSceneCharacters), line->text.size()) : 0;
}

std::span<const Reply> Game::scene_replies() const {
    return screen_ == Screen::Scene && scene_line() == nullptr ? scene_.replies : std::span<const Reply>{};
}

void Game::play_scene(const MissionSpec& mission, const Scene& scene, AfterScene after, const PlayerInput& input) {
    scene_mission_ = &mission;
    scene_ = scene;
    after_scene_ = after;
    scene_at_ = 0;
    scene_answer_ = nullptr;
    go(Screen::Scene, input);
}

void Game::end_scene(const PlayerInput& input) {
    switch (after_scene_) {
        case AfterScene::Fly: launch(scene_mission_, input); break;
        case AfterScene::Debrief: play_scene(*scene_mission_, find_story(scene_mission_->id)->debrief, AfterScene::Map, input); break;
        case AfterScene::Map: show_on_map(*scene_mission_, input); break;
        case AfterScene::Result: go(Screen::GameOver, input); break;
    }
}

void Game::tick_scene(const PlayerInput& input, float dt) {
    if (scene_at_ == 0 && scene_answer_ == nullptr && screen_time_ < kSceneDelay) {
        return;
    }
    if (input.back_pressed) {
        back(input);
        return;
    }
    if (input.start_pressed || input.bomb_pressed) {  // skip the rest
        end_scene(input);
        return;
    }
    const Speech* line = scene_line();
    if (line == nullptr) {
        const int count = static_cast<int>(scene_.replies.size());
        if (const int dy = nav(input, dt).second; dy != 0) {
            cursor_ = (cursor_ + dy + count) % count;
        }
    }
    if (!confirm_pressed(input)) {
        return;
    }
    if (line != nullptr && scene_said() < line->text.size()) {
        screen_time_ = 1e6f;  // the first press finishes the line, the next goes on
        return;
    }
    if (line == nullptr) {
        scene_answer_ = &scene_.replies[static_cast<std::size_t>(cursor_)].answer;
    } else if (scene_answer_ != nullptr || (++scene_at_ >= scene_.lines.size() && scene_.replies.empty())) {
        end_scene(input);
        return;
    }
    screen_time_ = 0.0f;
}

void Game::start_run(const PlayerInput& held, const World::Checkpoint* from) {
    bank_salvage();  // a restart keeps what the abandoned run collected
    const std::optional<World::Checkpoint> act = from != nullptr ? std::optional(*from) : std::nullopt;  // the old run goes with it
    const Pilot* p = pilot();
    const Hull hull = p != nullptr ? p->hull : run_hull_;
    // Each run gets its own seed so consecutive runs differ, but the sequence is reproducible.
    world_.emplace(hull, options_.seed + runs_ * 7919U, mission_ != nullptr ? 1 : options_.start_wave,
                   p != nullptr ? p->outfit : stock_outfit(hull),
                   p != nullptr ? p->skills : SkillRanks{},
                   p != nullptr ? p->xp : std::int64_t{0});
    banked_ = false;
    kept_ = 0;
    run_loot_.clear();
    docked_ = false;
    world_->set_auto_restart(options_.auto_restart);
    if (p != nullptr) {
        world_->set_challenge(p->challenge);
        world_->set_cargo_room(kMaxSpares - static_cast<int>(p->spares.size()));
        world_->set_loot(!options_.auto_restart);
    }
    if (mission_ != nullptr) {
        if (act) {
            world_->resume_mission(*mission_, *act);
        } else if (options_.start_act > 0 && p == nullptr && mission_ == options_.start_mission) {
            world_->resume_mission(*mission_, {.act = options_.start_act});
        } else {
            world_->begin_mission(*mission_);
        }
    }
    world_->hold_buttons(held);  // the confirming press must not also shoot, bomb or use the special
    ++runs_;
    go(Screen::Playing, held);
}

void Game::go(Screen screen, const PlayerInput& input, int cursor) {
    screen_ = screen;
    screen_time_ = 0.0f;
    cursor_ = cursor;
    // A fire button still held must be released before it confirms on the new screen, and a
    // direction still held waits a full repeat delay before it steps.
    armed_ = !input.fire;
    deleting_ = false;
    respeccing_ = false;
    naming_ = false;
    offer_index_ = -1;
    choosing_spare_ = false;
    fresh_panel();
}

void Game::fresh_panel() {
    repeat_x_ = repeat_y_ = kRepeatDelay;
    refused_ = 1e9f;  // a refusal's red flash never follows onto another screen, panel or line
}

bool Game::pause() {
    if (screen_ != Screen::Playing || !world_ || world_->ending()) {
        return false;
    }
    go(Screen::Paused, prev_);
    armed_ = false;  // fire must be released (or pressed afresh) before it can confirm Resume
    return true;
}

void Game::set_fullscreen(bool on) {
    if (settings_.fullscreen != on) {
        settings_.fullscreen = on;
        ++settings_version_;
    }
}

void Game::set_graphics(Settings::Graphics graphics) {
    if (settings_.graphics != graphics) {
        settings_.graphics = graphics;
        ++settings_version_;
    }
}

void Game::set_volume(int Settings::* volume, int percent) {
    percent = std::clamp(percent, 0, 100);
    if (settings_.*volume != percent) {
        settings_.*volume = percent;
        ++settings_version_;
    }
}

std::optional<World::Rumble> Game::take_rumble() {
    if (!world_) {
        return std::nullopt;
    }
    auto r = world_->take_rumble();  // always drained, so turning rumble on never plays a stale one
    return settings_.rumble ? r : std::nullopt;
}

bool Game::confirm_pressed(const PlayerInput& input) const {
    const bool fire = armed_ && (input.fire_pressed || (input.fire && !prev_.fire));
    // A gamepad's Start also confirms on the screens before and after a run, but never a delete:
    // only fire answers that. (The new-pilot screen and the hangar handle Start themselves.)
    const bool start = input.start_pressed && (screen_ == Screen::Title || (screen_ == Screen::Pilots && !deleting_) ||
                                               screen_ == Screen::GameOver);
    return fire || start;
}

void Game::confirm(Action action, const PlayerInput& input) {
    switch (action) {
        case Start: go(Screen::Pilots, input, slot_.value_or(0)); break;
        case OpenOptions:
        case OpenControls:
            return_to_ = screen_;
            go(action == OpenOptions ? Screen::Options : Screen::Controls, input);
            break;
        case Quit: quit_ = true; break;
        case Resume:
            world_->hold_buttons(input);  // nor the one that resumes
            go(Screen::Playing, input);
            break;
        case Restart:
        case Retry:
        case FlyAgain: start_run(input); break;
        case RetryAct: start_run(input, world_ && world_->checkpoint() ? &*world_->checkpoint() : nullptr); break;
        case OpenMissions:
            bank_salvage();
            world_.reset();
            open_missions(input);
            break;
        case QuitToTitle:
            bank_salvage();  // quitting mid-run keeps what was collected
            world_.reset();
            go(Screen::Title, input);
            break;
        case ChangePilot:
            bank_salvage();  // already banked at game over; kept in case these reach the pause menu
            world_.reset();
            go(Screen::Pilots, input, slot_.value_or(0));
            break;
        case OpenHangar:
            bank_salvage();
            world_.reset();
            if (pilot() != nullptr) {
                go(Screen::Hangar, input,
                   static_cast<int>(mission_ != nullptr ? HangarRow::Missions : HangarRow::Launch));
            } else {
                go(Screen::Pilots, input);  // a run with no pilot has no hangar
            }
            break;
        case Fullscreen:
            settings_.fullscreen = !settings_.fullscreen;
            ++settings_version_;
            break;
        case Rumble:
            settings_.rumble = !settings_.rumble;
            ++settings_version_;
            break;
        case SoundVolume:
        case MusicVolume: {
            const auto volume = volume_of(action);
            set_volume(volume, settings_.*volume < 100 ? settings_.*volume + kSoundStep : 0);
            break;
        }
        case Graphics: set_graphics(static_cast<Settings::Graphics>((static_cast<int>(settings_.graphics) + 1) % 3)); break;
        case Back: back(input); break;
    }
}

void Game::back(const PlayerInput& input) {
    switch (screen_) {
        case Screen::Title: cursor_ = index_of(kTitleMenu, Quit); break;  // confirm then quits
        case Screen::Pilots: go(Screen::Title, input); break;
        case Screen::Create: go(Screen::Pilots, input, create_slot_); break;
        case Screen::Hangar: go(Screen::Pilots, input, slot_.value_or(0)); break;
        case Screen::Loadout:
            if (docked_) {
                undock(input, false);  // back to the trader, the run still waiting
            } else {
                go(Screen::Hangar, input, static_cast<int>(HangarRow::Loadout));
            }
            break;
        case Screen::Cargo: close_cargo(input, false); break;
        case Screen::Skills: go(Screen::Hangar, input, static_cast<int>(HangarRow::Skills)); break;
        case Screen::Missions: go(Screen::Hangar, input, static_cast<int>(HangarRow::Missions)); break;
        case Screen::Scene:
            if (after_scene_ == AfterScene::Result) {
                end_scene(input);
            } else {
                show_on_map(*scene_mission_, input);
            }
            break;
        case Screen::Paused: confirm(Resume, input); break;
        case Screen::GameOver: cursor_ = static_cast<int>(menu().size()) - 1; break;  // Quit to title
        case Screen::Options:
        case Screen::Controls: {
            const Action from = screen_ == Screen::Options ? OpenOptions : OpenControls;
            const Screen to = return_to_;
            go(to, input, to == Screen::Paused ? index_of(kPauseMenu, from) : index_of(kTitleMenu, from));
            break;
        }
        case Screen::Playing:
        case Screen::Trader: break;  // the trader leaves on its own lines
    }
}

std::pair<int, int> Game::nav(const PlayerInput& input, float dt) {
    const bool sideways = std::abs(input.move.x) > std::abs(input.move.y);
    const int tapped_y = input.down_pressed ? 1 : (input.up_pressed ? -1 : 0);
    const int dy = nav_step(tapped_y, sideways ? 0.0f : input.move.y, prev_.move.y, repeat_y_, dt);
    if (dy != 0) {
        repeat_x_ = kRepeatDelay;  // a held left or right waits a full delay on the new line
        return {0, dy};
    }
    const int tapped_x = input.right_pressed ? 1 : (input.left_pressed ? -1 : 0);
    return {nav_step(tapped_x, sideways ? input.move.x : 0.0f, prev_.move.x, repeat_x_, dt), 0};
}

void Game::tick_pilots(const PlayerInput& input, float dt) {
    refused_ += dt;
    const auto slot = static_cast<std::size_t>(cursor_);
    if (deleting_) {
        if (input.back_pressed) {
            deleting_ = false;  // keep the pilot
            fresh_panel();
        } else if (confirm_pressed(input)) {
            roster_.pilots[slot].reset();
            touch(cursor_);
            if (slot_ == cursor_) {
                slot_.reset();
            }
            deleting_ = false;
            fresh_panel();
        }
        return;
    }
    if (input.back_pressed) {
        back(input);
        return;
    }
    if (const int dy = nav(input, dt).second; dy != 0) {
        cursor_ = (cursor_ + dy + kPilotSlots) % kPilotSlots;
        refused_ = 1e9f;  // the locked slot's flash stays with it
        return;
    }
    const bool has_pilot = roster_.pilots[slot].has_value();
    if (input.bomb_pressed && has_pilot) {
        deleting_ = true;  // fire held now isn't a fresh press, so it can't answer at once
        fresh_panel();
        return;
    }
    if (!confirm_pressed(input)) {
        return;
    }
    if (roster_.locked[slot]) {
        refused_ = 0.0f;  // a save that couldn't be read is never flown or replaced
    } else if (has_pilot) {
        slot_ = cursor_;
        mission_ = nullptr;  // the mission list opens at the top for each pilot
        go(Screen::Hangar, input, static_cast<int>(HangarRow::Launch));
    } else {
        begin_create(cursor_, input);
    }
}

void Game::begin_create(int slot, const PlayerInput& input) {
    create_slot_ = slot;
    draft_ = new_pilot(Hull::Lance, suggested_name(options_.seed + names_offered_++));
    trail_chosen_ = false;
    go(Screen::Create, input, static_cast<int>(CreateRow::Class));
}

void Game::finish_create(const PlayerInput& input) {
    const auto slot = static_cast<std::size_t>(create_slot_);
    if (roster_.locked[slot] || roster_.pilots[slot]) {
        go(Screen::Pilots, input, create_slot_);  // never replaces a pilot or a locked file
        return;
    }
    roster_.pilots[slot] = draft_;
    touch(create_slot_);
    slot_ = create_slot_;
    mission_ = nullptr;
    go(Screen::Hangar, input, static_cast<int>(HangarRow::Launch));
}

void Game::tick_create(const PlayerInput& input, float dt) {
    refused_ += dt;
    if (naming_) {
        tick_naming(input, dt);
        return;
    }
    if (input.back_pressed) {
        back(input);
        return;
    }
    if (input.start_pressed) {
        finish_create(input);  // Start creates from any line
        return;
    }
    auto [dx, dy] = nav(input, dt);
    if (dy != 0) {
        cursor_ = (cursor_ + dy + kCreateRows) % kCreateRows;
    }
    const bool confirmed = confirm_pressed(input);
    const CreateRow row = create_row();
    if (confirmed && row == CreateRow::Create) {
        finish_create(input);
        return;
    }
    if (confirmed && row == CreateRow::Name) {
        naming_ = true;
        key_ = 0;
        fresh_panel();
        return;
    }
    if (confirmed) {
        dx = 1;  // confirm steps to the next class, paint or engine colour
    }
    if (dx == 0) {
        return;  // only passing over a line changes nothing on it
    }
    switch (row) {
        case CreateRow::Class: {
            const Hull before = draft_.hull;
            draft_.hull = static_cast<Hull>((static_cast<int>(before) + dx + 3) % 3);
            if (!trail_chosen_) {
                draft_.outfit.trail = stock_outfit(draft_.hull).trail;  // each class's own engine colour
            }
            break;
        }
        case CreateRow::Paint: {
            const int n = static_cast<int>(kPaints.size());
            draft_.outfit.paint = (draft_.outfit.paint + dx + n) % n;
            break;
        }
        case CreateRow::Engine: {
            const int n = static_cast<int>(kTrails.size());
            draft_.outfit.trail = (draft_.outfit.trail + dx + n) % n;
            trail_chosen_ = true;  // the player's pick now stays through class changes
            break;
        }
        case CreateRow::Name:
        case CreateRow::Create: break;
    }
}

void Game::close_naming() {
    naming_ = false;
    fresh_panel();
    draft_.name = clean_name(draft_.name);
    if (draft_.name.empty()) {
        draft_.name = suggested_name(options_.seed + names_offered_++);
    }
}

void Game::tick_naming(const PlayerInput& input, float dt) {
    if (input.back_pressed) {
        if (draft_.name.empty()) {
            close_naming();
        } else {
            draft_.name.pop_back();  // Back rubs out a letter
        }
        return;
    }
    if (input.start_pressed) {
        close_naming();
        return;
    }
    constexpr int kRows = kKeyCount / kKeyColumns;
    const auto [dx, dy] = nav(input, dt);
    int row = key_ / kKeyColumns;
    int col = key_ % kKeyColumns;
    row = (row + dy + kRows) % kRows;
    col = (col + dx + kKeyColumns) % kKeyColumns;
    key_ = row * kKeyColumns + col;
    if (!confirm_pressed(input)) {
        return;
    }
    if (key_ == kKeyDone) {
        close_naming();
    } else if (key_ == kKeyDelete) {
        if (!draft_.name.empty()) {
            draft_.name.pop_back();
        }
    } else if (draft_.name.size() < kMaxNameLength) {
        draft_.name += kNameChars[static_cast<std::size_t>(key_)];
    } else {
        refused_ = 0.0f;  // the name is full
    }
}

void Game::tick_hangar(const PlayerInput& input, float dt) {
    refused_ += dt;
    Pilot* p = current();
    if (input.back_pressed || p == nullptr) {
        back(input);
        return;
    }
    if (input.start_pressed) {
        launch(nullptr, input);  // Start launches the endless run from any line
        return;
    }
    // Up and down pick a line; left and right change it, repeating while held.
    auto [dx, dy] = nav(input, dt);
    if (dy != 0) {
        cursor_ = (cursor_ + dy + kHangarRows) % kHangarRows;
    }
    const bool confirmed = confirm_pressed(input);
    const HangarRow row = hangar_row();
    if (confirmed && row == HangarRow::Launch) {
        launch(nullptr, input);
        return;
    }
    if (confirmed && row == HangarRow::Missions) {
        open_missions(input);
        return;
    }
    if (confirmed && row == HangarRow::Loadout) {
        go(Screen::Loadout, input, 0);
        return;
    }
    if (confirmed && row == HangarRow::Cargo) {
        open_cargo(input);
        return;
    }
    if (confirmed && row == HangarRow::Skills) {
        skill_branch_ = 0;
        go(Screen::Skills, input, 0);
        return;
    }
    if (confirmed) {
        dx = 1;  // confirm steps to the next paint, engine colour or challenge
    }
    if (dx == 0) {
        return;
    }
    Outfit& outfit = p->outfit;
    switch (row) {
        case HangarRow::Paint: {
            const int n = static_cast<int>(kPaints.size());
            outfit.paint = (outfit.paint + dx + n) % n;
            touch(*slot_);
            break;
        }
        case HangarRow::Engine: {
            const int n = static_cast<int>(kTrails.size());
            outfit.trail = (outfit.trail + dx + n) % n;
            touch(*slot_);
            break;
        }
        case HangarRow::Challenge: {
            p->challenge = static_cast<Challenge>((static_cast<int>(p->challenge) + dx + kChallenges) % kChallenges);
            touch(*slot_);
            break;
        }
        case HangarRow::Loadout:
        case HangarRow::Cargo:
        case HangarRow::Skills:
        case HangarRow::Missions:
        case HangarRow::Launch: break;  // left and right do nothing here
    }
}

std::vector<std::size_t> Game::spares_for(int slot) const {
    std::vector<std::size_t> out;
    const Pilot* p = pilot();
    if (p == nullptr || slot < 0 || slot >= kPartSlots) {
        return out;
    }
    for (std::size_t i = 0; i < p->spares.size(); ++i) {
        if (p->spares[i].kind == slot_kind(slot)) {
            out.push_back(i);
        }
    }
    return out;
}

const Part* Game::offer() const {
    const Pilot* p = pilot();
    if (screen_ != Screen::Loadout || p == nullptr || !choosing_spare_ || offer_index_ < 0) {
        return nullptr;
    }
    const std::vector<std::size_t> fits = spares_for(cursor_);
    const auto i = static_cast<std::size_t>(offer_index_);
    return i < fits.size() ? &p->spares[fits[i]] : nullptr;
}

int loadout_neighbour(int slot, int dx, int dy) {
    // The slots as the loadout draws them round the ship:
    //                 CORE
    //   WINGS                   PLATING
    //   SHIELD                  REACTOR
    //   MODULE                  MODULE
    //                 ENGINE
    // Each slot's neighbour up, down, left and right (the sides wrap across the ship).
    struct Around {
        int up, down, left, right;
    };
    constexpr std::array<Around, kPartSlots> kAround{{
        {2, 1, 1, 3},  // core
        {0, 5, 3, 3},  // wings
        {6, 0, 6, 7},  // engine
        {0, 4, 1, 1},  // plating
        {3, 7, 5, 5},  // reactor
        {1, 6, 4, 4},  // shield
        {5, 2, 7, 7},  // module 1
        {4, 2, 6, 6},  // module 2
    }};
    const Around& a = kAround[static_cast<std::size_t>(std::clamp(slot, 0, kPartSlots - 1))];
    if (dy != 0) {
        return dy < 0 ? a.up : a.down;
    }
    if (dx != 0) {
        return dx < 0 ? a.left : a.right;
    }
    return slot;
}

void Game::tick_loadout(const PlayerInput& input, float dt) {
    refused_ += dt;
    Pilot* p = current();
    if (p == nullptr) {
        back(input);
        return;
    }
    if (choosing_spare_) {
        tick_spares(*p, input, dt);
        return;
    }
    if (input.back_pressed) {
        back(input);
        return;
    }
    if (input.start_pressed) {
        if (docked_) {
            undock(input, true);  // Start flies on with the run
        } else {
            launch(nullptr, input);  // Start launches from any slot, as in the hangar
        }
        return;
    }
    // Directions move round the ship; confirm opens the list of spares that fit the slot.
    const auto [dx, dy] = nav(input, dt);
    if (dx != 0 || dy != 0) {
        cursor_ = loadout_neighbour(cursor_, dx, dy);
        refused_ = 1e9f;
    }
    if (!confirm_pressed(input)) {
        return;
    }
    if (spares_for(cursor_).empty()) {
        refused_ = 0.0f;  // nothing to swap in: no spare fits this slot
        return;
    }
    choosing_spare_ = true;
    offer_index_ = 0;
    fresh_panel();
}

void Game::tick_spares(Pilot& p, const PlayerInput& input, float dt) {
    const std::vector<std::size_t> fits = spares_for(cursor_);
    if (input.back_pressed || fits.empty()) {
        close_spares();
        return;
    }
    const int n = static_cast<int>(fits.size());
    offer_index_ = std::clamp(offer_index_, 0, n - 1);
    if (const int dy = nav(input, dt).second; dy != 0) {
        offer_index_ = (offer_index_ + dy + n) % n;
        refused_ = 1e9f;
    }
    const std::size_t index = fits[static_cast<std::size_t>(offer_index_)];
    if (confirm_pressed(input)) {
        // Install it; the part it replaces goes back into the spares (a stock part is dropped).
        if (install_spare(p.outfit, p.spares, cursor_, index)) {
            touch(*slot_);
        }
        close_spares();
        return;
    }
    if (input.bomb_pressed) {
        if (scrap_spare(p.spares, p.salvage, index)) {
            touch(*slot_);
        }
        const int left = static_cast<int>(spares_for(cursor_).size());
        if (left == 0) {
            close_spares();
        } else {
            offer_index_ = std::min(offer_index_, left - 1);
            repeat_y_ = kRepeatDelay;  // a direction held through the press waits before moving on
        }
    }
}

void Game::close_spares() {
    choosing_spare_ = false;
    offer_index_ = -1;
    fresh_panel();
}

Rarity Game::cargo_dismantle_rarity() const {
    constexpr std::array<Rarity, kDismantleButtons> kOrder{Rarity::Scrap, Rarity::Standard, Rarity::Tuned};
    const int idx = std::clamp(cursor_ - kMaxSpares, 0, kDismantleButtons - 1);
    return kOrder[static_cast<std::size_t>(idx)];
}

const Part* Game::cargo_part() const {
    const Pilot* p = pilot();
    if (screen_ != Screen::Cargo || p == nullptr || cursor_ < 0 || cursor_ >= kMaxSpares) {
        return nullptr;
    }
    const auto i = static_cast<std::size_t>(cursor_);
    return i < p->spares.size() ? &p->spares[i] : nullptr;
}

int Game::cargo_install_slot(const Part& part) const {
    const Pilot* p = pilot();
    if (part.kind == PartKind::Module) {
        // Fit into the first empty module bay when one is free, else replace bay 1.
        if (p != nullptr && p->outfit.parts.at(6).level > 0 && p->outfit.parts.at(7).level == 0) {
            return 7;
        }
        return 6;
    }
    for (int i = 0; i < kPartSlots; ++i) {
        if (slot_kind(i) == part.kind) {
            return i;
        }
    }
    return 0;
}

void Game::tick_cargo(const PlayerInput& input, float dt) {
    refused_ += dt;
    Pilot* p = current();
    if (p == nullptr || input.back_pressed || input.cargo_pressed) {
        close_cargo(input, false);
        return;
    }
    if (input.start_pressed) {
        if (cargo_return_ == Screen::Playing || cargo_return_ == Screen::Paused || docked_) {
            close_cargo(input, true);
        } else {
            launch(nullptr, input);
        }
        return;
    }
    const auto [dx, dy] = nav(input, dt);
    if (dx != 0 || dy != 0) {
        if (cursor_ >= kMaxSpares) {
            const int btn = cursor_ - kMaxSpares;
            if (dy != 0) {
                constexpr std::array<int, kDismantleButtons> kReturnCols{1, 4, 6};
                const int col = kReturnCols[static_cast<std::size_t>(std::clamp(btn, 0, kDismantleButtons - 1))];
                const int row = dy < 0 ? kCargoRows - 1 : 0;
                cursor_ = row * kCargoCols + col;
            } else {
                cursor_ = kMaxSpares + (btn + dx + kDismantleButtons) % kDismantleButtons;
            }
        } else {
            const int row = cursor_ / kCargoCols;
            const int col = cursor_ % kCargoCols;
            if (dy != 0) {
                const int next_row = row + dy;
                if (next_row < 0 || next_row >= kCargoRows) {
                    const int btn = col < 3 ? 0 : (col < 6 ? 1 : 2);
                    cursor_ = kMaxSpares + btn;
                } else {
                    cursor_ = next_row * kCargoCols + col;
                }
            } else {
                cursor_ = row * kCargoCols + (col + dx + kCargoCols) % kCargoCols;
            }
        }
        refused_ = 1e9f;
    }

    if (cursor_ >= kMaxSpares) {
        if (confirm_pressed(input)) {
            if (dismantle_by_rarity(p->spares, p->salvage, cargo_dismantle_rarity()) > 0) {
                touch(*slot_);
            } else {
                refused_ = 0.0f;  // nothing of that rarity to dismantle
            }
        }
        return;
    }

    const auto idx = static_cast<std::size_t>(cursor_);
    if (confirm_pressed(input)) {
        if (idx < p->spares.size()) {
            const int slot = cargo_install_slot(p->spares[idx]);
            if (install_spare(p->outfit, p->spares, slot, idx)) {
                touch(*slot_);
            }
        } else {
            refused_ = 0.0f;
        }
        return;
    }
    if (input.bomb_pressed) {
        if (idx < p->spares.size() && scrap_spare(p->spares, p->salvage, idx)) {
            touch(*slot_);
        } else {
            refused_ = 0.0f;
        }
    }
}

void Game::tick_skills(const PlayerInput& input, float dt) {
    refused_ += dt;
    Pilot* p = current();
    if (respeccing_ && p != nullptr) {
        if (input.back_pressed) {
            respeccing_ = false;  // keep the build
            fresh_panel();
        } else if (confirm_pressed(input)) {
            if (respec_skills(p->level(), p->skills, p->salvage)) {
                touch(*slot_);
            }
            respeccing_ = false;
            fresh_panel();
        }
        return;
    }
    if (p == nullptr || input.back_pressed) {
        back(input);
        return;
    }
    if (input.start_pressed) {
        launch(nullptr, input);
        return;
    }
    const auto [dx, dy] = nav(input, dt);
    if (dx != 0 || dy != 0) {
        if (cursor_ >= kClassSkillCount) {
            if (dy != 0) {
                const int tier = dy < 0 ? kSkillsPerBranch - 1 : 0;
                cursor_ = skill_index(std::clamp(skill_branch_, 0, kSkillBranches - 1), tier);
            }
        } else {
            const int branch = cursor_ / kSkillsPerBranch;
            const int tier = cursor_ % kSkillsPerBranch;
            if (dy != 0) {
                const int next_tier = tier + dy;
                if (next_tier < 0 || next_tier >= kSkillsPerBranch) {
                    skill_branch_ = branch;
                    cursor_ = kClassSkillCount;  // Respec All button
                } else {
                    cursor_ = skill_index(branch, next_tier);
                }
            } else {
                const int next_branch = (branch + dx + kSkillBranches) % kSkillBranches;
                skill_branch_ = next_branch;
                cursor_ = skill_index(next_branch, tier);
            }
        }
        refused_ = 1e9f;
    }
    if (!confirm_pressed(input)) {
        return;
    }
    if (cursor_ >= kClassSkillCount) {
        if (can_respec_skills(p->level(), p->skills, p->salvage)) {
            respeccing_ = true;  // the press that asks can't answer too: only a fresh one does
            fresh_panel();
        } else {
            refused_ = 0.0f;
        }
        return;
    }
    if (invest_skill(p->level(), p->skills, cursor_)) {
        touch(*slot_);
    } else {
        refused_ = 0.0f;
    }
}

void Game::stow_run_found() {
    Pilot* p = current();
    if (p == nullptr || !world_) {
        return;
    }
    const std::vector<Part> found = world_->take_found();
    const int stowed = stow_parts(p->spares, found);
    for (int i = 0; i < stowed; ++i) {
        run_loot_.push_back(found[static_cast<std::size_t>(i)]);
    }
    kept_ += stowed;
    if (stowed > 0) {
        touch(*slot_);
    }
}

void Game::open_cargo(const PlayerInput& input) {
    if (current() == nullptr) {
        return;
    }
    cargo_return_ = screen_;
    cargo_return_cursor_ = cursor_;
    if (screen_ == Screen::Playing || screen_ == Screen::Paused || screen_ == Screen::Trader) {
        stow_run_found();
    }
    if (screen_ == Screen::Trader) {
        docked_ = true;
    }
    go(Screen::Cargo, input, 0);
}

void Game::close_cargo(const PlayerInput& input, bool fly_on) {
    const Pilot* p = pilot();
    if (p != nullptr && world_) {
        world_->set_cargo_room(kMaxSpares - static_cast<int>(p->spares.size()));
    }
    if (cargo_return_ == Screen::Playing || (fly_on && (cargo_return_ == Screen::Paused || docked_))) {
        docked_ = false;
        leave_stop(input);
        return;
    }
    if (cargo_return_ == Screen::Paused) {
        if (p != nullptr && world_) {
            world_->refit(p->outfit, p->skills);
        }
        go(Screen::Paused, input, cargo_return_cursor_);
        return;
    }
    if (cargo_return_ == Screen::Trader) {
        undock(input, false);
        return;
    }
    if (cargo_return_ == Screen::Loadout) {
        go(Screen::Loadout, input, cargo_return_cursor_);
        return;
    }
    if (cargo_return_ == Screen::Skills) {
        go(Screen::Skills, input, cargo_return_cursor_);
        return;
    }
    go(Screen::Hangar, input, static_cast<int>(HangarRow::Cargo));
}

void Game::dock(const PlayerInput& input) {
    if (current() == nullptr || !world_) {
        return;
    }
    // What the hold has found joins the spares now, so it can be fitted before flying on.
    stow_run_found();
    go(Screen::Loadout, input, 0);
    docked_ = true;
}

void Game::undock(const PlayerInput& input, bool fly_on) {
    docked_ = false;
    if (const Pilot* p = pilot(); p != nullptr && world_) {
        // Spares scrapped or fitted while docked free their room in the hold.
        world_->set_cargo_room(kMaxSpares - static_cast<int>(p->spares.size()));
    }
    if (fly_on) {
        leave_stop(input);
    } else {
        go(Screen::Trader, input, trader_hangar_line());
    }
}

void Game::leave_stop(const PlayerInput& input) {
    // The ship takes its new parts only as the stop ends, so however often it docks and swaps
    // there, the hull, shields and bombs change once, by what the stop changed in all.
    if (!world_) {
        return;
    }
    if (const Pilot* p = pilot(); p != nullptr) {
        world_->refit(p->outfit, p->skills);
    }
    world_->hold_buttons(input);  // the press that leaves must not also shoot
    go(Screen::Playing, input);
}

int Game::trader_hangar_line() const {
    return world_ ? static_cast<int>(world_->trader_offers().size()) : 0;
}

bool Game::trader_can_extract() const { return world_ && world_->trader_after_boss(); }

void Game::tick_trader(const PlayerInput& input, float dt) {
    refused_ += dt;
    const int hangar = trader_hangar_line();
    const bool can_extract = trader_can_extract();
    const int lines = hangar + (can_extract ? 3 : 2);  // offers, Hangar, Leave [, End Mission]
    cursor_ = std::min(cursor_, lines - 1);
    const bool leave = input.back_pressed || input.pause_pressed || input.start_pressed;
    if (const int dy = nav(input, dt).second; dy != 0) {
        cursor_ = (cursor_ + dy + lines) % lines;
        refused_ = 1e9f;
    }
    if (!leave && !confirm_pressed(input)) {
        return;
    }
    if (leave || cursor_ == hangar + 1) {
        leave_stop(input);
        return;
    }
    if (can_extract && cursor_ == hangar + 2) {
        bank_salvage(true);
        go(Screen::GameOver, input, index_of(kGameOverMenu, OpenHangar));
        screen_time_ = kGameOverMenuDelay;  // intentional extraction: menu responds at once
        return;
    }
    Pilot* p = current();
    if (cursor_ == hangar) {
        if (p != nullptr) {
            dock(input);
        } else {
            refused_ = 0.0f;  // a run with no pilot has no hangar
        }
        return;
    }
    std::int64_t none = 0;
    if (auto part = world_->buy_offer(static_cast<std::size_t>(cursor_), p != nullptr ? p->salvage : none)) {
        if (p != nullptr) {
            // Paid for and stowed at once, so a save never has one without the other.
            run_loot_.push_back(*part);
            p->spares.push_back(std::move(*part));
            ++kept_;
            touch(*slot_);
        }
    } else {
        refused_ = 0.0f;  // too dear, or the hold is full
    }
}

void Game::tick_missions(const PlayerInput& input, float dt) {
    const Pilot* p = pilot();
    if (p == nullptr || input.back_pressed) {
        back(input);
        return;
    }
    refused_ += dt;
    if (const auto [dx, dy] = nav(input, dt); dx != 0 || dy != 0) {
        const int to = mission_neighbour(cursor_, dx, dy);
        refused_ = to != cursor_ ? 1e9f : refused_;
        cursor_ = to;
    }
    if (input.start_pressed || confirm_pressed(input)) {
        const MissionSpec& m = highlighted_mission();
        const MissionStory* story = find_story(m.id);
        if (!mission_open(m, p->missions)) {
            refused_ = 0.0f;
        } else if (story != nullptr && !mission_beaten(m, p->missions) && mission_ != &m) {
            play_scene(m, story->briefing, AfterScene::Fly, input);
        } else {
            launch(&m, input);  // heard before: straight off, unless it is asked for below
        }
    } else if (input.bomb_pressed) {
        const MissionSpec& m = highlighted_mission();
        const MissionStory* story = find_story(m.id);
        if (story != nullptr && mission_open(m, p->missions)) {
            play_scene(m, story->briefing, mission_beaten(m, p->missions) ? AfterScene::Debrief : AfterScene::Map, input);
        } else {
            refused_ = 0.0f;
        }
    }
}

void Game::tick_menu(const PlayerInput& input, float dt) {
    if (screen_ == Screen::GameOver && screen_time_ < kGameOverMenuDelay) {
        return;  // the menu isn't shown yet
    }
    if (screen_ == Screen::Paused && input.pause_pressed) {
        confirm(Resume, input);
        return;
    }
    if (input.back_pressed) {
        back(input);
        return;
    }
    const auto items = menu();
    const int count = static_cast<int>(items.size());
    const int tapped = input.down_pressed ? 1 : (input.up_pressed ? -1 : 0);
    // A mostly sideways stick is a left/right push, not a step up or down the list.
    const bool sideways = std::abs(input.move.x) > std::abs(input.move.y);
    const float stick_y = sideways ? 0.0f : input.move.y;
    const int dir = nav_step(tapped, stick_y, prev_.move.y, repeat_y_, dt);
    if (dir != 0) {
        cursor_ = (cursor_ + dir + count) % count;
        repeat_x_ = kRepeatDelay;  // a held left or right waits a full delay on the new line
    }
    const Action action = items[static_cast<std::size_t>(cursor_)];
    if (confirm_pressed(input)) {
        confirm(action, input);  // a step and a confirm in one tick: the line stepped to
        return;
    }
    // Left and right turn a volume down and up, and go on while they are held.
    if (dir == 0 && (action == SoundVolume || action == MusicVolume)) {
        const int pushed = input.right_pressed ? 1 : (input.left_pressed ? -1 : 0);
        const int by = nav_step(pushed, sideways ? input.move.x : 0.0f, prev_.move.x, repeat_x_, dt);
        if (by != 0) {
            const auto volume = volume_of(action);
            set_volume(volume, settings_.*volume + by * kSoundStep);
        }
        return;
    }
    if (dir == 0 && action == Graphics) {
        const int by = nav_step(input.right_pressed ? 1 : (input.left_pressed ? -1 : 0), sideways ? input.move.x : 0.0f, prev_.move.x, repeat_x_, dt);
        set_graphics(static_cast<Settings::Graphics>(std::clamp(static_cast<int>(settings_.graphics) + by, 0, 2)));
        return;
    }
    // Left and right flip a toggle too: once per push (no repeat), and never in the tick a
    // step lands on the line, so a diagonal on the way down the list doesn't flip what it passes.
    const bool side = input.left_pressed || input.right_pressed ||
                      (sideways && axis_step(input.move.x) != 0 && axis_step(input.move.x) != axis_step(prev_.move.x));
    if (side && dir == 0 && (action == Fullscreen || action == Rumble)) {
        confirm(action, input);
    }
}

Game::MenuState Game::menu_state() const {
    return {.screen = screen_,
            .at = {cursor_, key_, offer_index_},
            .open = {naming_, choosing_spare_, deleting_, respeccing_},
            .line = scene_line(),
            .settings = settings_version_,
            .pilots = pilot_versions_,
            .draft = {static_cast<int>(draft_.hull), draft_.outfit.paint, draft_.outfit.trail},
            .name = draft_.name,
            .bought = run_loot_.size()};
}

void Game::sound_menus(const MenuState& before, const PlayerInput& input) {
    const MenuState now = menu_state();
    const bool flew = before.screen == Screen::Playing;
    if (flew && now.screen == Screen::Trader) {
        menu_sounds_.add({.sound = Sound::Dock});
        return;
    }
    if (flew && now.screen != Screen::Paused && now.screen != Screen::Cargo && now.screen != Screen::Scene) {
        return;  // a run that ends has a sound of its own
    }
    const auto play = [&](Sound s) { menu_sounds_.add({.sound = s}); };
    if (refused_ == 0.0f) {
        play(Sound::MenuRefused);
    } else if (now.line != nullptr && now.line != before.line) {
        play(Sound::Radio);
    } else if (before.screen == Screen::Trader && now.screen == Screen::Trader && now.bought > before.bought) {
        play(Sound::Crate);
    } else if (now.screen != before.screen) {
        const bool leaves = before.screen == Screen::Options || before.screen == Screen::Controls ||
                            (before.screen == Screen::Cargo && !input.start_pressed);
        play(!flew && (input.back_pressed || leaves) ? Sound::MenuBack : Sound::MenuSelect);
    } else if (now.open != before.open) {
        play(input.back_pressed ? Sound::MenuBack : Sound::MenuSelect);
    } else if (now.settings != before.settings || now.pilots != before.pilots || now.draft != before.draft || now.name != before.name) {
        play(Sound::MenuSelect);
    } else if (now != before) {
        play(Sound::MenuMove);
    }
}

Music Game::music() const {
    // A trader is a place to work on the ship, like the hangar, and a run that is over is left to the menus.
    const bool ended = screen_ == Screen::GameOver || (screen_ == Screen::Scene && after_scene_ == AfterScene::Result);
    if (ended && world_ && world_->mission_won()) {
        // Whoever skips the flight home still gets the fanfare. Once it has started, the hangar's waits for it.
        const float age = world_->beaten_age() + since_run_;
        if (age < World::kJingleSeconds + 0.25f) {
            return age < World::kJingleSeconds ? Music::None : Music::Victory;
        }
    }
    return over_run() && !docked_ && screen_ != Screen::Trader && screen_ != Screen::GameOver ? world_->music() : Music::Hangar;
}

SoundFrame Game::take_sounds() {
    // Paused, at a trader or on a screen opened from either.
    const bool waits = screen_ != Screen::Playing && screen_ != Screen::GameOver && (over_run() || docked_);
    return {.run = world_ ? world_->take_sounds() : std::vector<SoundCue>{},
            .menus = menu_sounds_.take(),
            .flight = screen_ == Screen::Playing || waits ? runs_ : 0,
            .waits = waits,
            .music = music()};
}

void Game::tick(const PlayerInput& input) {
    const MenuState before = menu_state();
    step(input);
    sound_menus(before, input);
}

void Game::step(const PlayerInput& input) {
    const auto dt = static_cast<float>(World::kTickSeconds);
    screen_time_ += dt;
    since_run_ += dt;
    // A latched press is always fresh (key repeats aren't latched), so it arms too.
    if (!input.fire || input.fire_pressed) {
        armed_ = true;
    }
    if (!over_run()) {
        menu_background_.update(dt);
    }
    const bool can_open_cargo = input.cargo_pressed && current() != nullptr && !respeccing_ &&
                                (screen_ == Screen::Hangar || screen_ == Screen::Loadout ||
                                 screen_ == Screen::Skills || screen_ == Screen::Trader ||
                                 screen_ == Screen::Paused ||
                                 (screen_ == Screen::Playing && world_ && !world_->ending()));
    if (can_open_cargo) {
        open_cargo(input);
        prev_ = input.without_edges();
        return;
    }
    switch (screen_) {
        case Screen::Pilots: tick_pilots(input, dt); break;
        case Screen::Create: tick_create(input, dt); break;
        case Screen::Hangar: tick_hangar(input, dt); break;
        case Screen::Loadout: tick_loadout(input, dt); break;
        case Screen::Cargo: tick_cargo(input, dt); break;
        case Screen::Skills: tick_skills(input, dt); break;
        case Screen::Missions: tick_missions(input, dt); break;
        case Screen::Scene: tick_scene(input, dt); break;
        case Screen::Playing:
            if (input.pause_pressed && !world_->ending()) {
                go(Screen::Paused, input);
                break;
            }
            world_->tick(input);
            if (world_->run_finished()) {
                since_run_ = 0.0f;
                bank_salvage();
                const MissionStory* story = last_result_.win.first ? find_story(last_result_.mission->id) : nullptr;
                if (story != nullptr) {
                    play_scene(*last_result_.mission, story->debrief, AfterScene::Result, input);
                } else {
                    go(Screen::GameOver, input);
                }
            } else if (world_->take_trader()) {
                go(Screen::Trader, input);  // the run waits while the trader is open
            }
            break;
        case Screen::Trader: tick_trader(input, dt); break;
        case Screen::Title:
        case Screen::Paused:
        case Screen::GameOver:
        case Screen::Options:
        case Screen::Controls: tick_menu(input, dt); break;
    }
    prev_ = input.without_edges();
}

}  // namespace shooter
