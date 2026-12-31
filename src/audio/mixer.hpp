#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "audio/music.hpp"
#include "core/rng.hpp"
#include "game/sound.hpp"

namespace shooter {

/// Turns sound cues into a stereo signal, over the music. It knows nothing of files or devices, so it is tested without
/// either; platform/audio.cpp feeds it both.
class Mixer {
public:
    static constexpr int kRate = MusicPlayer::kRate;  // of the samples and of what comes out
    static constexpr std::size_t kVoices = 32;  // sounds at once; past that the oldest quiet one gives way
    static constexpr float kPanWidth = 0.6f;  // how far to a side the edge of the field is

    /// Adds a take of `sound`, mono at kRate.
    void add_take(Sound sound, std::vector<float> samples);
    [[nodiscard]] std::size_t takes(Sound sound) const { return takes_[static_cast<std::size_t>(sound)].size(); }

    /// Plays what a frame asks for. While the run waits so does what it was playing, and goes on with it.
    /// A new run drops what is left of the one before. One that ends rings out, unless it was waiting.
    void play(const SoundFrame& frame);
    /// Plays one sound, of the menus or of the run.
    void play(const SoundCue& cue, bool of_run = false);
    /// Lets `sound` go in a few milliseconds, without a click.
    void stop(Sound sound);
    /// Of the sounds, from 0 to 1, as the player sets it. It is reached within a few milliseconds. At 0 nothing starts.
    void set_volume(float volume);

    /// Fills `out` with the next frames, left and right by turns.
    void render(std::span<float> out);

    /// The music under the sounds. It has a volume of its own.
    [[nodiscard]] MusicPlayer& music() { return music_; }

    [[nodiscard]] std::size_t playing() const { return voices_.size(); }

private:
    struct Voice {
        Sound sound;
        std::size_t take = 0;
        double at = 0.0;
        double step = 1.0;
        float left = 0.0f;
        float right = 0.0f;
        bool quiet = false;
        float fade = 1.0f;
        bool of_run = false;
        bool held = false;      // fades out and waits there
        bool stopping = false;  // fades out and is gone
    };

    std::array<std::vector<std::vector<float>>, kSounds> takes_;
    std::array<std::size_t, kSounds> last_take_{};
    struct Start {
        std::uint64_t frame = 0;
        float gain = 0.0f;
        bool any = false;
    };
    std::array<Start, kSounds> last_start_{};
    std::vector<Voice> voices_;
    std::uint64_t frame_ = 0;
    std::uint64_t flight_ = 0;  // the last run there was
    // What is left of the quiet sounds: `dip_` as a big one starts, and back to all of it `dip_frames_` later.
    float dip_ = 1.0f;
    float dip_age_ = 0.0f;
    float dip_frames_ = 0.0f;
    float duck_ = 1.0f;  // follows that, without a click
    float volume_ = 1.0f;
    float volume_now_ = 1.0f;
    Rng rng_{0x50c1a1};
    MusicPlayer music_;
    std::vector<float> under_;  // the music of this stretch

    [[nodiscard]] const std::vector<float>& samples_of(const Voice& v) const {
        return takes_[static_cast<std::size_t>(v.sound)][v.take];
    }
    [[nodiscard]] float dip_now() const;
};

}  // namespace shooter
