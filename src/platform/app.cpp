#include "platform/app.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <string>

#include "core/fixed_step.hpp"
#include "core/utf8_path.hpp"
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

void write_to_io(void* context, void* data, int size) {
    SDL_WriteIO(static_cast<SDL_IOStream*>(context), data, static_cast<std::size_t>(size));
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
    const bool encoded =
        stbi_write_png_to_func(write_to_io, io, rgba->w, rgba->h, 4, rgba->pixels, rgba->pitch) != 0;
    const bool closed = SDL_CloseIO(io);
    if (!encoded || !closed) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "cannot write %s", name.c_str());
        return false;
    }
    return true;
}

}  // namespace

int run_app(const AppOptions& options) {
    const SdlSession sdl;
    if (!sdl.ok()) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (options.fullscreen) {
        flags |= SDL_WINDOW_FULLSCREEN;
    }
    const std::unique_ptr<SDL_Window, WindowDeleter> window(SDL_CreateWindow("Space Shooter", 600, 900, flags));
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
    World world(options.hull, options.seed);
    FixedStep clock(World::kTickSeconds);
    // Smoke runs use a fixed frame time so they are deterministic and fast.
    const bool headless = options.max_frames.has_value();
    const auto frame_limit = static_cast<std::uint64_t>(options.max_frames.value_or(0));
    std::uint64_t last = SDL_GetTicksNS();
    double elapsed = 0.0;
    int exit_code = 0;
    bool running = true;
    for (std::uint64_t frame = 0; running && (!headless || frame < frame_limit); ++frame) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            input.handle_event(event);
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
                if (event.key.scancode == SDL_SCANCODE_ESCAPE) {
                    running = false;
                } else if (event.key.scancode == SDL_SCANCODE_F11) {
                    const bool fs = (SDL_GetWindowFlags(window.get()) & SDL_WINDOW_FULLSCREEN) != 0;
                    SDL_SetWindowFullscreen(window.get(), !fs);
                }
            }
        }
        const std::uint64_t now = SDL_GetTicksNS();
        const double frame_dt = headless ? 1.0 / 60.0 : static_cast<double>(now - last) * 1e-9;
        last = now;
        elapsed += frame_dt;
        const PlayerInput in = input.sample();
        clock.advance(frame_dt, [&](double) { world.tick(in); });
        renderer->draw(world, static_cast<float>(elapsed));
        if (!options.screenshot.empty() && headless && frame + 1 == frame_limit &&
            !save_screenshot(sdl_renderer.get(), options.screenshot)) {
            exit_code = 1;
        }
        SDL_RenderPresent(sdl_renderer.get());
    }
    if (headless) {
        SDL_Log("smoke run finished: %llu ticks", static_cast<unsigned long long>(world.ticks()));
    }
    return exit_code;
}

}  // namespace shooter
