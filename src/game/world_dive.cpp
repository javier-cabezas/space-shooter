// What is under the field: the ship's dive, and the shots that it fires down there. See dive.hpp.

#include <algorithm>

#include "game/world.hpp"

namespace shooter {

void World::steer_dive(const PlayerInput& input, float dt) {
    if (!dives_) {
        return;
    }
    const bool was = dive_.down;
    dive_.update(input.dive, dt);
    if (dive_.down != was) {
        effects_.sound(dive_.down ? Sound::Dash : Sound::Dock, player_.position().x, 0.6f);
    }
}

void World::strike_below(Bullet& b) {
    for (Enemy& e : enemies_) {
        if (!e.dead && e.deep() && e.on_screen() && circles_overlap(b.pos, b.radius, e.pos, e.radius())) {
            strike(b, e);
            return;
        }
    }
    if (!mission_) {
        return;
    }
    for (Target& t : mission_->targets) {
        if (t.low && t.on_screen() && circles_overlap(b.pos, b.radius, t.pos, Target::kRadius)) {
            b.dead = true;
            effects_.hit(b);
            hit_target(*mission_, t);
            return;
        }
    }
}

}  // namespace shooter
