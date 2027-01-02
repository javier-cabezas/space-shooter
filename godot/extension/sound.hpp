#pragma once

#include <godot_cpp/classes/audio_frame.hpp>
#include <godot_cpp/classes/audio_stream.hpp>
#include <godot_cpp/classes/audio_stream_playback_resampled.hpp>
#include <godot_cpp/variant/string.hpp>

#include <atomic>
#include <memory>
#include <mutex>

#include "audio/mixer.hpp"

/// The game's own mixer, with its sounds and music, as a stream that Godot plays. The flight asks it for sounds, and
/// Godot's audio thread takes what comes out.
class ShooterSound : public godot::AudioStream {
    GDCLASS(ShooterSound, godot::AudioStream)

public:
    /// Reads every sound and piece of music in `folder`. Says how many could be read.
    int load(const godot::String& folder);
    void set_volume(float effects, float music);
    void play(const shooter::SoundFrame& frame);

    godot::Ref<godot::AudioStreamPlayback> _instantiate_playback() const override;
    godot::String _get_stream_name() const override { return "Shooter"; }
    double _get_length() const override { return 0.0; }

    struct Shared {
        std::mutex lock;
        shooter::Mixer mixer;
    };

protected:
    static void _bind_methods();

private:
    std::shared_ptr<Shared> shared_ = std::make_shared<Shared>();
};

class ShooterSoundPlayback : public godot::AudioStreamPlaybackResampled {
    GDCLASS(ShooterSoundPlayback, godot::AudioStreamPlaybackResampled)

public:
    void _start(double from) override;
    void _stop() override { playing_ = false; }
    bool _is_playing() const override { return playing_; }
    int32_t _mix_resampled(godot::AudioFrame* out, int32_t frames) override;
    float _get_stream_sampling_rate() const override { return static_cast<float>(shooter::Mixer::kRate); }

    std::shared_ptr<ShooterSound::Shared> shared;

protected:
    static void _bind_methods() {}

private:
    std::atomic<bool> playing_ = false;  // the sound's own thread asks for it
};
