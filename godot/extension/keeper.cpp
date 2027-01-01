#include "keeper.hpp"

#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <chrono>
#include <format>
#include <system_error>

#include "core/utf8_path.hpp"
#include "game/attempts.hpp"

using namespace godot;
using namespace shooter;

namespace {

void warn(const std::string& text) { UtilityFunctions::push_warning(String::utf8(text.c_str())); }

/// Where SDL_GetPrefPath("SpaceShooter", "space-shooter") is.
std::filesystem::path folder() {
    const std::filesystem::path dir = path_from_utf8(OS::get_singleton()->get_data_dir().utf8().get_data()) / "SpaceShooter" / "space-shooter";
    std::error_code error;
    std::filesystem::create_directories(dir, error);
    if (error) {
        warn("no settings folder, settings and pilots won't be kept: " + error.message());
        return {};
    }
    return dir;
}

}  // namespace

void Keeper::open(bool keep) {
    dir_ = keep ? folder() : std::filesystem::path{};
    pilots_ = load_roster(dir_);
    for (const std::string& warning : pilots_.warnings) {
        warn("pilots: " + warning);
    }
    saved_ = {};
    can_save_settings_ = false;
    if (!dir_.empty()) {
        const TextFile file = read_text_file(dir_ / "settings.cfg");
        if (file.unreadable) {
            warn("cannot read " + file.error);
        } else {
            can_save_settings_ = true;  // never over a file that couldn't be read
            saved_ = file.text ? parse_settings(*file.text) : Settings{};
        }
    }
}

void Keeper::follow(const Game& game) {
    for (int i = 0; i < kPilotSlots; ++i) {
        seen_.at(static_cast<std::size_t>(i)) = game.pilot_version(i);
    }
    dirty_ = {};
    settings_seen_ = game.settings_version();
}

void Keeper::keep(Game& game, bool last) {
    if (game.settings_version() != settings_seen_) {
        settings_seen_ = game.settings_version();
        std::string error;
        if (can_save_settings_ && game.settings() != saved_ && !write_text_file(dir_ / "settings.cfg", format_settings(game.settings()), error)) {
            warn("cannot save " + error);
        }
        saved_ = game.settings();
    }
    keep_pilots(game, last);
    keep_attempts(game, last);
}

void Keeper::keep_pilots(const Game& game, bool last) {
    // One that can't be written is tried again when that pilot changes next, and at the end.
    for (int i = 0; i < kPilotSlots; ++i) {
        const auto slot = static_cast<std::size_t>(i);
        bool now = last;
        if (game.pilot_version(i) != seen_[slot]) {
            seen_[slot] = game.pilot_version(i);
            dirty_[slot] = now = true;
        }
        if (!now || !dirty_[slot] || !pilots_.can_save[slot]) {
            continue;
        }
        std::string error;
        dirty_[slot] = !save_slot(pilots_, i, game.roster().pilots[slot], error);
        if (dirty_[slot]) {
            warn(std::format("cannot save pilot {}: {}", i + 1, error));
        }
    }
}

void Keeper::keep_attempts(Game& game, bool last) {
    const std::vector<Attempt> ended = game.take_attempts();
    if (dir_.empty()) {
        return;
    }
    for (const Attempt& attempt : ended) {
        attempts_ += format_attempt(attempt, std::format("{:%FT%TZ}", std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now())));
    }
    if (attempts_.empty() || (ended.empty() && !last)) {
        return;
    }
    std::string error;
    if (append_text_file(dir_ / "attempts.csv", kAttemptHeader, attempts_, last, error)) {
        attempts_.clear();
    } else {
        warn("cannot note the attempt: " + error);
    }
}
