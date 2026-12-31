#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace shooter {

/// Every piece of music. docs/audio/STYLE.md says what each is after.
enum class Music {
    Hangar,       // the menus, the talks and the trader
    Flight,       // waves of enemies
    BossWarning,  // the three seconds before a boss
    Boss,
    Victory,  // a boss is beaten, or a mission won
    Defeat,
    None,  // quiet, for an explosion or a jingle to ring out
};

/// A piece is assets/baked/music/<name>.ogg. One that goes round has its own length in it, and before that a lead-in.
struct MusicSpec {
    Music music;
    std::string_view name;
    double bpm = 120.0;
    double beats = 0.0;  // how long it is; what it plays past that is only its echo
    bool loops = false;
};

inline constexpr std::array<MusicSpec, 6> kMusicSpecs{{
    {Music::Hangar, "hangar", 124.0, 96.0, true},
    {Music::Flight, "flight", 124.0, 256.0, true},
    {Music::BossWarning, "boss_warning", 140.0, 7.0},
    {Music::Boss, "boss", 140.0, 256.0, true},
    {Music::Victory, "victory", 124.0, 12.0},
    {Music::Defeat, "defeat", 124.0, 16.0},
}};
inline constexpr std::size_t kMusicPieces = kMusicSpecs.size();
static_assert([] {
    for (std::size_t i = 0; i < kMusicPieces; ++i) {
        if (static_cast<std::size_t>(kMusicSpecs[i].music) != i) {
            return false;
        }
    }
    return static_cast<std::size_t>(Music::None) == kMusicPieces;
}(), "kMusicSpecs must be in Music order");

/// Not for Music::None.
[[nodiscard]] constexpr const MusicSpec& music_spec(Music m) { return kMusicSpecs[static_cast<std::size_t>(m)]; }

}  // namespace shooter
