#include "game/saves.hpp"

#include <chrono>
#include <format>
#include <fstream>
#include <iterator>
#include <system_error>
#include <thread>
#include <utility>

#include "core/utf8_path.hpp"

namespace shooter {

namespace fs = std::filesystem;

namespace {

/// Runs `step` (which fills `ec`) up to four times, 15 ms apart, until it succeeds.
template <typename Step>
bool with_retries(Step&& step, std::error_code& ec) {
    constexpr int kAttempts = 4;
    for (int attempt = 0; attempt < kAttempts; ++attempt) {
        ec.clear();
        step(ec);
        if (!ec) {
            return true;
        }
        if (attempt + 1 < kAttempts) {
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
        }
    }
    return false;
}

std::string describe(const fs::path& path, const std::error_code& ec) {
    return std::format("{}: {}", path_to_utf8(path), ec.message());
}

}  // namespace

TextFile read_text_file(const fs::path& path) {
    std::error_code ec;
    const fs::file_status status = fs::status(path, ec);
    if (status.type() == fs::file_type::not_found) {
        return {};
    }
    if (ec) {
        return {std::nullopt, true, describe(path, ec)};  // can't even tell: never a first run
    }
    if (!fs::is_regular_file(status)) {
        return {std::nullopt, true, std::format("{}: not a file", path_to_utf8(path))};
    }
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        return {std::nullopt, true, std::format("{}: cannot open", path_to_utf8(path))};
    }
    std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (in.bad()) {
        return {std::nullopt, true, std::format("{}: cannot read", path_to_utf8(path))};
    }
    return {std::move(text), false, {}};
}

bool write_text_file(const fs::path& path, std::string_view text, std::string& error) {
    fs::path temp = path;
    temp += ".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        out.close();
        if (!out) {
            error = std::format("{}: cannot write", path_to_utf8(temp));
            std::error_code ignored;
            fs::remove(temp, ignored);
            return false;
        }
    }
    std::error_code ec;
    if (with_retries([&](std::error_code& e) { fs::rename(temp, path, e); }, ec)) {
        return true;
    }
    error = describe(path, ec);
    std::error_code ignored;
    fs::remove(temp, ignored);
    return false;
}

bool remove_file(const fs::path& path, std::string& error) {
    std::error_code ec;
    if (with_retries([&](std::error_code& e) { fs::remove(path, e); }, ec)) {
        return true;  // fs::remove reports a missing file as no error
    }
    error = describe(path, ec);
    return false;
}

LoadedRoster load_roster(const fs::path& dir) {
    LoadedRoster loaded;
    if (dir.empty()) {
        return loaded;  // no settings folder: nothing is read or saved
    }
    const fs::path folder = dir / "pilots";
    for (std::size_t i = 0; i < loaded.paths.size(); ++i) {
        loaded.paths[i] = folder / std::format("slot{}.cfg", i + 1);
    }

    std::error_code ec;
    const fs::file_status status = fs::status(folder, ec);
    const bool have_folder = fs::is_directory(status);
    if (status.type() == fs::file_type::not_found) {
        ec.clear();  // not there yet: a first start
    }
    if (ec) {
        loaded.notes.push_back("cannot look for the pilots folder, pilots won't be saved: " + describe(folder, ec));
        return loaded;
    }
    if (!have_folder) {
        // The first start with pilots: bring over a hangar.cfg from before them, all at once.
        const fs::path hangar = dir / "hangar.cfg";
        const TextFile old = read_text_file(hangar);
        if (old.unreadable) {
            loaded.notes.push_back("cannot read " + old.error + "; trying again next time, pilots won't be saved");
            return loaded;
        }
        const std::vector<Pilot> pilots = old.text ? migrate_profile(parse_profile(*old.text)) : std::vector<Pilot>{};
        static_assert(kHulls.size() <= kPilotSlots, "every migrated hull needs a slot");
        const fs::path staging = dir / "pilots.tmp";
        fs::remove_all(staging, ec);  // what an interrupted start left
        if (!ec) {
            fs::create_directories(staging, ec);
        }
        bool done = !ec;
        std::string error = done ? std::string{} : describe(staging, ec);
        for (std::size_t i = 0; i < pilots.size() && done; ++i) {
            done = write_text_file(staging / loaded.paths[i].filename(), format_pilot(pilots[i]), error);
        }
        if (done) {
            done = with_retries([&](std::error_code& e) { fs::rename(staging, folder, e); }, ec);
            error = done ? std::string{} : describe(folder, ec);
        }
        if (!done) {
            std::error_code ignored;
            fs::remove_all(staging, ignored);
            for (std::size_t i = 0; i < pilots.size(); ++i) {
                loaded.roster.pilots[i] = pilots[i];  // flown this session, saved next time
            }
            loaded.notes.push_back("cannot make the pilots folder (" + error + "); trying again next time");
            return loaded;
        }
        if (old.text) {
            fs::path kept = hangar;
            kept += ".old";
            if (!with_retries([&](std::error_code& e) { fs::rename(hangar, kept, e); }, ec)) {
                loaded.notes.push_back("cannot rename " + describe(hangar, ec));  // harmless: never read again
            }
        }
        if (!pilots.empty()) {
            loaded.notes.push_back(std::format("hangar.cfg became {} pilot(s)", pilots.size()));
        }
    }

    for (std::size_t i = 0; i < loaded.paths.size(); ++i) {
        const TextFile file = read_text_file(loaded.paths[i]);
        if (file.unreadable) {
            loaded.roster.locked[i] = true;
            loaded.notes.push_back("cannot read " + file.error + "; it is left as it is");
        } else if (file.text) {
            loaded.roster.pilots[i] = parse_pilot(*file.text);
            if (!loaded.roster.pilots[i]) {
                loaded.roster.locked[i] = true;
                loaded.notes.push_back(path_to_utf8(loaded.paths[i]) + " isn't a pilot this game can read; it is left as it is");
            }
        }
        loaded.can_save[i] = !loaded.roster.locked[i];
    }
    return loaded;
}

bool save_slot(const LoadedRoster& loaded, int slot, const std::optional<Pilot>& pilot, std::string& error) {
    if (slot < 0 || slot >= kPilotSlots || !loaded.can_save[static_cast<std::size_t>(slot)]) {
        return false;
    }
    const fs::path& path = loaded.paths[static_cast<std::size_t>(slot)];
    return pilot ? write_text_file(path, format_pilot(*pilot), error) : remove_file(path, error);
}

}  // namespace shooter
