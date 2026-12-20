#pragma once

#include <cassert>
#include <concepts>

namespace shooter {

/// Fixed-timestep accumulator: feeds real frame time in, calls `tick(step)`
/// a whole number of times. Caps the number of steps per frame so a long
/// stall (a window drag, a breakpoint) cannot cause a spiral of death.
class FixedStep {
public:
    constexpr explicit FixedStep(double step_seconds, int max_steps_per_frame = 8)
        : step_(step_seconds), max_steps_(max_steps_per_frame) {
        assert(step_seconds > 0.0 && max_steps_per_frame > 0);
    }

    template <std::invocable<double> Tick>
    int advance(double frame_seconds, Tick&& tick) {
        if (!(frame_seconds > 0.0)) {
            return 0;  // negative or NaN time would poison the accumulator
        }
        accumulator_ += frame_seconds;
        int steps = 0;
        while (accumulator_ >= step_ && steps < max_steps_) {
            tick(step_);
            accumulator_ -= step_;
            ++steps;
        }
        if (steps == max_steps_ && accumulator_ >= step_) {
            accumulator_ = 0.0;  // drop the backlog
        }
        return steps;
    }

    /// How far we are into the next step, in [0, 1): for render interpolation.
    [[nodiscard]] constexpr double alpha() const { return accumulator_ / step_; }
    [[nodiscard]] constexpr double step() const { return step_; }

private:
    double step_;
    int max_steps_;
    double accumulator_ = 0.0;
};

}  // namespace shooter
