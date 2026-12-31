#include "audio/music.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace shooter {

namespace {

constexpr float kFrames = MusicPlayer::kRate;  // in a second
constexpr float kFadeSeconds = 0.35f;
constexpr float kVolumeFrames = 0.012f * kFrames;
constexpr float kBehindFrames = 0.25f * kFrames;
constexpr float kBehindGain = 0.5f;
constexpr float kBehindHz = 700.0f;
constexpr float kFileGain = 2.0f;  // GAIN in tools/audio/music/render.py
constexpr float kDefaultVolume = 0.8f;  // of the options: there the pieces are as loud as they were balanced
constexpr float kLoudness = 1.0f / (kFileGain * kDefaultVolume * kDefaultVolume);
constexpr std::uint64_t kPhraseBeats = 16;

std::uint64_t frames_of(const MusicSpec& spec, double beats) {
    return static_cast<std::uint64_t>(std::llround(beats * 60.0 / spec.bpm * MusicPlayer::kRate));
}

/// The pieces that go into each other on the beat.
bool on_the_beat(Music from, Music to) {
    return (to == Music::Hangar || to == Music::Flight) && from != Music::None &&
           music_spec(from).bpm == music_spec(to).bpm;
}

/// What a run ends with. The menus let it play out.
bool is_ending(Music m) { return m == Music::Victory || m == Music::Defeat; }

}  // namespace

std::uint64_t MusicPlayer::to_next_beat(const Voice& v) {
    const MusicSpec& spec = music_spec(v.music);
    const double beat = 60.0 / spec.bpm * kRate;
    const auto next = static_cast<std::uint64_t>(std::llround(std::ceil(static_cast<double>(v.at) / beat) * beat));
    return next > v.at ? next - v.at : 0;
}

std::optional<MusicPlayer::Voice> MusicPlayer::open(Music music, std::uint64_t from) {
    const OpenMusic& open = open_[static_cast<std::size_t>(music)];
    std::unique_ptr<MusicStream> stream = open ? open() : nullptr;
    if (!stream || stream->length() == 0) {
        return std::nullopt;
    }
    Voice v{.music = music, .stream = std::move(stream), .at = from};
    if (from > 0) {
        v.stream->seek(from);
    }
    return v;
}

void MusicPlayer::leave(std::uint64_t frames, float seconds) {
    if (!now_) {
        return;
    }
    if (now_->wait == 0 || now_->wait < frames) {  // else it is never heard
        now_->lasts = frames;
        now_->fade_step = 1.0f / (seconds * kFrames);
        leaving_.push_back(std::move(*now_));
    }
    now_.reset();
}

void MusicPlayer::hush(bool all) {
    for (Voice& v : leaving_) {
        if (all || v.lasts == kNever) {
            v.lasts = 0;
            v.fade_step = std::max(v.fade_step, 1.0f / (kFadeSeconds * kFrames));
        }
    }
}

std::uint64_t MusicPlayer::next_phrase() const {
    const MusicSpec& spec = music_spec(Music::Flight);
    const auto phrases = static_cast<std::uint64_t>(std::llround(spec.beats)) / kPhraseBeats;
    const auto done = static_cast<double>(left_at_) / static_cast<double>(frames_of(spec, kPhraseBeats));
    const auto next = static_cast<std::uint64_t>(std::ceil(done)) % phrases;
    return frames_of(spec, static_cast<double>(next * kPhraseBeats));
}

