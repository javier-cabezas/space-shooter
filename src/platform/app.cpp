#include "platform/app.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "core/fixed_step.hpp"
#include "core/utf8_path.hpp"
#include "core/window_fit.hpp"
#include "game/demo_pilot.hpp"
#include "game/game.hpp"
#include "game/hangar.hpp"
#include "game/settings.hpp"
#include "game/world.hpp"
#include "platform/input.hpp"
#include "platform/renderer.hpp"
#include "stb_image_write.h"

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
struct SurfaceDeleter {
    void operator()(SDL_Surface* s) const { SDL_DestroySurface(s); }
};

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
    std::unique_ptr<SDL_Surface, SurfaceDeleter> raw(SDL_RenderReadPixels(renderer, nullptr));
    if (!raw) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "screenshot failed: %s", SDL_GetError());
        return false;
    }
    std::unique_ptr<SDL_Surface, SurfaceDeleter> rgba(SDL_ConvertSurface(raw.get(), SDL_PIXELFORMAT_RGBA32));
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

/// The per-user folder SDL picks for this game (created on first use), or "" if there is none.
std::string pref_dir() {
    char* dir = SDL_GetPrefPath("SpaceShooter", "space-shooter");
    if (dir == nullptr) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "no settings folder, settings and the hangar won't be kept: %s",
                    SDL_GetError());
        return {};
    }
    std::string path(dir);
    SDL_free(dir);
    return path;
}

/// A file's text, or why there is none.
struct Loaded {
    std::optional<std::string> text;
    bool unreadable = false;  // the file is there but could not be read
};

Loaded load_text(const std::string& path) {
    if (path.empty()) {
        return {};
    }
    std::size_t size = 0;
    void* data = SDL_LoadFile(path.c_str(), &size);
    if (data != nullptr) {
        std::string text(static_cast<const char*>(data), size);
        SDL_free(data);
        return {std::move(text), false};
    }
    // Missing is a first run. Anything else (a lock held by a sync client or a virus scanner, a
    // permissions or disk error, or not even being able to tell) must not be mistaken for one.
    const std::string why = SDL_GetError();
    std::error_code ec;
    if (std::filesystem::exists(path_from_utf8(path), ec) || ec) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "cannot read %s: %s", path.c_str(), why.c_str());
        return {std::nullopt, true};
    }
    return {};
}

/// Writes `text` to a temporary file beside `path` and then renames it over `path`, so a crash
/// or a full disk part-way through leaves the previous file whole. False if it failed.
bool save_text(const std::string& path, const std::string& text) {
    if (path.empty()) {
        return false;  // already reported by pref_dir()
    }
    const std::string temp = path + ".tmp";
    if (SDL_SaveFile(temp.c_str(), text.data(), text.size())) {
        // A virus scanner or sync client often holds a just-written file for a moment, so the
        // rename gets a few short tries (this matters most at exit, which has no later retry).
        constexpr int kAttempts = 4;
        for (int attempt = 0; attempt < kAttempts; ++attempt) {
            if (SDL_RenamePath(temp.c_str(), path.c_str())) {
                return true;
            }
            if (attempt + 1 < kAttempts) {
                SDL_Delay(15);
            }
        }
    }
    SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "cannot save %s: %s", path.c_str(), SDL_GetError());
    SDL_RemovePath(temp.c_str());
    return false;
}

/// The settings, and whether they may be written back (not over a file that couldn't be read).
struct LoadedSettings {
    Settings settings;
    bool can_save = false;
};

LoadedSettings load_settings(const std::string& path) {
    if (path.empty()) {
        return {};
    }
    const auto loaded = load_text(path);
    return {loaded.text ? parse_settings(*loaded.text) : Settings{}, !loaded.unreadable};
}

/// The hangar, and whether it may be written back. If hangar.cfg is there but can't be read,
/// this session plays with a fresh hangar and never saves it, so the real one is left alone.
struct LoadedProfile {
    Profile profile;
    bool can_save = false;
};

LoadedProfile load_profile(const std::string& path) {
    if (path.empty()) {
        return {};
    }
    const auto loaded = load_text(path);
    if (loaded.unreadable) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "hangar changes won't be saved this session");
        return {};
    }
    return {loaded.text ? parse_profile(*loaded.text) : Profile{}, true};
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

}  // namespace

int run_app(const AppOptions& options) {
    const SdlSession sdl;
    if (!sdl.ok()) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    // Smoke and demo runs never read or write the player's settings or hangar.
    const bool headless = options.max_frames.has_value();
    const bool keep_settings = !headless && !options.demo;
    const std::string dir = keep_settings ? pref_dir() : std::string{};
    const std::string prefs = dir.empty() ? std::string{} : dir + "settings.cfg";
    const std::string hangar_file = dir.empty() ? std::string{} : dir + "hangar.cfg";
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
    game_options.start_hull = options.demo ? options.hull.value_or(Hull::Lance) : options.hull;
    game_options.auto_restart = options.demo;
    game_options.start_wave = options.start_wave;
    game_options.settings = settings;
    const LoadedProfile hangar = load_profile(hangar_file);
    game_options.profile = hangar.profile;
    Game game(game_options);
    std::uint32_t settings_seen = game.settings_version();
    // The hangar is written when it changes. A failed write is not retried every frame (that
    // would only repeat the warning) but on the next change and again at exit.
    std::uint32_t profile_seen = game.profile_version();
    bool profile_dirty = false;
    auto save_profile = [&](bool force) {
        if (game.profile_version() != profile_seen) {
            profile_seen = game.profile_version();
            profile_dirty = true;
            force = true;
        }
        if (force && profile_dirty && hangar.can_save) {
            profile_dirty = !save_text(hangar_file, format_profile(game.profile()));
        }
    };
    bool applied_fullscreen = settings.fullscreen;
    bool cursor_hidden = false;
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
                PlayerInput in = demo_input(game.world());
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
            if (loaded_settings.can_save && saved != before) {
                save_text(prefs, format_settings(saved));
            }
        }
        save_profile(false);
        // Pausing or leaving a run cuts a long rumble short.
        const bool playing = game.screen() == Game::Screen::Playing;
        if (was_playing && !playing) {
            input.stop_rumble();
        }
        was_playing = playing;
        if (game.quit_requested()) {
            running = false;
        }
        // The mouse does nothing in the game: hide the pointer while flying.
        if (playing != cursor_hidden && !headless) {
            cursor_hidden = playing;
            if (playing) {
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
    save_profile(true);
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
