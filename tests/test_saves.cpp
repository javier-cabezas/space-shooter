// Save files on disk: the pilots' slots, moving an old hangar.cfg over, and files that can't be read.

#include <atomic>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <random>
#include <string>
#include <system_error>

#include <catch2/catch_test_macros.hpp>

#include "core/utf8_path.hpp"
#include "game/hangar.hpp"
#include "game/pilot.hpp"
#include "game/saves.hpp"

using namespace shooter;
namespace fs = std::filesystem;

namespace {

/// A fresh, empty folder under the system's temp folder, removed again at the end of the test.
class TempDir {
public:
    explicit TempDir(std::string_view utf8_name = "space-shooter-test") {
        static std::atomic<int> count{0};
        path_ = fs::temp_directory_path() /
                path_from_utf8(std::format("{}-{}-{}", utf8_name, std::random_device{}(), count++));
        fs::remove_all(path_);
        fs::create_directories(path_);
    }
    ~TempDir() {
        std::error_code ignored;
        fs::remove_all(path_, ignored);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
    [[nodiscard]] const fs::path& path() const { return path_; }

private:
    fs::path path_;
};

void write(const fs::path& path, std::string_view text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
    REQUIRE(out.good());
}

std::string read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

bool can_save_any(const LoadedRoster& loaded) {
    for (const bool b : loaded.can_save) {
        if (b) {
            return true;
        }
    }
    return false;
}

constexpr std::string_view kOldHangar =
    "# Space Shooter hangar\n"
    "version=1\n"
    "salvage=777\n"
    "aegis.armour=2\n"
    "wisp.paint=3\n"
    "wisp.trail=1\n";

}  // namespace

// ---------------------------------------------------------------- text files

TEST_CASE("a missing file is a first run, a folder in its place is unreadable") {
    const TempDir dir;
    const TextFile missing = read_text_file(dir.path() / "settings.cfg");
    CHECK_FALSE(missing.text.has_value());
    CHECK_FALSE(missing.unreadable);

    fs::create_directory(dir.path() / "settings.cfg");
    const TextFile folder = read_text_file(dir.path() / "settings.cfg");
    CHECK_FALSE(folder.text.has_value());
    CHECK(folder.unreadable);
    CHECK_FALSE(folder.error.empty());
}

TEST_CASE("a file is written whole and replaces the one before, leaving no temporary file") {
    const TempDir dir;
    const fs::path file = dir.path() / "settings.cfg";
    std::string error;
    REQUIRE(write_text_file(file, "first\n", error));
    REQUIRE(write_text_file(file, "second\n", error));
    CHECK(read(file) == "second\n");
    CHECK(read_text_file(file).text == "second\n");
    CHECK_FALSE(fs::exists(dir.path() / "settings.cfg.tmp"));

    std::string big;
    for (int i = 0; big.size() < 10'000; ++i) {
        big += std::format("line {}\n", i);  // several reads' worth, none alike
    }
    REQUIRE(write_text_file(file, big, error));
    CHECK(read_text_file(file).text == big);
    REQUIRE(write_text_file(file, "", error));
    CHECK(read_text_file(file).text == "");

    REQUIRE(remove_file(file, error));
    CHECK_FALSE(fs::exists(file));
    CHECK(remove_file(file, error));  // already gone counts as removed
}

TEST_CASE("a write that can't land reports why and leaves no temporary file") {
    const TempDir dir;
    const fs::path file = dir.path() / "taken";
    fs::create_directories(file / "inside");  // a full folder where the file should go
    std::string error;
    CHECK_FALSE(write_text_file(file, "text", error));
    CHECK_FALSE(error.empty());
    CHECK_FALSE(fs::exists(dir.path() / "taken.tmp"));
    CHECK(fs::is_directory(file / "inside"));
}

// ---------------------------------------------------------------- the pilots' slots

TEST_CASE("pilots are saved to their slots, read back, and removed when deleted") {
    const TempDir dir;
    LoadedRoster loaded = load_roster(dir.path());
    CHECK(fs::is_directory(dir.path() / "pilots"));
    for (std::size_t i = 0; i < kPilotSlots; ++i) {
        CHECK_FALSE(loaded.roster.pilots[i].has_value());
        CHECK_FALSE(loaded.roster.locked[i]);
        CHECK(loaded.can_save[i]);
    }

    Pilot nova = new_pilot(Hull::Wisp, "NOVA");
    nova.salvage = 1234;
    nova.outfit.paint = 2;
    std::string error;
    REQUIRE(save_slot(loaded, 0, nova, error));
    REQUIRE(save_slot(loaded, kPilotSlots - 1, new_pilot(Hull::Aegis, "RAVEN"), error));
    CHECK(fs::exists(dir.path() / "pilots" / "slot1.cfg"));
    CHECK(fs::exists(dir.path() / "pilots" / "slot6.cfg"));

    loaded = load_roster(dir.path());
    REQUIRE(loaded.roster.pilots[0].has_value());
    CHECK(*loaded.roster.pilots[0] == nova);
    REQUIRE(loaded.roster.pilots[kPilotSlots - 1].has_value());
    CHECK(loaded.roster.pilots[kPilotSlots - 1]->name == "RAVEN");

    REQUIRE(save_slot(loaded, 0, std::nullopt, error));
    CHECK_FALSE(fs::exists(dir.path() / "pilots" / "slot1.cfg"));
    CHECK_FALSE(load_roster(dir.path()).roster.pilots[0].has_value());

    CHECK_FALSE(save_slot(loaded, -1, nova, error));
    CHECK_FALSE(save_slot(loaded, kPilotSlots, nova, error));
}

TEST_CASE("a slot file that can't be read, isn't a pilot or is from a newer game is locked and kept") {
    const TempDir dir;
    fs::create_directories(dir.path() / "pilots");
    const fs::path garbage = dir.path() / "pilots" / "slot2.cfg";
    const fs::path newer = dir.path() / "pilots" / "slot3.cfg";
    write(garbage, "\x01\x02 not a pilot");
    write(newer, std::format("version={}\nname=NOVA\nclass=lance\n", Pilot::kVersion + 1));
    fs::create_directory(dir.path() / "pilots" / "slot4.cfg");  // unreadable

    const LoadedRoster loaded = load_roster(dir.path());
    for (const std::size_t i : {1U, 2U, 3U}) {
        CHECK(loaded.roster.locked[i]);
        CHECK_FALSE(loaded.roster.pilots[i].has_value());
        CHECK_FALSE(loaded.can_save[i]);
    }
    CHECK(loaded.can_save[0]);
    CHECK(loaded.warnings.size() == 3);

    std::string error;
    CHECK_FALSE(save_slot(loaded, 1, new_pilot(Hull::Lance, "ASH"), error));
    CHECK_FALSE(save_slot(loaded, 2, std::nullopt, error));
    CHECK(read(garbage) == "\x01\x02 not a pilot");
    CHECK(fs::exists(newer));
}

TEST_CASE("with no settings folder nothing is read or saved") {
    const LoadedRoster loaded = load_roster({});
    CHECK_FALSE(can_save_any(loaded));
    std::string error;
    CHECK_FALSE(save_slot(loaded, 0, new_pilot(Hull::Lance, "NOVA"), error));
}

TEST_CASE("saves work in a folder whose name isn't plain ASCII") {
    const TempDir dir("space-shooter-Jos\xC3\xA9-\xC3\xBC-\xE6\x98\x9F");
    write(dir.path() / "hangar.cfg", kOldHangar);
    LoadedRoster loaded = load_roster(dir.path());
    REQUIRE(loaded.roster.pilots[0].has_value());
    CHECK(loaded.can_save[0]);
    std::string error;
    REQUIRE(save_slot(loaded, 3, new_pilot(Hull::Lance, "JOSE"), error));
    loaded = load_roster(dir.path());
    REQUIRE(loaded.roster.pilots[3].has_value());
    CHECK(loaded.roster.pilots[3]->name == "JOSE");
    CHECK(path_to_utf8(loaded.paths[3]).find("Jos\xC3\xA9") != std::string::npos);
}

// ---------------------------------------------------------------- from the old hangar

TEST_CASE("an old hangar.cfg becomes pilots once, and is kept as hangar.cfg.old") {
    const TempDir dir;
    write(dir.path() / "hangar.cfg", kOldHangar);
    LoadedRoster loaded = load_roster(dir.path());

    REQUIRE(loaded.roster.pilots[0].has_value());
    CHECK(loaded.roster.pilots[0]->hull == Hull::Aegis);
    // Its two armour levels come back as salvage, with the unspent 777.
    CHECK(loaded.roster.pilots[0]->outfit.parts == stock_parts());
    CHECK(loaded.roster.pilots[0]->salvage == kUpgradeCosts[0] + kUpgradeCosts[1] + 777);
    REQUIRE(loaded.roster.pilots[1].has_value());
    CHECK(loaded.roster.pilots[1]->hull == Hull::Wisp);
    CHECK(loaded.roster.pilots[1]->outfit.paint == 3);
    CHECK_FALSE(loaded.roster.pilots[2].has_value());
    for (const bool b : loaded.can_save) {
        CHECK(b);
    }
    CHECK_FALSE(fs::exists(dir.path() / "hangar.cfg"));
    CHECK(read(dir.path() / "hangar.cfg.old") == kOldHangar);
    CHECK_FALSE(fs::exists(dir.path() / "pilots.tmp"));
    CHECK(fs::exists(dir.path() / "pilots" / "slot1.cfg"));
    CHECK(loaded.warnings.empty());
    CHECK(loaded.notes.size() == 1);

    // Once there is a pilots folder, a hangar.cfg (copied back, say) is never read again, and
    // a pilot deleted since isn't brought back.
    std::string error;
    REQUIRE(save_slot(loaded, 1, std::nullopt, error));
    write(dir.path() / "hangar.cfg", kOldHangar);
    loaded = load_roster(dir.path());
    CHECK(loaded.roster.pilots[0].has_value());
    CHECK_FALSE(loaded.roster.pilots[1].has_value());
    CHECK(fs::exists(dir.path() / "hangar.cfg"));
}

TEST_CASE("an empty hangar.cfg makes no pilots and is still put aside") {
    const TempDir dir;
    write(dir.path() / "hangar.cfg", "");
    const LoadedRoster loaded = load_roster(dir.path());
    for (const auto& p : loaded.roster.pilots) {
        CHECK_FALSE(p.has_value());
    }
    CHECK(can_save_any(loaded));
    CHECK_FALSE(fs::exists(dir.path() / "hangar.cfg"));
    CHECK(fs::exists(dir.path() / "hangar.cfg.old"));
}

TEST_CASE("what an interrupted first start left behind is cleared") {
    const TempDir dir;
    write(dir.path() / "hangar.cfg", kOldHangar);
    fs::create_directories(dir.path() / "pilots.tmp");
    write(dir.path() / "pilots.tmp" / "slot1.cfg", "half a file");
    write(dir.path() / "pilots.tmp" / "slot5.cfg", "version=1\nname=GHOST\nclass=lance\n");
    const LoadedRoster loaded = load_roster(dir.path());
    REQUIRE(loaded.roster.pilots[0].has_value());
    CHECK(loaded.roster.pilots[0]->hull == Hull::Aegis);
    CHECK_FALSE(loaded.roster.pilots[4].has_value());  // not a pilot the old hangar made
    CHECK_FALSE(fs::exists(dir.path() / "pilots.tmp"));
}

TEST_CASE("a move from hangar.cfg that fails changes nothing on disk and saves nothing") {
    const TempDir dir;
    write(dir.path() / "hangar.cfg", kOldHangar);
    write(dir.path() / "pilots", "a file where the folder should go");  // the folder can't be made
    const LoadedRoster loaded = load_roster(dir.path());

    // This session flies the pilots, but none of them, nor any new one, is written.
    REQUIRE(loaded.roster.pilots[0].has_value());
    CHECK(loaded.roster.pilots[0]->hull == Hull::Aegis);
    CHECK_FALSE(can_save_any(loaded));
    CHECK_FALSE(loaded.warnings.empty());
    std::string error;
    CHECK_FALSE(save_slot(loaded, 3, new_pilot(Hull::Lance, "NOVA"), error));

    CHECK(read(dir.path() / "hangar.cfg") == kOldHangar);  // tried again next time
    CHECK_FALSE(fs::exists(dir.path() / "hangar.cfg.old"));
    CHECK_FALSE(fs::exists(dir.path() / "pilots.tmp"));
    CHECK(fs::is_regular_file(dir.path() / "pilots"));
}

TEST_CASE("a hangar.cfg that can't be read is left alone and nothing is saved") {
    const TempDir dir;
    fs::create_directory(dir.path() / "hangar.cfg");  // unreadable
    const LoadedRoster loaded = load_roster(dir.path());
    CHECK_FALSE(can_save_any(loaded));
    CHECK_FALSE(loaded.warnings.empty());
    CHECK_FALSE(fs::exists(dir.path() / "pilots"));
    CHECK(fs::is_directory(dir.path() / "hangar.cfg"));
}

TEST_CASE("text is added to the end of a file, after a header only when the file is new or empty") {
    const TempDir dir;
    const fs::path path = dir.path() / "attempts.csv";
    std::string error;
    REQUIRE(append_text_file(path, "a,b\n", "1,2\n", false, error));
    REQUIRE(append_text_file(path, "a,b\n", "3,4\n5,6\n", false, error));
    CHECK(read(path) == "a,b\n1,2\n3,4\n5,6\n");
    write(path, "");
    REQUIRE(append_text_file(path, "a,b\n", "7,8\n", true, error));
    CHECK(read(path) == "a,b\n7,8\n");
    CHECK(error.empty());

    CHECK_FALSE(append_text_file(dir.path() / "missing" / "attempts.csv", "a\n", "1\n", false, error));
    CHECK_FALSE(error.empty());
    CHECK_FALSE(fs::exists(dir.path() / "missing"));
}

#ifdef __linux__
TEST_CASE("text that can't be written is reported") {
    std::string error;
    CHECK_FALSE(append_text_file("/dev/full", "a,b\n", "1,2\n", false, error));  // always out of space
    CHECK_FALSE(error.empty());
}
#endif
