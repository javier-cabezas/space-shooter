#include "game/sound.hpp"

#include <utility>

namespace shooter {

void SoundQueue::add(const SoundCue& cue) {
    Waiting& waiting = cues_[static_cast<std::size_t>(cue.sound)];
    if (cue.stop) {
        waiting = {.stop = true, .start = std::nullopt};  // nobody has heard what was to start before it
    } else if (!waiting.start || cue.gain > waiting.start->gain) {
        waiting.start = cue;
    }
}

std::vector<SoundCue> SoundQueue::take() {
    std::vector<SoundCue> out;
    for (std::size_t i = 0; i < kSounds; ++i) {
        const Waiting waiting = std::exchange(cues_[i], {});
        if (waiting.stop) {
            out.push_back({.sound = kSoundSpecs[i].sound, .stop = true});
        }
        if (waiting.start) {
            out.push_back(*waiting.start);
        }
    }
    return out;
}

}  // namespace shooter