void MusicPlayer::play(Music wanted, std::uint64_t flight, bool behind) {
    behind_ = behind ? 1.0f : 0.0f;
    const bool new_flight = flight != 0 && flight != flight_;
    if (new_flight) {
        flight_ = flight;
        left_at_ = 0;
    }
    if (wanted == wanted_ && !(new_flight && wanted != Music::Hangar)) {
        return;
    }
    wanted_ = wanted;
    if (now_ && now_->music == Music::Flight && !new_flight && now_->wait == 0) {
        left_at_ = now_->at;
    }
    // An ending that a menu let play out doesn't hold up what comes after the menu.
    const bool held_up = std::ranges::any_of(leaving_, [](const Voice& v) { return v.lasts == kNever; });
    hush(false);
    if (wanted == Music::None) {
        hush(true);
        leave(0, kFadeSeconds);
        return;
    }
    std::optional<Voice> next = open(wanted, wanted == Music::Flight ? next_phrase() : 0);
    std::uint64_t wait = 0;
    if (now_ && wanted == Music::Hangar && is_ending(now_->music)) {
        // It is heard to the end, and the menus' music comes in under its echo.
        const MusicSpec& spec = music_spec(now_->music);
        const std::uint64_t length = frames_of(spec, spec.beats);
        wait = now_->at < length ? length - now_->at : 0;
        leave(kNever, kFadeSeconds);
    } else if (now_ && on_the_beat(now_->music, wanted)) {
        if (now_->wait > 0) {
            wait = held_up ? 0 : now_->wait;  // nobody has heard it yet: in its place, on the same beat
            now_.reset();
        } else {
            wait = to_next_beat(*now_);
            leave(wait, music_spec(now_->music).loops ? 0.2f : 1.2f);
        }
    } else {
        hush(true);
        leave(0, kFadeSeconds);
    }
    if (next) {
        next->wait = wait;
    }
    now_ = std::move(next);
}

void MusicPlayer::set_volume(float volume) {
    const float v = std::clamp(volume, 0.0f, 1.0f);
    volume_ = v * v;  // like the sounds'
    if (!now_ && leaving_.empty()) {
        volume_now_ = volume_;
    }
}

void MusicPlayer::render(Voice& v, std::span<float> out) {
    const std::uint64_t frames = out.size() / 2;
    std::uint64_t done = std::min(v.wait, frames);
    v.wait -= done;
    const MusicSpec& spec = music_spec(v.music);
    const std::uint64_t end = v.stream->length();
    const std::uint64_t length = frames_of(spec, spec.beats);
    while (done < frames) {
        if (spec.loops && v.at >= end && end > length) {
            v.at = end - length;
            v.stream->seek(v.at);
        }
        const std::span<float> rest = std::span(scratch_).first(static_cast<std::size_t>(frames - done) * 2);
        const std::size_t got = v.stream->read(rest);
        for (std::size_t i = 0; i < got; ++i) {
            if (v.lasts == 0) {
                v.fade = std::max(v.fade - v.fade_step, 0.0f);
            } else if (v.lasts != kNever) {
                --v.lasts;
            }
            const std::size_t to = (static_cast<std::size_t>(done) + i) * 2;
            out[to] += rest[i * 2] * v.fade;
            out[to + 1] += rest[i * 2 + 1] * v.fade;
        }
        if (got == 0) {
            v.fade = 0.0f;  // it is over
            return;
        }
        done += got;
        v.at += got;
    }
}

void MusicPlayer::render(std::span<float> out) {
    std::ranges::fill(out, 0.0f);
    scratch_.resize(std::max(scratch_.size(), out.size()));
    for (Voice& v : leaving_) {
        render(v, out);
    }
    std::erase_if(leaving_, [](const Voice& v) { return v.fade <= 0.0f; });
    if (now_) {
        render(*now_, out);
        if (now_->fade <= 0.0f) {
            now_.reset();
        }
    }
    constexpr float kDull = 1.0f - 1.0f / (1.0f + 2.0f * std::numbers::pi_v<float> * kBehindHz / kFrames);
    for (std::size_t i = 0; i + 1 < out.size(); i += 2) {
        volume_now_ += std::clamp(volume_ - volume_now_, -1.0f / kVolumeFrames, 1.0f / kVolumeFrames);
        behind_now_ += std::clamp(behind_ - behind_now_, -1.0f / kBehindFrames, 1.0f / kBehindFrames);
        for (std::size_t side = 0; side < 2; ++side) {
            float& x = out[i + side];
            float& a = dull_[side];
            float& b = dull_[side + 2];
            a += (x - a) * kDull;
            b += (a - b) * kDull;
            x = (x + (b * kBehindGain - x) * behind_now_) * volume_now_ * kLoudness;
        }
    }
}

}  // namespace shooter
