#include "game/saves.hpp"

#include <array>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <format>
#include <memory>
#include <system_error>
#include <thread>
#include <utility>

#include "core/utf8_path.hpp"

namespace shooter {

namespace fs = std::filesystem;

namespace {

/// Runs `step` (which fills `ec`) until it succeeds, up to five times with waits of 15, 30, 60
/// and 120 ms between: a scanner or sync client often holds a just-written file or folder for
/// a moment. Success costs no wait at all.
template <typename Step>
bool with_retries(Step&& step, std::error_code& ec) {
    constexpr int kAttempts = 5;
    auto wait = std::chrono::milliseconds(15);
    for (int attempt = 0; attempt < kAttempts; ++attempt) {
        ec.clear();
        step(ec);
        if (!ec) {
            return true;
        }
        if (attempt + 1 < kAttempts) {
            std::this_thread::sleep_for(wait);
            wait *= 2;
        }
    }
    return false;
}

std::string describe(const fs::path& path, const std::error_code& ec) {
    return std::format("{}: {}", path_to_utf8(path), ec.message());
}

struct FileCloser {
    void operator()(std::FILE* file) const { std::fclose(file); }
};
using File = std::unique_ptr<std::FILE, FileCloser>;

/// Opens `path` to read or to write, in binary. On failure `ec` holds the OS's reason.
File open_file(const fs::path& path, bool write, std::error_code& ec) {
    std::FILE* file = nullptr;
#ifdef _WIN32
    // The wide-character path keeps non-ASCII folders working.
    if (const errno_t err = _wfopen_s(&file, path.c_str(), write ? L"wb" : L"rb"); err != 0) {
        ec.assign(err, std::generic_category());
        return nullptr;
    }
#else
    errno = 0;
    file = std::fopen(path.c_str(), write ? "wb" : "rb");
    if (file == nullptr) {
        ec.assign(errno != 0 ? errno : EIO, std::generic_category());
        return nullptr;
    }
#endif
    return File(file);
}

/// Removes what a failed write or migration left; a leftover is harmless, so a failure is
/// only retried, never reported.
void clean_up(const fs::path& path) {
    std::error_code ignored;
    with_retries([&](std::error_code& e) { fs::remove_all(path, e); }, ignored);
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
    File file;
    if (!with_retries([&](std::error_code& e) { file = open_file(path, false, e); }, ec)) {
        return {std::nullopt, true, describe(path, ec)};
    }
    // Read with stdio so a read error part-way (a cloud file that fails to download, a disk
    // error) is seen: a cut-short pilot would otherwise read as a valid one and be saved over.
    std::string text;
    std::array<char, 4096> buffer{};
    for (std::size_t got = 0; (got = std::fread(buffer.data(), 1, buffer.size(), file.get())) > 0;) {
        text.append(buffer.data(), got);
    }
    if (std::ferror(file.get()) != 0) {
        return {std::nullopt, true, std::format("{}: read error", path_to_utf8(path))};
    }
    return {std::move(text), false, {}};
}

bool write_text_file(const fs::path& path, std::string_view text, std::string& error) {
    fs::path temp = path;
    temp += ".tmp";
    std::error_code ec;
    File file;
    if (!with_retries([&](std::error_code& e) { file = open_file(temp, true, e); }, ec)) {
        error = describe(temp, ec);
        clean_up(temp);
        return false;
    }
    const bool written = std::fwrite(text.data(), 1, text.size(), file.get()) == text.size() &&
                         std::fflush(file.get()) == 0;
    const bool closed = std::fclose(file.release()) == 0;  // a full disk can show up only here
    if (!written || !closed) {
        error = std::format("{}: cannot write", path_to_utf8(temp));
        clean_up(temp);
        return false;
    }
    if (with_retries([&](std::error_code& e) { fs::rename(temp, path, e); }, ec)) {
        return true;
    }
    error = describe(path, ec);
    clean_up(temp);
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
        loaded.warnings.push_back("cannot look for the pilots folder, pilots won't be saved: " + describe(folder, ec));
        return loaded;
    }
    if (!have_folder) {
        // The first start with pilots: bring over a hangar.cfg from before them, all at once.
        const fs::path hangar = dir / "hangar.cfg";
        const TextFile old = read_text_file(hangar);
        if (old.unreadable) {
            loaded.warnings.push_back("cannot read " + old.error + "; trying again next time, pilots won't be saved");
            return loaded;
        }
        const std::vector<Pilot> pilots = old.text ? migrate_profile(parse_profile(*old.text)) : std::vector<Pilot>{};
        static_assert(kHulls.size() <= kPilotSlots, "every migrated hull needs a slot");
        const fs::path staging = dir / "pilots.tmp";
        // Clear what an interrupted start left, then make the staging folder; a folder just
        // removed can't be made again until a scanner lets go of it, so both are retried.
        bool done = with_retries([&](std::error_code& e) { fs::remove_all(staging, e); }, ec) &&
                    with_retries([&](std::error_code& e) { fs::create_directories(staging, e); }, ec);
        std::string error = done ? std::string{} : describe(staging, ec);
        for (std::size_t i = 0; i < pilots.size() && done; ++i) {
            done = write_text_file(staging / loaded.paths[i].filename(), format_pilot(pilots[i]), error);
        }
        if (done) {
            // Never rename over something already there: Windows replaces a file with the
            // folder where POSIX refuses, and neither should lose what that was.
            const fs::file_status there = fs::symlink_status(folder, ec);
            if (there.type() != fs::file_type::not_found) {
                done = false;
                error = path_to_utf8(folder) + ": something else is in the way";
            }
        }
        if (done) {
            done = with_retries([&](std::error_code& e) { fs::rename(staging, folder, e); }, ec);
            error = done ? std::string{} : describe(folder, ec);
        }
        if (!done) {
            clean_up(staging);
            for (std::size_t i = 0; i < pilots.size(); ++i) {
                loaded.roster.pilots[i] = pilots[i];  // flown this session, saved next time
            }
            loaded.warnings.push_back("cannot make the pilots folder (" + error + "); trying again next time");
            return loaded;
        }
        if (old.text) {
            fs::path kept = hangar;
            kept += ".old";
            if (!with_retries([&](std::error_code& e) { fs::rename(hangar, kept, e); }, ec)) {
                loaded.warnings.push_back("cannot rename " + describe(hangar, ec));  // harmless: never read again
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
            loaded.warnings.push_back("cannot read " + file.error + "; it is left as it is");
        } else if (file.text) {
            loaded.roster.pilots[i] = parse_pilot(*file.text);
            if (!loaded.roster.pilots[i]) {
                loaded.roster.locked[i] = true;
                loaded.warnings.push_back(path_to_utf8(loaded.paths[i]) + " isn't a pilot this game can read; it is left as it is");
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
