#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <charconv>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string_view>

#include "core/utf8_path.hpp"
#include "game/mission.hpp"
#include "platform/app.hpp"

namespace {

template <typename T>
std::optional<T> parse_number(std::string_view text) {
    T value{};
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec != std::errc{} || ptr != text.data() + text.size()) {
        return std::nullopt;
    }
    return value;
}

std::filesystem::path find_assets() {
    // Next to the executable (installed or build tree), else the source tree when run from the repo root.
    if (const char* base = SDL_GetBasePath()) {
        const std::filesystem::path p = shooter::path_from_utf8(base) / "assets" / "baked";
        std::error_code ec;
        if (std::filesystem::exists(p / "atlas.txt", ec)) {
            return p;
        }
    }
    return std::filesystem::path("assets") / "baked";
}

void usage() {
    SDL_Log("usage: space-shooter [--hull lance|aegis|wisp] [--seed N] [--wave N | --mission ID [--act N]] [--fullscreen] [--demo] [--frames N [--screenshot out.png]]");
}

}  // namespace

int main(int argc, char* argv[]) {
    shooter::AppOptions options;
    bool wave_given = false;
    bool act_given = false;
    options.asset_dir = find_assets();
    const std::span<char*> args(argv, static_cast<std::size_t>(argc));
    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string_view arg = args[i];
        const bool has_value = i + 1 < args.size();
        if (arg == "--fullscreen") {
            options.fullscreen = true;
        } else if (arg == "--demo") {
            options.demo = true;
        } else if (arg == "--hull" && has_value) {
            const auto hull = shooter::parse_hull(args[++i]);
            if (!hull) {
                usage();
                return 2;
            }
            options.hull = *hull;
        } else if (arg == "--seed" && has_value) {
            const auto seed = parse_number<std::uint64_t>(args[++i]);
            if (!seed) {
                usage();
                return 2;
            }
            options.seed = *seed;
        } else if (arg == "--wave" && has_value) {
            const auto wave = parse_number<int>(args[++i]);
            if (!wave || *wave < 1 || *wave > 999) {
                usage();
                return 2;
            }
            options.start_wave = *wave;
            wave_given = true;
        } else if (arg == "--mission" && has_value) {
            options.mission = shooter::find_mission(args[++i]);
            if (options.mission == nullptr) {
                usage();
                SDL_Log("missions:");
                for (const shooter::MissionSpec& m : shooter::missions()) {
                    SDL_Log("  %.*s", static_cast<int>(m.id.size()), m.id.data());
                }
                return 2;
            }
        } else if (arg == "--act" && has_value) {
            const auto act = parse_number<int>(args[++i]);
            if (!act || *act < 1) {
                usage();
                return 2;
            }
            options.start_act = *act - 1;
            act_given = true;
        } else if (arg == "--screenshot" && has_value) {
            options.screenshot = shooter::path_from_utf8(args[++i]);  // SDL_main gives UTF-8 argv
        } else if (arg == "--frames" && has_value) {
            const auto frames = parse_number<int>(args[++i]);
            if (!frames || *frames < 0) {
                usage();
                return 2;
            }
            options.max_frames = *frames;
        } else {
            usage();
            return 2;
        }
    }
    if (options.mission != nullptr && wave_given) {
        usage();  // a mission flies its own script
        return 2;
    }
    if (act_given &&
        (options.mission == nullptr || static_cast<std::size_t>(options.start_act) >= options.mission->acts.size())) {
        SDL_Log("--act needs --mission ID with that many acts");
        return 2;
    }
    if (!options.screenshot.empty() && options.max_frames.value_or(0) <= 0) {
        SDL_Log("--screenshot needs --frames N with N > 0");
        return 2;
    }
    return shooter::run_app(options);
}
