#include "game/saves.hpp"

#include <array>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <format>
#include <memory>
#include <system_error>
#include <thread>
#include <utility>

#ifdef _WIN32
#include <share.h>
#endif

#include "core/utf8_path.hpp"

namespace shooter {

namespace fs = std::filesystem;

namespace {

/// Errors that waiting won't cure, so they aren't retried.
bool lasting(const std::error_code& ec) {
    return ec == std::errc::no_such_file_or_directory || ec == std::errc::no_space_on_device ||
           ec == std::errc::read_only_file_system || ec == std::errc::not_a_directory ||
           ec == std::errc::file_exists || ec == std::errc::filename_too_long || ec == std::errc::invalid_argument;
}

/// Runs `step` (which fills `ec`) until it succeeds, up to five times with waits of 15, 30, 60
/// and 120 ms between: a scanner or sync client often holds a just-written file or folder for
/// a moment. Success costs no wait at all, and neither does an error waiting can't cure.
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
        if (lasting(ec)) {
            return false;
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

/// The C library's last error as an error code, or `fallback` if it left none.
std::error_code last_errno(std::errc fallback) {
    return errno != 0 ? std::error_code(errno, std::generic_category()) : std::make_error_code(fallback);
}

struct FileCloser {
    void operator()(std::FILE* file) const { std::fclose(file); }
};
using File = std::unique_ptr<std::FILE, FileCloser>;

enum class Mode { Read, Write, Append };

/// Opens `path` in binary. On failure `ec` holds the OS's reason.
File open_file(const fs::path& path, Mode mode, std::error_code& ec) {
    std::FILE* file = nullptr;
    errno = 0;
#ifdef _WIN32
    // The wide-character path keeps non-ASCII folders working. Others may read a file while it
    // is read or written (as with fstream), but only this game writes it.
    file = _wfsopen(path.c_str(), mode == Mode::Read ? L"rb" : (mode == Mode::Write ? L"wb" : L"ab"),
                    mode == Mode::Read ? _SH_DENYNO : _SH_DENYWR);
#else
    file = std::fopen(path.c_str(), mode == Mode::Read ? "rb" : (mode == Mode::Write ? "wb" : "ab"));
#endif
    if (file == nullptr) {
        ec = last_errno(std::errc::io_error);
        return nullptr;
    }
    return File(file);
}

/// Removes a temporary file a failed write left; a leftover is harmless, so a failure is only
/// retried, never reported.
void clean_up_file(const fs::path& path) {
    std::error_code ignored;
    with_retries([&](std::error_code& e) { fs::remove(path, e); }, ignored);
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
    if (!with_retries([&](std::error_code& e) { file = open_file(path, Mode::Read, e); }, ec)) {
        return {std::nullopt, true, describe(path, ec)};
    }
    // Read with stdio so a read error part-way (a cloud file that fails to download, a disk
    // error) is seen: a cut-short pilot would otherwise read as a valid one and be saved over.
    std::string text;
    std::array<char, 4096> buffer{};
    errno = 0;
    for (std::size_t got = 0; (got = std::fread(buffer.data(), 1, buffer.size(), file.get())) > 0;) {
        text.append(buffer.data(), got);
    }
    if (std::ferror(file.get()) != 0) {
        return {std::nullopt, true, describe(path, last_errno(std::errc::io_error))};
    }
    return {std::move(text), false, {}};
}

bool write_text_file(const fs::path& path, std::string_view text, std::string& error) {
    fs::path temp = path;
    temp += ".tmp";
    std::error_code ec;
    File file;
    if (!with_retries([&](std::error_code& e) { file = open_file(temp, Mode::Write, e); }, ec)) {
        error = describe(temp, ec);  // not made, so nothing to remove
        return false;
    }
    errno = 0;
    const bool written = (text.empty() || std::fwrite(text.data(), 1, text.size(), file.get()) == text.size()) &&
                         std::fflush(file.get()) == 0;
    const std::error_code write_error = last_errno(std::errc::io_error);  // before fclose changes it
    const bool closed = std::fclose(file.release()) == 0;  // a full disk can show up only here
    if (!written || !closed) {
        error = describe(temp, written ? last_errno(std::errc::io_error) : write_error);
        clean_up_file(temp);
        return false;
    }
    if (with_retries([&](std::error_code& e) { fs::rename(temp, path, e); }, ec)) {
        return true;
    }
    error = describe(path, ec);
    clean_up_file(temp);
    return false;
}

bool append_text_file(const fs::path& path, std::string_view header, std::string_view text, bool retry,
                      std::string& error) {
    std::error_code ec;
    File file;
    const auto open = [&](std::error_code& e) { file = open_file(path, Mode::Append, e); };
    if (retry) {
        with_retries(open, ec);
    } else {
        open(ec);
    }
    if (file == nullptr) {
        error = describe(path, ec);
        return false;
    }
    errno = 0;
    // Where a file opened to append starts out differs between systems, so go to its end first.
    const long before = std::fseek(file.get(), 0, SEEK_END) == 0 ? std::ftell(file.get()) : -1L;
    if (before < 0) {
        error = describe(path, last_errno(std::errc::io_error));
        return false;
    }
    std::string all(before == 0 ? header : std::string_view{});
    all += text;
    errno = 0;
    const bool written =
        std::fwrite(all.data(), 1, all.size(), file.get()) == all.size() && std::fflush(file.get()) == 0;
    const std::error_code write_error = last_errno(std::errc::io_error);  // before fclose changes it
    errno = 0;
    const bool closed = std::fclose(file.release()) == 0;
    if (written && closed) {
        return true;
    }
    error = describe(path, written ? last_errno(std::errc::io_error) : write_error);
    // Take back what did get written, so that trying again repeats nothing. Only ever shorten it.
    const auto length = static_cast<std::uintmax_t>(before);
    if (const std::uintmax_t now = fs::file_size(path, ec); !ec && now > length) {
        fs::resize_file(path, length, ec);
        if (ec) {
            error += std::format(" (and it keeps a cut-short line: {})", ec.message());
        }
    }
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
        const bool cleared = with_retries([&](std::error_code& e) { fs::remove_all(staging, e); }, ec);
        bool done = cleared && with_retries([&](std::error_code& e) { fs::create_directories(staging, e); }, ec);
        std::string error = done ? std::string{} : describe(staging, ec);
        for (std::size_t i = 0; i < pilots.size() && done; ++i) {
            done = write_text_file(staging / loaded.paths[i].filename(), format_pilot(pilots[i]), error);
        }
        if (done) {
            // Never rename over something already there: Windows lets the folder replace a file
            // where POSIX refuses, and neither should lose what that was. The check sits right
            // before each try, so nothing has time to appear in between.
            done = with_retries(
                [&](std::error_code& e) {
                    const fs::file_status there = fs::symlink_status(folder, e);
                    if (there.type() != fs::file_type::not_found) {
                        if (!e) {
                            e = std::make_error_code(std::errc::file_exists);
                        }
                        return;
                    }
                    e.clear();
                    fs::rename(staging, folder, e);
                },
                ec);
            error = done ? std::string{} : describe(folder, ec);
        }
        if (!done && cleared) {
            std::error_code ignored;  // a leftover is cleared on the next start
            with_retries([&](std::error_code& e) { fs::remove_all(staging, e); }, ignored);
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
