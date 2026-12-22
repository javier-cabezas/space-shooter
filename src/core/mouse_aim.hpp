#pragma once

#include <optional>

#include "core/math.hpp"

namespace shooter {

/// Decides when the mouse is what aims. Someone playing on the keyboard alone must keep firing
/// straight ahead, so a nudge of the desk doesn't count: the mouse takes over once it is clicked
/// or clearly moved, and hands back when the arrow keys are used with it lying still (the hand is
/// on the arrows) or when something else takes over. Times are in seconds, from any start.
class MouseAim {
public:
    static constexpr float kTravel = 24.0f;       // how far a deliberate move goes, in game units
    static constexpr double kPauseSeconds = 0.3;  // a rest this long starts the move over
    static constexpr double kIdleSeconds = 3.0;   // lying still for this long, it is not in use

    /// The pointer is at `pos` now. `may_take_over` is false while a move alone is not enough, as
    /// when a gamepad is in use or no flight is on.
    void moved(Vec2 pos, double now, bool may_take_over) {
        if (!seen_ || now - moved_at_ > kPauseSeconds) {
            from_ = seen_ ? pos_ : pos;
        }
        seen_ = true;
        pos_ = pos;
        moved_at_ = now;
        if (!may_take_over) {
            from_ = pos;
        } else if ((pos - from_).length() >= kTravel) {
            active_ = true;
        }
    }

    void clicked(Vec2 pos, double now) {
        seen_ = active_ = true;
        pos_ = from_ = pos;
        moved_at_ = now;
    }

    void arrow_key(double now) {
        if (now - moved_at_ >= kIdleSeconds) {
            release();
        }
    }

    /// The pointer left the window: where it comes back says nothing about how it was moved.
    void left() {
        if (!active_) {
            seen_ = false;
        }
    }

    /// Something else aims from now on.
    void release() {
        active_ = false;
        from_ = pos_;
    }

    /// Where the mouse aims, or nothing while it isn't what aims.
    [[nodiscard]] std::optional<Vec2> point() const { return active_ ? std::optional(pos_) : std::nullopt; }

private:
    Vec2 pos_;
    Vec2 from_;  // where the current move began
    double moved_at_ = 0.0;
    bool seen_ = false;
    bool active_ = false;
};

}  // namespace shooter
