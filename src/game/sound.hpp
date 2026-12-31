#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "game/music.hpp"

namespace shooter {

/// Every sound of the game. docs/audio/STYLE.md says what each is after.
enum class Sound {
    Laser,       // the Striker's gun, and the squadron's
    Flak,        // the Vanguard's, and a station's
    Bolt,        // the Phantom's
    Missile,
    EnemyShot,
    Hit,         // a shot lands
    Station,     // something hits what the mission looks after
    LancerAim,   // for as long as its line shows
    LancerBeam,
    Warning,     // a boss is coming
    SmallBlast,
    LargeBlast,
    HugeBlast,   // a boss
    Firework,
    Charge,      // the Rail Lance fills; it stops if the ship lets go
    Beam,        // and fires
    Bomb,
    Dome,        // the Bulwark
    Dash,        // Phase Drift
    Shield,      // a shield stops a shot, or breaks
    Ready,       // the special is
    PowerUp,
    Crate,
    LevelUp,
    Refuel,      // a fuel ring is full
    Catch,       // a parcel
    Gate,        // a gate of the lane
    Tick,        // the last seconds of its clock
    Alert,       // something is about to come where the ship is
    Dock,
    Won,
    Lost,
    HullHit,
    Radio,       // someone starts to speak
    MenuMove,
    MenuSelect,
    MenuBack,
    MenuRefused,
};

/// How a sound is played. Its takes are assets/baked/sounds/<name>_0.wav and on.
struct SoundSpec {
    Sound sound;
    std::string_view name;
    int takes = 1;
    float gap = 0.0f;       // seconds before it may start again, unless the next one is louder
    float vary = 0.0f;      // its pitch goes up or down by as much as this share, each time anew
    bool quiet = false;     // it gives way to the big moments
    float dip = 1.0f;       // a big moment: what is left of the quiet ones as it starts
    float dip_seconds = 0.0f;  // and how long they take to come back
};

inline constexpr std::array<SoundSpec, 38> kSoundSpecs{{
    {Sound::Laser, "laser", 4, 0.06f, 0.03f, true},
    {Sound::Flak, "flak", 4, 0.08f, 0.03f, true},
    {Sound::Bolt, "bolt", 4, 0.08f, 0.03f, true},
    {Sound::Missile, "missile", 3, 0.12f, 0.03f, true},
    {Sound::EnemyShot, "enemy_shot", 4, 0.09f, 0.03f, true},
    {Sound::Hit, "hit", 4, 0.07f, 0.2f, true},
    {Sound::Station, "station", 2, 0.15f, 0.05f},
    {Sound::LancerAim, "lancer_aim", 1, 0.2f},
    {Sound::LancerBeam, "lancer_beam", 2, 0.1f, 0.03f},
    {Sound::Warning, "warning", 1, 1.0f, 0.0f, false, 0.6f, 3.0f},
    {Sound::SmallBlast, "small_blast", 4, 0.05f, 0.04f},
    {Sound::LargeBlast, "large_blast", 3, 0.09f, 0.04f, false, 0.5f, 0.7f},
    {Sound::HugeBlast, "huge_blast", 1, 0.3f, 0.0f, false, 0.2f, 2.0f},
    {Sound::Firework, "firework", 3, 0.08f, 0.06f},
    {Sound::Charge, "charge", 1},
    {Sound::Beam, "beam", 1, 0.0f, 0.0f, false, 0.35f, 0.8f},
    {Sound::Bomb, "bomb", 1, 0.0f, 0.0f, false, 0.15f, 2.0f},
    {Sound::Dome, "dome", 1, 0.0f, 0.0f, false, 0.6f, 0.6f},
    {Sound::Dash, "dash", 1, 0.0f, 0.0f, false, 0.6f, 0.4f},
    {Sound::Shield, "shield", 1, 0.08f, 0.03f},
    {Sound::Ready, "ready", 1, 0.5f},
    {Sound::PowerUp, "power_up", 1, 0.05f, 0.0f, false, 0.6f, 0.6f},
    {Sound::Crate, "crate", 1, 0.05f, 0.0f, false, 0.6f, 0.8f},
    {Sound::LevelUp, "level_up", 1, 0.5f, 0.0f, false, 0.5f, 1.2f},
    {Sound::Refuel, "refuel", 1, 0.1f, 0.0f, false, 0.6f, 0.8f},
    {Sound::Catch, "catch", 1, 0.05f},
    {Sound::Gate, "gate", 1, 0.05f},
    {Sound::Tick, "tick", 1, 0.3f},
    {Sound::Alert, "alert", 1, 0.4f, 0.0f, false, 0.6f, 0.6f},
    {Sound::Dock, "dock", 1},
    {Sound::Won, "won", 1, 0.0f, 0.0f, false, 0.4f, 2.0f},
    {Sound::Lost, "lost", 1, 0.0f, 0.0f, false, 0.4f, 2.0f},
    {Sound::HullHit, "hull_hit", 1, 0.05f, 0.03f, false, 0.25f, 0.9f},
    {Sound::Radio, "radio", 1, 0.3f},
    {Sound::MenuMove, "menu_move", 1, 0.03f},
    {Sound::MenuSelect, "menu_select", 1, 0.03f},
    {Sound::MenuBack, "menu_back", 1, 0.03f},
    {Sound::MenuRefused, "menu_refused", 1, 0.1f},
}};
inline constexpr std::size_t kSounds = kSoundSpecs.size();
static_assert([] {
    for (std::size_t i = 0; i < kSounds; ++i) {
        if (static_cast<std::size_t>(kSoundSpecs[i].sound) != i) {
            return false;
        }
    }
    return static_cast<std::size_t>(Sound::MenuRefused) + 1 == kSounds;
}(), "kSoundSpecs must be in Sound order");

[[nodiscard]] constexpr const SoundSpec& sound_spec(Sound s) { return kSoundSpecs[static_cast<std::size_t>(s)]; }

/// One sound asked for.
struct SoundCue {
    Sound sound = Sound::MenuMove;
    float gain = 1.0f;
    float pitch = 1.0f;  // 2 is an octave up, and half as long
    float pan = 0.0f;    // -1 is the left side of the field, 1 the right
    bool stop = false;   // cuts it short instead
};

/// What was asked for since the platform last took it. Each sound is in it once, the loudest asked for:
/// ten machines blowing up in one frame are one explosion to the ear. A stop comes before a start that was
/// asked for after it. So it never grows, whether or not anybody takes it.
class SoundQueue {
public:
    void add(const SoundCue& cue);
    void clear() { cues_ = {}; }
    /// Hands over what is waiting.
    [[nodiscard]] std::vector<SoundCue> take();

private:
    struct Waiting {
        bool stop = false;
        std::optional<SoundCue> start;
    };
    std::array<Waiting, kSounds> cues_{};
};

/// What is to be heard after a frame, and what the run is up to by then.
struct SoundFrame {
    std::vector<SoundCue> run{};
    std::vector<SoundCue> menus{};
    std::uint64_t flight = 0;  // the number of the run that is under way or waits, or 0
    bool waits = false;        // it stands still behind a menu
    Music music = Music::None;
};

}  // namespace shooter
