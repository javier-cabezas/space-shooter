#include "platform/app.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/fixed_step.hpp"
#include "core/utf8_path.hpp"
#include "core/window_fit.hpp"
#include "game/attempts.hpp"
#include "game/demo_pilot.hpp"
#include "game/game.hpp"
#include "game/hangar.hpp"
#include "game/pilot.hpp"
#include "game/saves.hpp"
#include "game/settings.hpp"
#include "game/world.hpp"
#include "platform/audio.hpp"
#include "platform/input.hpp"
#include "platform/renderer.hpp"
#include "platform/texture.hpp"
#include "stb_image_write.h"

#ifndef SPACE_SHOOTER_VERSION
#define SPACE_SHOOTER_VERSION "0.1.0"
#endif

namespace shooter {

namespace {

/// Owns SDL_Init/SDL_Quit. Declared before every SDL object so it is destroyed last.
class SdlSession {
public:
    SdlSession() : ok_(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {}
    ~SdlSession() { SDL_Quit(); }
    SdlSession(const SdlSession&) = delete;
    SdlSession& operator=(const SdlSession&) = delete;
    [[nodiscard]] bool ok() const { return ok_; }

private:
    bool ok_;
};

struct WindowDeleter {
    void operator()(SDL_Window* w) const { SDL_DestroyWindow(w); }
};
struct RendererDeleter {
    void operator()(SDL_Renderer* r) const { SDL_DestroyRenderer(r); }
};

void set_window_icon(SDL_Window* window, const std::filesystem::path& asset_dir) {
    auto icon = load_surface(asset_dir / "icon.png");
    if (!icon) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "window icon not loaded: %s", icon.error().c_str());
        return;
    }
    // Attach smaller baked sizes so X11, Wayland and Windows use crisp icons without downscaling.
    for (const char* name : {"icon_64.png", "icon_32.png", "icon_16.png"}) {
        const std::filesystem::path path = asset_dir / name;
        std::error_code ec;
        if (!std::filesystem::exists(path, ec)) {
            continue;
        }
        if (auto alt = load_surface(path)) {
            if (!SDL_AddSurfaceAlternateImage(icon->get(), alt->get())) {
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "cannot attach %s: %s", name, SDL_GetError());
            }
        } else {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "cannot load %s: %s", name, alt.error().c_str());
        }
    }
    if (!SDL_SetWindowIcon(window, icon->get())) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "cannot set window icon: %s", SDL_GetError());
    }
}

struct IoSink {
    SDL_IOStream* io;
    bool ok = true;
};

void write_to_io(void* context, void* data, int size) {
    auto* sink = static_cast<IoSink*>(context);
    if (size <= 0 || !sink->ok) {
        return;
    }
    const auto wanted = static_cast<std::size_t>(size);
    sink->ok = SDL_WriteIO(sink->io, data, wanted) == wanted;  // short write: disk full etc.
}

bool save_screenshot(SDL_Renderer* renderer, const std::filesystem::path& path) {
    const std::string name = path_to_utf8(path);
    SurfacePtr raw(SDL_RenderReadPixels(renderer, nullptr));
    if (!raw) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "screenshot failed: %s", SDL_GetError());
        return false;
    }
    SurfacePtr rgba(SDL_ConvertSurface(raw.get(), SDL_PIXELFORMAT_RGBA32));
    if (!rgba) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "screenshot conversion failed: %s", SDL_GetError());
        return false;
    }
    // Write through SDL so the UTF-8 path works on Windows too.
    SDL_IOStream* io = SDL_IOFromFile(name.c_str(), "wb");
    if (io == nullptr) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "cannot open %s: %s", name.c_str(), SDL_GetError());
        return false;
    }
    IoSink sink{io};
    const bool encoded =
        stbi_write_png_to_func(write_to_io, &sink, rgba->w, rgba->h, 4, rgba->pixels, rgba->pitch) != 0;
    const bool closed = SDL_CloseIO(io);
    if (!encoded || !sink.ok || !closed) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "cannot write %s", name.c_str());
        return false;
    }
    return true;
}

/// The per-user folder SDL picks for this game (created on first use), or an empty path if
/// there is none.
std::filesystem::path pref_dir() {
    char* dir = SDL_GetPrefPath("SpaceShooter", "space-shooter");
    if (dir == nullptr) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "no settings folder, settings and pilots won't be kept: %s",
                    SDL_GetError());
        return {};
    }
    std::filesystem::path path = path_from_utf8(dir);
    SDL_free(dir);
    return path;
}

/// The settings, and whether they may be written back (not over a file that couldn't be read).
struct LoadedSettings {
    Settings settings;
    bool can_save = false;
};

