#include "game/sound.hpp"

namespace shooter {

void SoundQueue::add(const SoundCue& cue) {
    auto& waiting = cues_[static_cast<std::size_t>(cue.sound)];
    // A stop and a start don't mix: the later of the two is what holds.
    if (!waiting || cue.stop || waiting->stop || cue.gain > waiting->gain) {
        waiting = cue;
    }
}

std::vector<SoundCue> SoundQueue::take() {
    std::vector<SoundCue> out;
    for (auto& cue : cues_) {
        if (cue) {
            out.push_back(*cue);
            cue.reset();
        }
    }
    return out;
}

}  // namespace shooter
