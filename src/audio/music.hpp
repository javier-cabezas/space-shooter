#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "game/music.hpp"

namespace shooter {

/// A piece of music being read: stereo at MusicPlayer::kRate, left and right by turns.
class MusicStream {
public:
    MusicStream() = default;
    MusicStream(const MusicStream&) = delete;
    MusicStream& operator=(const MusicStream&) = delete;
    virtual ~MusicStream() = default;

    /// How many frames there are.
    [[nodiscard]] virtual std::uint64_t length() const = 0;
    virtual void seek(std::uint64_t frame) = 0;
    /// Fills `out` with what comes next and returns how many frames that was: fewer only at the end.
    virtual std::size_t read(std::span<float> out) = 0;
};

using OpenMusic = std::function<std::unique_ptr<MusicStream>()>;

/// Plays the piece that goes with what is on the screen, and gets from one to the next: on the beat where both have
/// the same tempo, at once where something happens. It knows nothing of files or devices, like the Mixer it is part of.
class MusicPlayer {
public:
    static constexpr int kRate = 44100;

    /// `open` starts to read `music`, or returns nothing if it can't.
    void add(Music music, OpenMusic open) { open_[static_cast<std::size_t>(music)] = std::move(open); }

    /// Asks for `wanted`, each frame. `flight` is the number of the run under way, or 0: a new one starts its music
    /// from the top, and one that comes back to its own goes on near where it left. `behind` a menu it is dull and low.
    void play(Music wanted, std::uint64_t flight, bool behind);
    /// From 0 to 1, as the player sets it. It is reached within a few milliseconds.
    void set_volume(float volume);
    /// Fills `out` with the next frames, left and right by turns.
    void render(std::span<float> out);

    /// What is heard now, or about to be: the last piece that was started and isn't fading.
    [[nodiscard]] Music playing() const { return now_ ? now_->music : Music::None; }
    /// How far into its file that is.
    [[nodiscard]] std::uint64_t position() const { return now_ ? now_->at : 0; }

private:
    static constexpr std::uint64_t kNever = std::numeric_limits<std::uint64_t>::max();
    struct Voice {
        Music music = Music::None;
        std::unique_ptr<MusicStream> stream;
        std::uint64_t at = 0;
        std::uint64_t wait = 0;            // frames until it starts
        std::uint64_t lasts = kNever;      // frames until it starts to fade
        float fade = 1.0f;
        float fade_step = 0.0f;  // per frame, once it fades
    };

    /// Frames from where `v` is to its next beat.
    [[nodiscard]] static std::uint64_t to_next_beat(const Voice& v);
    [[nodiscard]] std::optional<Voice> open(Music music, std::uint64_t from);
    /// `now_` goes on for `frames` and then fades within `seconds`.
    void leave(std::uint64_t frames, float seconds);
    /// Fades the endings that were left to play out, or all that is on its way out.
    void hush(bool all);
    /// Where the flight's music goes on: the phrase after the one it was left in, so that it is a tune that starts.
    [[nodiscard]] std::uint64_t next_phrase() const;
    void render(Voice& v, std::span<float> out);

    std::array<OpenMusic, kMusicPieces> open_{};
    std::optional<Voice> now_;  // nothing once a piece that doesn't go round is over
    std::vector<Voice> leaving_;
    Music wanted_ = Music::None;
    std::uint64_t flight_ = 0;     // the last run there was
    std::uint64_t left_at_ = 0;  // where that run's flight music was left
    float volume_ = 1.0f;
    float volume_now_ = 1.0f;
    float behind_ = 0.0f;  // 1 is all the way behind a menu
    float behind_now_ = 0.0f;
    std::array<float, 4> dull_{};  // of its low-pass, two for each side
    std::vector<float> scratch_;
};

}  // namespace shooter
