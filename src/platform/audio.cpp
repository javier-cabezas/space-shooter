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

#include "audio/vorbis.hpp"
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

/// What is in a file, or nothing if it can't be read.
std::vector<std::uint8_t> load_file(const std::filesystem::path& path) {
    const std::string name = path_to_utf8(path);
    std::size_t size = 0;
    auto* data = static_cast<std::uint8_t*>(SDL_LoadFile(name.c_str(), &size));
    if (data == nullptr) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "cannot load %s: %s", name.c_str(), SDL_GetError());
        return {};
    }
    if (size == 0) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s is empty", name.c_str());
    }
    std::vector<std::uint8_t> bytes(data, data + size);
    SDL_free(data);
    return bytes;
}

}  // namespace

Audio::Audio(const std::filesystem::path& dir, bool device) {
    for (const SoundSpec& spec : kSoundSpecs) {
        for (int take = 0; take < spec.takes; ++take) {
            mixer_.add_take(spec.sound, load_wav(dir / "sounds" / std::format("{}_{}.wav", spec.name, take)));
        }
    }
    for (const MusicSpec& spec : kMusicSpecs) {
        const auto path = dir / "music" / std::format("{}.ogg", spec.name);
        auto file = std::make_shared<const std::vector<std::uint8_t>>(load_file(path));
        if (file->empty()) {
            continue;
        }
        if (!open_vorbis(file)) {
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "cannot play %s", path_to_utf8(path).c_str());
            continue;
        }
        // Kept as it is and unpacked while it plays: all of it at once would take a hundred megabytes.
        mixer_.music().add(spec.music, [file = std::move(file)] { return open_vorbis(file); });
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

void Audio::play(const SoundFrame& frame) {
    if (stream_) {
        SDL_LockAudioStream(stream_.get());
        // All of it at once: the device must not play half a frame. A piece of music that starts is opened in here too,
        // which takes under a millisecond of the eleven that the device has in hand.
        mixer_.play(frame);
        SDL_UnlockAudioStream(stream_.get());
    }
}

void Audio::set_volume(int effects, int music) {
    if (stream_) {
        SDL_LockAudioStream(stream_.get());
        mixer_.set_volume(static_cast<float>(effects) / 100.0f);
        mixer_.music().set_volume(static_cast<float>(music) / 100.0f);
        SDL_UnlockAudioStream(stream_.get());
    }
}

}  // namespace shooter
