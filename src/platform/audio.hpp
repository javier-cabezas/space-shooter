#pragma once

#include <SDL3/SDL.h>

#include <filesystem>
#include <memory>

#include "audio/mixer.hpp"
#include "game/sound.hpp"

namespace shooter {

/// Plays the game's sounds and music. Whatever goes wrong with it, a sound that is missing or a computer with
/// nothing to play on, is only a warning in the log: the game goes on without.
class Audio {
public:
    /// Loads the sounds and the music in `dir`/sounds and `dir`/music. Without `device` they are loaded, so a file that is missing is noticed,
    /// but nothing is played.
    Audio(const std::filesystem::path& dir, bool device);
    Audio(const Audio&) = delete;  // the device holds on to it
    Audio& operator=(const Audio&) = delete;

    void play(const SoundFrame& frame);
    /// Of the effects and of the music, in percent, as the options have them.
    void set_volume(int effects, int music);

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
