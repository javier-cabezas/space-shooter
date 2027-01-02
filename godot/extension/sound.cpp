#include "sound.hpp"

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/core/class_db.hpp>

#include <cstdint>
#include <cstring>
#include <format>
#include <string>
#include <vector>

#include "audio/vorbis.hpp"

using namespace godot;

namespace {

std::vector<std::uint8_t> read(const String& path) {
    const PackedByteArray bytes = FileAccess::get_file_as_bytes(path);
    return {bytes.ptr(), bytes.ptr() + bytes.size()};
}

/// The samples of one of the game's own WAV files: 16 bits, mono, at the mixer's rate.
std::vector<float> samples(const std::vector<std::uint8_t>& wav) {
    std::vector<float> out;
    for (std::size_t at = 12; at + 8 <= wav.size();) {
        std::uint32_t size = 0;
        std::memcpy(&size, &wav[at + 4], 4);
        if (std::memcmp(&wav[at], "data", 4) == 0) {
            const std::size_t count = std::min<std::size_t>(size, wav.size() - at - 8) / 2;
            out.resize(count);
            for (std::size_t i = 0; i < count; ++i) {
                std::int16_t s = 0;
                std::memcpy(&s, &wav[at + 8 + i * 2], 2);
                out[i] = static_cast<float>(s) / 32768.0f;
            }
            break;
        }
        at += std::size_t{8} + size + (size & 1U);
    }
    return out;
}

}  // namespace

int ShooterSound::load(const String& folder) {
    int good = 0;
    const std::scoped_lock hold(shared_->lock);
    for (const shooter::SoundSpec& spec : shooter::kSoundSpecs) {
        for (int take = 0; take < spec.takes; ++take) {
            auto take_samples = samples(read(folder + String(std::format("/sounds/{}_{}.wav.bin", spec.name, take).c_str())));
            good += take_samples.empty() ? 0 : 1;
            shared_->mixer.add_take(spec.sound, std::move(take_samples));
        }
    }
    for (const shooter::MusicSpec& spec : shooter::kMusicSpecs) {
        auto file = std::make_shared<const std::vector<std::uint8_t>>(read(folder + String(std::format("/music/{}.ogg.bin", spec.name).c_str())));
        if (file->empty() || !shooter::open_vorbis(file)) {
            continue;
        }
        ++good;
        shared_->mixer.music().add(spec.music, [file] { return shooter::open_vorbis(file); });
    }
    return good;
}

void ShooterSound::set_volume(float effects, float music) {
    const std::scoped_lock hold(shared_->lock);
    shared_->mixer.set_volume(effects);
    shared_->mixer.music().set_volume(music);
}

void ShooterSound::play(const shooter::SoundFrame& frame) {
    const std::scoped_lock hold(shared_->lock);
    shared_->mixer.play(frame);
}

Ref<AudioStreamPlayback> ShooterSound::_instantiate_playback() const {
    Ref<ShooterSoundPlayback> made;
    made.instantiate();
    made->shared = shared_;
    return made;
}

void ShooterSound::_bind_methods() {
    ClassDB::bind_method(D_METHOD("load", "folder"), &ShooterSound::load);
    ClassDB::bind_method(D_METHOD("set_volume", "effects", "music"), &ShooterSound::set_volume);
}

void ShooterSoundPlayback::_start(double) {
    begin_resample();
    playing_ = true;
}

int32_t ShooterSoundPlayback::_mix_resampled(AudioFrame* out, int32_t frames) {
    static_assert(sizeof(AudioFrame) == 2 * sizeof(float));
    if (!shared || frames <= 0) {
        return 0;
    }
    const std::scoped_lock hold(shared->lock);
    shared->mixer.render({reinterpret_cast<float*>(out), static_cast<std::size_t>(frames) * 2});
    return frames;
}
