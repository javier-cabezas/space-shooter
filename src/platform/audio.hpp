#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>

#include "audio/mixer.hpp"
#include "game/sound.hpp"

namespace shooter {

/// Plays the game's sounds. Whatever goes wrong with it, a sound that is missing or a computer with
/// nothing to play on, is only a warning in the log: the game goes on without.
class Audio {
public:
    /// Loads the sounds in `dir`. Without `device` they are loaded, so a file that is missing is noticed,
    /// but nothing is played.
    Audio(const std::filesystem::path& dir, bool device);
    Audio(const Audio&) = delete;  // the device holds on to it
    Audio& operator=(const Audio&) = delete;

    void play(std::span<const SoundCue> cues);
    /// See Mixer::follow_run().
    void follow_run(std::uint64_t flight, bool waits);
    /// In percent, as the options have it.
    void set_volume(int percent);

private:
    struct StreamDeleter {
        void operator()(SDL_AudioStream* s) const { SDL_DestroyAudioStream(s); }  // closes the device too
    };
    static void SDLCALL feed(void* self, SDL_AudioStream* stream, int wanted, int total);

    // Once the device runs, its thread reads the mixer with the stream locked.
    Mixer mixer_;
    std::unique_ptr<SDL_AudioStream, StreamDeleter> stream_;  // goes first, so nothing reads the mixer any more
};

}  // namespace shooter
