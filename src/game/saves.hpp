#pragma once

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "game/pilot.hpp"

namespace shooter {

// Save files on disk: reading and safely writing small text files, and the pilots' save slots.
// Plain std::filesystem, so it is tested without SDL. Paths are std::filesystem::path; build
// them from SDL's UTF-8 strings with path_from_utf8 so non-ASCII folders work on Windows.

/// A file's text, or why there is none.
struct TextFile {
    std::optional<std::string> text;
    bool unreadable = false;  // the file is there (or may be) but could not be read
    std::string error;        // why, when unreadable
};

/// Reads a whole file. A missing file is no text and not unreadable (a first run); anything
/// else that stops the read (a lock held by a sync client or a virus scanner, permissions, a
/// disk error, a folder where the file should be, or not even being able to tell whether it is
/// there) is unreadable.
[[nodiscard]] TextFile read_text_file(const std::filesystem::path& path);

/// Writes `text` to a temporary file beside `path`, then renames it over `path`, so a crash or
/// a full disk part-way through leaves the previous file whole. The rename gets a few short
/// tries, as a scanner or sync client often holds a just-written file for a moment. False (and
/// `error` says why) if it failed; the temporary file is then removed.
bool write_text_file(const std::filesystem::path& path, std::string_view text, std::string& error);

/// Adds `text` to the end of the file at `path`, after `header` if the file is new or empty. For a
/// log: opening it gets the short retries only with `retry`, as they would hold up a game in
/// flight. False (and `error` says why) if it failed; what was written of it is then taken back if
/// it can be, so that the caller may try again later.
bool append_text_file(const std::filesystem::path& path, std::string_view header, std::string_view text, bool retry,
                      std::string& error);

/// Removes a file, with the same short retries. A file already gone counts as removed.
bool remove_file(const std::filesystem::path& path, std::string& error);

/// The pilots' save slots: `<dir>/pilots/slot1.cfg` to `slot6.cfg`.
struct LoadedRoster {
    Roster roster;
    std::array<std::filesystem::path, kPilotSlots> paths;
    /// False for a locked slot, and for every slot when the folder couldn't be made or a
    /// migration failed (so nothing written now can stop the next start from trying again).
    std::array<bool, kPilotSlots> can_save{};
    /// What was done, and what went wrong, for the log.
    std::vector<std::string> notes;
    std::vector<std::string> warnings;
};

/// Loads the pilots from `dir` (the per-user settings folder). The first time, when there is no
/// pilots folder yet, a `hangar.cfg` from before pilots is turned into pilots: they are written
/// into `pilots.tmp`, which is renamed to `pilots` only once every file is written, so a crash
/// or a failed write leaves things as they were and the next start tries again. `hangar.cfg` is
/// then renamed `hangar.cfg.old`.
[[nodiscard]] LoadedRoster load_roster(const std::filesystem::path& dir);

/// Writes `pilot` to `slot`'s file, or removes the file when the slot is empty. Does nothing
/// (and returns false) where the slot may not be saved.
bool save_slot(const LoadedRoster& loaded, int slot, const std::optional<Pilot>& pilot, std::string& error);

}  // namespace shooter