LoadedSettings load_settings(const std::filesystem::path& path) {
    if (path.empty()) {
        return {};
    }
    const TextFile file = read_text_file(path);
    if (file.unreadable) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "cannot read %s", file.error.c_str());
    }
    return {file.text ? parse_settings(*file.text) : Settings{}, !file.unreadable};
}

void save_settings(const std::filesystem::path& path, const Settings& settings) {
    std::string error;
    if (!write_text_file(path, format_settings(settings), error)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "cannot save %s", error.c_str());
    }
}

/// The window's first size: the field scaled to fill most of the main display's usable area,
/// so the bigger field isn't shrunk on a large monitor or cut off on a small one. Headless runs
/// use the field size, so their screenshots are one pixel per game unit.
std::pair<int, int> initial_window_size(bool headless) {
    float scale = 1.0f;
    SDL_Rect usable{};
    if (!headless && SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable)) {
        scale = window_fit_scale(static_cast<float>(usable.w), static_cast<float>(usable.h), World::kWidth,
                                 World::kHeight);
    }
    return {static_cast<int>(std::lround(World::kWidth * scale)), static_cast<int>(std::lround(World::kHeight * scale))};
}

/// The part of the window the field is drawn in, between the bars, in window coordinates.
SDL_Rect field_in_window(SDL_Renderer* renderer) {
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
    SDL_RenderCoordinatesToWindow(renderer, 0.0f, 0.0f, &x0, &y0);
    SDL_RenderCoordinatesToWindow(renderer, World::kWidth, World::kHeight, &x1, &y1);
    const auto px = [](float v) { return static_cast<int>(std::lround(v)); };
    return {px(x0), px(y0), std::max(px(x1) - px(x0), 1), std::max(px(y1) - px(y0), 1)};
}

}  // namespace

