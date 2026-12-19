#include "platform/app.hpp"

#include <SDL3/SDL.h>

#include <memory>

#include "core/fixed_step.hpp"
#include "game/world.hpp"
#include "platform/input.hpp"
#include "platform/renderer.hpp"
#include "stb_image_write.h"

namespace shooter {

namespace {
struct WindowDeleter {
    void operator()(SDL_Window* w) const { SDL_DestroyWindow(w); }
};
struct RendererDeleter {
    void operator()(SDL_Renderer* r) const { SDL_DestroyRenderer(r); }
};
void save_screenshot(SDL_Renderer* renderer, const std::filesystem::path& path) {
    SDL_Surface* raw = SDL_RenderReadPixels(renderer, nullptr);
    if (raw == nullptr) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "screenshot failed: %s", SDL_GetError());
        return;
    }
    SDL_Surface* rgba = SDL_ConvertSurface(raw, SDL_PIXELFORMAT_ABGR8888);
    SDL_DestroySurface(raw);
    if (rgba == nullptr) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "screenshot conversion failed: %s", SDL_GetError());
        return;
    }
    if (stbi_write_png(path.string().c_str(), rgba->w, rgba->h, 4, rgba->pixels, rgba->pitch) == 0) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "cannot write %s", path.string().c_str());
    }
    SDL_DestroySurface(rgba);
}

}  // namespace

int run_app(const AppOptions& options) {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_Init failed: %s", SDL_GetError());
        return 1;
    }
    int exit_code = 0;
    {
        SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
        if (options.fullscreen) {
            flags |= SDL_WINDOW_FULLSCREEN;
        }
        std::unique_ptr<SDL_Window, WindowDeleter> window(SDL_CreateWindow("Space Shooter", 600, 900, flags));
        if (!window) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_CreateWindow failed: %s", SDL_GetError());
            SDL_Quit();
            return 1;
        }
        std::unique_ptr<SDL_Renderer, RendererDeleter> sdl_renderer(SDL_CreateRenderer(window.get(), nullptr));
        if (!sdl_renderer) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_CreateRenderer failed: %s", SDL_GetError());
            SDL_Quit();
            return 1;
        }
        SDL_SetRenderVSync(sdl_renderer.get(), 1);
        SDL_SetRenderLogicalPresentation(sdl_renderer.get(), static_cast<int>(World::kWidth),
                                         static_cast<int>(World::kHeight), SDL_LOGICAL_PRESENTATION_LETTERBOX);

        auto renderer = Renderer::create(sdl_renderer.get(), options.asset_dir);
        if (!renderer) {
            SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "loading assets failed: %s", renderer.error().c_str());
            exit_code = 1;
        } else {
            Input input;
            World world(options.hull, options.seed);
            FixedStep clock(World::kTickSeconds);
            // Smoke runs use a fixed frame time so they are deterministic and fast.
            const bool headless = options.max_frames.has_value();
            std::uint64_t last = SDL_GetTicksNS();
            double elapsed = 0.0;
            bool running = true;
            for (int frame = 0; running; ++frame) {
                if (options.max_frames && frame >= *options.max_frames) {
                    break;
                }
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
                if (!options.screenshot.empty() && options.max_frames && frame + 1 == *options.max_frames) {
                    save_screenshot(sdl_renderer.get(), options.screenshot);
                }
                SDL_RenderPresent(sdl_renderer.get());
            }
            if (headless) {
                SDL_Log("smoke run finished: %llu ticks", static_cast<unsigned long long>(world.ticks()));
            }
        }
    }
    SDL_Quit();
    return exit_code;
}

}  // namespace shooter
