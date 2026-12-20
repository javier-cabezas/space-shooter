#include "game/world.hpp"

namespace shooter {

World::World(Hull hull, std::uint64_t seed)
    : player_(hull, {kWidth * 0.5f, kHeight - 110.0f}), background_(seed) {}

void World::tick(const PlayerInput& input) {
    const auto dt = static_cast<float>(kTickSeconds);
    player_.update(input, dt, play_bounds());
    background_.update(dt);
    ++ticks_;
}

}  // namespace shooter
