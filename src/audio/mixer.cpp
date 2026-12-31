#include "audio/mixer.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace shooter {

namespace {

constexpr float kFadeFrames = 0.012f * Mixer::kRate;    // a sound that is cut short, or the volume
constexpr float kDuckFrames = 0.004f * Mixer::kRate;    // the quiet ones getting out of the way
constexpr float kLoudness = 1.9f;  // at full volume; what is above kKnee is rounded off
constexpr float kKnee = 0.6f;

/// Leaves everything under the knee alone and rounds off what is above it, so nothing clips.
float soft(float x) {
    const float a = std::abs(x);
    constexpr float kRoom = 0.98f - kKnee;
    return a < kKnee ? x : std::copysign(kKnee + kRoom * std::tanh((a - kKnee) / kRoom), x);
}

}  // namespace

void Mixer::add_take(Sound sound, std::vector<float> samples) {
    if (!samples.empty()) {
        takes_[static_cast<std::size_t>(sound)].push_back(std::move(samples));
    }
}

float Mixer::dip_now() const {
    if (dip_age_ >= dip_frames_) {
        return 1.0f;
    }
    return dip_ + (1.0f - dip_) * std::pow(dip_age_ / dip_frames_, 1.5f);
}

void Mixer::play(const SoundFrame& frame) {
    music_.play(frame.music, frame.flight, frame.waits && frame.music != Music::Hangar);
    if (frame.flight != 0 && frame.flight != flight_) {
        for (Voice& v : voices_) {
            v.stopping = v.stopping || v.of_run;
        }
        last_start_ = {};  // the new run's sounds don't wait for those of the old one
        flight_ = frame.flight;
    }
    for (const SoundCue& cue : frame.run) {
        play(cue, true);
    }
    for (Voice& v : voices_) {
        if (!v.of_run) {
            continue;
        }
        if (frame.waits && v.at <= 0.0) {
            v.fade = 0.0f;  // asked for as the run stopped: not a blip of it before it goes on
        }
        v.stopping = v.stopping || (v.held && frame.flight == 0);
        v.held = frame.waits;
    }
    for (const SoundCue& cue : frame.menus) {
        play(cue);
    }
}

void Mixer::play(const SoundCue& cue, bool of_run) {
    if (cue.stop) {
        stop(cue.sound);
        return;
    }
    const auto id = static_cast<std::size_t>(cue.sound);
    const auto& takes = takes_[id];
    if (takes.empty() || volume_ <= 0.0f || cue.gain <= 0.0f || cue.pitch <= 0.0f) {
        return;
    }
    const SoundSpec& spec = sound_spec(cue.sound);
    Start& last = last_start_[id];
    const auto gap = static_cast<std::uint64_t>(spec.gap * static_cast<float>(kRate));
    if (last.any && frame_ - last.frame < gap && cue.gain <= last.gain * 1.1f) {
        return;
    }
    if (voices_.size() >= kVoices) {
        // They are in the order they started in.
        auto out = std::ranges::find_if(voices_, &Voice::quiet);
        if (out == voices_.end()) {
            if (spec.quiet) {
                return;
            }
            out = voices_.begin();
        }
        voices_.erase(out);
    }
    last = {frame_, cue.gain, true};

    // Never the same take twice in a row.
    std::size_t take = 0;
    if (takes.size() > 1) {
        take = (last_take_[id] + 1 + rng_.next_u32() % (takes.size() - 1)) % takes.size();
    }
    last_take_[id] = take;

    Voice v{.sound = cue.sound, .take = take};
    v.step = static_cast<double>(cue.pitch * (1.0f + rng_.range(-spec.vary, spec.vary)));
    const float angle = (std::clamp(cue.pan, -1.0f, 1.0f) * kPanWidth + 1.0f) * std::numbers::pi_v<float> * 0.25f;
    v.left = cue.gain * std::cos(angle);
    v.right = cue.gain * std::sin(angle);
    v.quiet = spec.quiet;
    v.of_run = of_run;
    voices_.push_back(v);

    if (spec.dip < 1.0f && spec.dip < dip_now()) {
        dip_ = spec.dip;
        dip_age_ = 0.0f;
        dip_frames_ = spec.dip_seconds * static_cast<float>(kRate);
    }
}

void Mixer::stop(Sound sound) {
    for (Voice& v : voices_) {
        v.stopping = v.stopping || v.sound == sound;
    }
    last_start_[static_cast<std::size_t>(sound)] = {};
}

void Mixer::set_volume(float volume) {
    const float v = std::clamp(volume, 0.0f, 1.0f);
    volume_ = v * v;  // to the ear, half way down is then about half as loud
    if (voices_.empty()) {
        volume_now_ = volume_;
    }
}

void Mixer::render(std::span<float> out) {
    under_.resize(out.size());
    music_.render(under_);
    for (std::size_t i = 0; i + 1 < out.size(); i += 2) {
        duck_ += (dip_now() - duck_) / kDuckFrames;
        dip_age_ = std::min(dip_age_ + 1.0f, dip_frames_);
        volume_now_ += std::clamp(volume_ - volume_now_, -1.0f / kFadeFrames, 1.0f / kFadeFrames);
        float left = 0.0f;
        float right = 0.0f;
        for (Voice& v : voices_) {
            const auto& s = samples_of(v);
            const auto k = static_cast<std::size_t>(v.at);
            const bool out_of_it = v.held || v.stopping;
            if (k >= s.size() || (out_of_it && v.fade <= 0.0f)) {
                continue;
            }
            const auto part = static_cast<float>(v.at - static_cast<double>(k));
            const float next = k + 1 < s.size() ? s[k + 1] : 0.0f;
            const float x = (s[k] + (next - s[k]) * part) * v.fade * (v.quiet ? duck_ : 1.0f);
            left += x * v.left;
            right += x * v.right;
            v.at += v.step;
            v.fade = std::clamp(v.fade + (out_of_it ? -1.0f : 1.0f) / kFadeFrames, 0.0f, 1.0f);
        }
        // The music gives way to the big moments too, but only half as far.
        const float music = std::sqrt(duck_);
        out[i] = soft(left * volume_now_ * kLoudness + under_[i] * music);
        out[i + 1] = soft(right * volume_now_ * kLoudness + under_[i + 1] * music);
        ++frame_;
    }
    std::erase_if(voices_, [this](const Voice& v) {
        return (v.stopping && v.fade <= 0.0f) || v.at >= static_cast<double>(samples_of(v).size());
    });
}

}  // namespace shooter
