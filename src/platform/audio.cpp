#include "platform/audio.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <string>
#include <utility>
#include <vector>

#include "core/utf8_path.hpp"

namespace shooter {

namespace {

/// The samples of a WAV file, mono at the mixer's rate, or nothing if it can't be read.
std::vector<float> load_wav(const std::filesystem::path& path) {
    const std::string name = path_to_utf8(path);
    SDL_AudioSpec spec{};
    std::uint8_t* raw = nullptr;
    std::uint32_t raw_bytes = 0;
    std::uint8_t* converted = nullptr;
    int bytes = 0;
    const SDL_AudioSpec wanted{SDL_AUDIO_F32, 1, Mixer::kRate};
    std::vector<float> samples;
    if (SDL_LoadWAV(name.c_str(), &spec, &raw, &raw_bytes) &&
        SDL_ConvertAudioSamples(&spec, raw, static_cast<int>(raw_bytes), &wanted, &converted, &bytes)) {
        if (bytes > 0) {
            samples.resize(static_cast<std::size_t>(bytes) / sizeof(float));
            std::memcpy(samples.data(), converted, samples.size() * sizeof(float));
        }
    } else {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "cannot load %s: %s", name.c_str(), SDL_GetError());
    }
    SDL_free(converted);
    SDL_free(raw);
    return samples;
}

}  // namespace

Audio::Audio(const std::filesystem::path& dir, bool device) {
    for (const SoundSpec& spec : kSoundSpecs) {
        for (int take = 0; take < spec.takes; ++take) {
            mixer_.add_take(spec.sound, load_wav(dir / std::format("{}_{}.wav", spec.name, take)));
        }
    }
    if (!device) {
        return;
    }
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");  // a shot is heard as it is fired
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "no sound: %s", SDL_GetError());
        return;
    }
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, Mixer::kRate};
    stream_.reset(SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, this));
    if (!stream_ || !SDL_ResumeAudioStreamDevice(stream_.get())) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "no sound: %s", SDL_GetError());
        stream_.reset();
    }
}

void SDLCALL Audio::feed(void* self, SDL_AudioStream* stream, int wanted, int /*total*/) {
    std::array<float, 512> chunk{};
    int left = wanted;
    while (left > 0) {
        static_cast<Audio*>(self)->mixer_.render(chunk);
        SDL_PutAudioStreamData(stream, chunk.data(), static_cast<int>(sizeof(chunk)));
        left -= static_cast<int>(sizeof(chunk));
    }
}

void Audio::play(std::span<const SoundCue> cues) {
    if (!stream_ || cues.empty()) {
        return;
    }
    SDL_LockAudioStream(stream_.get());
    for (const SoundCue& cue : cues) {
        mixer_.play(cue);
    }
    SDL_UnlockAudioStream(stream_.get());
}

void Audio::follow_run(std::uint64_t flight, bool waits) {
    if (stream_) {
        SDL_LockAudioStream(stream_.get());
        mixer_.follow_run(flight, waits);
        SDL_UnlockAudioStream(stream_.get());
    }
}

void Audio::set_volume(int percent) {
    if (stream_) {
        SDL_LockAudioStream(stream_.get());
        mixer_.set_volume(static_cast<float>(percent) / 100.0f);
        SDL_UnlockAudioStream(stream_.get());
    }
}

}  // namespace shooter
