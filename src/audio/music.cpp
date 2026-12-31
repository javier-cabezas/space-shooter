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
    if (wanted == Music::None) {
        leave(0, kFadeSeconds);
        return;
    }
    std::uint64_t from = 0;
    if (wanted == Music::Flight && left_at_ > 0) {
        // On from the next phrase, so that it is a tune that starts and not the middle of one.
        const MusicSpec& spec = music_spec(wanted);
        const auto phrases = static_cast<std::uint64_t>(std::llround(spec.beats)) / kPhraseBeats;
        const auto done = static_cast<double>(left_at_) / static_cast<double>(frames_of(spec, kPhraseBeats));
        const auto next = static_cast<std::uint64_t>(std::ceil(done)) % phrases;
        from = frames_of(spec, static_cast<double>(next * kPhraseBeats));
    }
    std::optional<Voice> next = open(wanted, from);
    if (now_) {
        // What a menu let ring to its end doesn't hold up what comes after the menu.
        const bool held_up = std::ranges::any_of(leaving_, [](const Voice& v) { return v.lasts == kNever; });
        for (Voice& v : leaving_) {
            if (v.lasts == kNever) {
                v.lasts = 0;
                v.fade_step = 1.0f / (kFadeSeconds * kFrames);
            }
        }
        const MusicSpec& spec = music_spec(now_->music);
        const std::uint64_t length = frames_of(spec, spec.beats);
        const bool waiting = now_->wait > 0;
        if (wanted == Music::Hangar && !spec.loops) {
            // A run that is over: its last piece is heard to the end, and the menus' comes in under its echo.
            const std::uint64_t left = now_->wait + (now_->at < length ? length - now_->at : 0);
            if (next) {
                next->wait = left;
            }
            leave(kNever, 1.0f);
        } else if (waiting) {
            if (next) {
                next->wait = held_up ? 0 : now_->wait;
            }
            now_.reset();  // nobody has heard it yet
        } else if (on_the_beat(now_->music, wanted)) {
            const std::uint64_t beat = to_next_beat(*now_);
            if (next) {
                next->wait = beat;
            }
            leave(beat, spec.loops ? 0.2f : 1.2f);
        } else {
            leave(0, kFadeSeconds);
        }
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
    while (done < frames) {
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
        done += got;
        v.at += got;
        if (done < frames) {
            const std::uint64_t length = frames_of(spec, spec.beats);
            if (!spec.loops || got == 0 || v.stream->length() <= length) {
                v.fade = 0.0f;  // it is over
                return;
            }
            v.at = v.stream->length() - length;
            v.stream->seek(v.at);
        }
    }
}

void MusicPlayer::render(std::span<float> out) {
    std::ranges::fill(out, 0.0f);
    scratch_.resize(std::max(scratch_.size(), out.size()));
    for (Voice& v : leaving_) {
        render(v, out);
    }
    std::erase_if(leaving_, [](const Voice& v) { return v.fade <= 0.0f; });
    if (now_ && now_->fade > 0.0f) {
        render(*now_, out);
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