int run_app(const AppOptions& options) {
    // Set desktop metadata before SDL_Init so Wayland app_id and OS taskbars match the .desktop file.
    SDL_SetAppMetadata("Space Shooter", SPACE_SHOOTER_VERSION, "space-shooter");
    const SdlSession sdl;
    if (!sdl.ok()) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    // Smoke and demo runs never read or write the player's settings or pilots.
    const bool headless = options.max_frames.has_value();
    const bool keep_settings = !headless && !options.demo;
    const std::filesystem::path dir = keep_settings ? pref_dir() : std::filesystem::path{};
    const std::filesystem::path prefs = dir.empty() ? std::filesystem::path{} : dir / "settings.cfg";
    // What the file holds. --fullscreen applies to this session only and is never written back
    // unless the player changes fullscreen themselves.
    const LoadedSettings loaded_settings = load_settings(prefs);
    Settings saved = loaded_settings.settings;
    Settings settings = saved;
    // Headless runs stay windowed at one pixel per game unit, so screenshots are always the
    // field's size whatever the display.
    settings.fullscreen = (settings.fullscreen || options.fullscreen) && !headless;
    if (headless && options.fullscreen) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "--fullscreen is ignored with --frames");
    }

    SDL_WindowFlags flags = headless ? SDL_WindowFlags{0} : SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (settings.fullscreen) {
        flags |= SDL_WINDOW_FULLSCREEN;
    }
    const auto [window_w, window_h] = initial_window_size(headless);
    const std::unique_ptr<SDL_Window, WindowDeleter> window(
        SDL_CreateWindow("Space Shooter", window_w, window_h, flags));
    if (!window) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_CreateWindow failed: %s", SDL_GetError());
        return 1;
    }
    if (!headless) {
        set_window_icon(window.get(), options.asset_dir);
    }
    const std::unique_ptr<SDL_Renderer, RendererDeleter> sdl_renderer(SDL_CreateRenderer(window.get(), nullptr));
    if (!sdl_renderer) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_CreateRenderer failed: %s", SDL_GetError());
        return 1;
    }
    SDL_SetRenderVSync(sdl_renderer.get(), 1);
    SDL_SetRenderLogicalPresentation(sdl_renderer.get(), static_cast<int>(World::kWidth),
                                     static_cast<int>(World::kHeight), SDL_LOGICAL_PRESENTATION_LETTERBOX);

    auto renderer = Renderer::create(sdl_renderer.get(), options.asset_dir);
    if (!renderer) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "loading assets failed: %s", renderer.error().c_str());
        return 1;
    }

    Input input;
    // The demo autopilot needs a hull straight away and restarts after game over;
    // a normal session starts on the title menu unless --hull was given.
    Game::Options game_options;
    game_options.seed = options.seed;
    game_options.start_hull =
        options.demo || options.mission != nullptr ? options.hull.value_or(Hull::Lance) : options.hull;
    game_options.start_mission = options.mission;
    game_options.start_act = options.start_act;
    game_options.auto_restart = options.demo;
    game_options.start_wave = options.start_wave;
    game_options.settings = settings;
    const LoadedRoster pilots = load_roster(dir);
    for (const std::string& note : pilots.notes) {
        SDL_Log("pilots: %s", note.c_str());
    }
    for (const std::string& warning : pilots.warnings) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "pilots: %s", warning.c_str());
    }
    game_options.roster = pilots.roster;
    Game game(game_options);
    Audio audio(options.asset_dir, !headless);
    audio.set_volume(settings.sound, settings.music);
    std::uint32_t settings_seen = game.settings_version();
    // Each pilot's file is written when that pilot changes, and removed when the pilot is
    // deleted. A failed write is not retried every frame (that would only repeat the warning)
    // but on the pilot's next change and again at exit.
    std::array<std::uint32_t, kPilotSlots> pilots_seen{};
    std::array<bool, kPilotSlots> pilots_dirty{};
    for (int i = 0; i < kPilotSlots; ++i) {
        pilots_seen.at(static_cast<std::size_t>(i)) = game.pilot_version(i);
    }
    auto save_pilots = [&](bool force) {
        for (int i = 0; i < kPilotSlots; ++i) {
            const auto slot = static_cast<std::size_t>(i);
            bool now = force;
            if (game.pilot_version(i) != pilots_seen[slot]) {
                pilots_seen[slot] = game.pilot_version(i);
                pilots_dirty[slot] = true;
                now = true;
            }
            if (!now || !pilots_dirty[slot] || !pilots.can_save[slot]) {
                continue;
            }
            std::string error;
            const bool done = save_slot(pilots, i, game.roster().pilots[slot], error);
            if (!done) {
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "cannot save pilot %d: %s", i + 1, error.c_str());
            }
            pilots_dirty[slot] = !done;
        }
    };
    // How long each mission attempt took, kept on this computer only. Lines that can't be written
    // (the file is open in a spreadsheet, say) wait for the next attempt or the exit.
    std::string attempt_lines;
    auto log_attempts = [&](bool force) {
        const std::vector<Attempt> ended = game.take_attempts();
        if (dir.empty()) {
            return;
        }
        for (const Attempt& attempt : ended) {
            const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
            attempt_lines += format_attempt(attempt, std::format("{:%FT%TZ}", now));
        }
        if (attempt_lines.empty() || (ended.empty() && !force)) {
            return;
        }
        std::string error;
        if (append_text_file(dir / "attempts.csv", kAttemptHeader, attempt_lines, force, error)) {
            attempt_lines.clear();
        } else {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "cannot note the attempt: %s", error.c_str());
        }
    };
    bool applied_fullscreen = settings.fullscreen;
    bool cursor_hidden = false;
    auto flights_seen = game.flights();
    bool mouse_held = false;
    SDL_Rect mouse_field{};
    bool was_playing = false;
    bool autopilot_flying = false;
    FixedStep clock(World::kTickSeconds);
    // Smoke runs use a fixed frame time so they are deterministic and fast.
    const auto frame_limit = static_cast<std::uint64_t>(std::max(options.max_frames.value_or(0), 0));
    const bool want_screenshot = headless && !options.screenshot.empty();
    bool screenshot_saved = false;
    std::uint64_t last = SDL_GetTicksNS();
    double elapsed = 0.0;
    int exit_code = 0;
    bool running = true;
    for (std::uint64_t frame = 0; running && (!headless || frame < frame_limit); ++frame) {
        SDL_Event event;
        bool auto_paused = false;
        while (SDL_PollEvent(&event)) {
            SDL_ConvertEventToRenderCoordinates(sdl_renderer.get(), &event);  // the mouse, in game units
            input.handle_event(event);
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
                       event.key.scancode == SDL_SCANCODE_F11) {
                game.set_fullscreen(!game.settings().fullscreen);
            } else if ((event.type == SDL_EVENT_WINDOW_FOCUS_LOST || event.type == SDL_EVENT_WINDOW_MINIMIZED) &&
                       !headless) {
                // Alt-Tab or a notification: don't let the run carry on unseen.
                auto_paused = game.pause() || auto_paused;
            }
        }
        if (input.take_pad_lost()) {
            auto_paused = game.pause() || auto_paused;
        }
        if (auto_paused) {
            input.consume_edges();  // presses from this whole frame must not resume it at once
        }
        const std::uint64_t now = SDL_GetTicksNS();
        const double frame_dt = headless ? 1.0 / 60.0 : static_cast<double>(now - last) * 1e-9;
        last = now;
        elapsed += frame_dt;
        // Edges go to the first tick that runs, then are dropped, so a tap fires once.
        PlayerInput sampled = input.sample();
        clock.advance(frame_dt, [&](double) {
            // The autopilot flies; the player's keys still pause it and drive every menu.
            if (options.demo && game.screen() == Game::Screen::Playing) {
                PlayerInput in = demo_input(game.world(), DemoAim::Free);
                if (!autopilot_flying) {
                    // Back from a menu: the autopilot's buttons are fresh presses, so the run
                    // doesn't hold them as left over from the player's confirm.
                    in.fire_pressed = in.fire;
                    in.special_pressed = in.special;
                    in.bomb_pressed = in.bomb;
                }
                in.pause_pressed = sampled.pause_pressed;
                game.tick(in);
                autopilot_flying = game.screen() == Game::Screen::Playing;
            } else {
                game.tick(sampled);
                autopilot_flying = false;
            }
            sampled = sampled.without_edges();
            input.consume_edges();
        });
        if (const auto r = game.take_rumble(); r && !options.demo) {
            input.rumble(*r);
        }
        if (game.settings_version() != settings_seen) {
            settings_seen = game.settings_version();
            const Settings& now_set = game.settings();
            const Settings before = saved;
            if (now_set.fullscreen != applied_fullscreen) {
                if (SDL_SetWindowFullscreen(window.get(), now_set.fullscreen)) {
                    applied_fullscreen = now_set.fullscreen;
                    saved.fullscreen = now_set.fullscreen;  // the player chose it: keep it
                } else {
                    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "fullscreen change failed: %s", SDL_GetError());
                    game.set_fullscreen(applied_fullscreen);  // keep Options showing the real state
                    settings_seen = game.settings_version();
                }
            }
            if (!game.settings().rumble) {
                input.stop_rumble();
            }
            saved.rumble = game.settings().rumble;
            saved.sound = game.settings().sound;
            saved.music = game.settings().music;
            audio.set_volume(saved.sound, saved.music);
            if (loaded_settings.can_save && saved != before) {
                save_settings(prefs, saved);
            }
        }
        audio.play(game.take_sounds());  // at the volume just set
        save_pilots(false);
        log_attempts(false);
        const bool playing = game.screen() == Game::Screen::Playing;
        input.set_flying(playing);
        if (game.flights() != flights_seen) {
            flights_seen = game.flights();
            input.release_mouse();  // each flight starts pointing up the screen
        }
        // Pausing or leaving a run cuts a long rumble short.
        if (was_playing && !playing) {
            input.stop_rumble();
        }
        was_playing = playing;
        if (game.quit_requested()) {
            running = false;
        }
        // In flight the aim marker stands in for the pointer, and while the mouse aims it stays on
        // the field: a shot at the edge mustn't click whatever is beside the window, nor the
        // pointer wander off into the bars of a wide screen.
        const bool in_flight = playing && !game.world().ending();
        const bool hold_mouse = in_flight && input.mouse_aims() && !options.demo;
        if (!headless && (hold_mouse || mouse_held)) {
            const SDL_Rect field = field_in_window(sdl_renderer.get());
            if (hold_mouse != mouse_held) {
                mouse_held = hold_mouse;
                SDL_SetWindowMouseGrab(window.get(), hold_mouse);
                SDL_SetWindowMouseRect(window.get(), hold_mouse ? &field : nullptr);
            } else if (!SDL_RectsEqual(&field, &mouse_field)) {
                SDL_SetWindowMouseRect(window.get(), &field);  // the window changed size
            }
            mouse_field = field;
        }
        if (in_flight != cursor_hidden && !headless) {
            cursor_hidden = in_flight;
            if (in_flight) {
                SDL_HideCursor();
            } else {
                SDL_ShowCursor();
            }
        }
        renderer->draw(game, static_cast<float>(elapsed), input.prompts());
        if (want_screenshot && frame + 1 == frame_limit) {
            screenshot_saved = save_screenshot(sdl_renderer.get(), options.screenshot);
        }
        SDL_RenderPresent(sdl_renderer.get());
    }
    // Closing the window mid-run keeps what the run collected, as quitting to the title would.
    game.bank_salvage();
    save_pilots(true);
    log_attempts(true);
    if (want_screenshot && !screenshot_saved) {
        exit_code = 1;  // failed, or the run was quit before the last frame
    }
    if (headless) {
        const auto ticks = static_cast<unsigned long long>(game.has_world() ? game.world().ticks() : std::uint64_t{0});
        SDL_Log("smoke run finished: %llu ticks", ticks);
    }
    return exit_code;
}

}  // namespace shooter
