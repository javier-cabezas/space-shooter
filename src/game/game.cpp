#include "game/game.hpp"

namespace shooter {

namespace {
constexpr float kRepeatDelay = 0.25f;  // seconds between selection steps while the stick is held
constexpr float kStickThreshold = 0.5f;
}  // namespace

Game::Game(const Options& options) : options_(options), menu_background_(options.seed) {
    if (options_.start_hull) {
        selected_ = *options_.start_hull;
        start_run(selected_);
    }
}

void Game::start_run(Hull hull) {
    // Each run gets its own seed so consecutive runs differ, but the sequence is reproducible.
    world_.emplace(hull, options_.seed + runs_ * 7919U);
    world_->set_auto_restart(options_.auto_restart);
    ++runs_;
    screen_ = Screen::Playing;
    screen_time_ = 0.0f;
}

void Game::tick(const PlayerInput& input) {
    const auto dt = static_cast<float>(World::kTickSeconds);
    screen_time_ += dt;
    switch (screen_) {
        case Screen::Select: {
            menu_background_.update(dt);
            const int step = input.move.x > kStickThreshold ? 1 : (input.move.x < -kStickThreshold ? -1 : 0);
            const int prev_step = prev_.move.x > kStickThreshold ? 1 : (prev_.move.x < -kStickThreshold ? -1 : 0);
            if (step != 0 && step != prev_step) {
                repeat_timer_ = kRepeatDelay;  // fresh press: move at once
                selected_ = static_cast<Hull>((static_cast<int>(selected_) + step + 3) % 3);
            } else if (step != 0 && (repeat_timer_ -= dt) <= 0.0f) {
                repeat_timer_ = kRepeatDelay;  // held: repeat
                selected_ = static_cast<Hull>((static_cast<int>(selected_) + step + 3) % 3);
            }
            if (!input.fire) {
                armed_ = true;
            }
            if (armed_ && input.fire && !prev_.fire) {
                start_run(selected_);
            }
            break;
        }
        case Screen::Playing:
            world_->tick(input);
            if (world_->run_finished()) {
                world_.reset();
                screen_ = Screen::Select;
                screen_time_ = 0.0f;
                armed_ = false;  // a held fire button from the run must not start the next one
            }
            break;
    }
    prev_ = input;
}

}  // namespace shooter
