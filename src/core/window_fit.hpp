#pragma once

#include <algorithm>

namespace shooter {

/// How much to scale a `field_w` x `field_h` field for the window's first size, given the
/// display's usable area (in the same units SDL uses for window sizes on that platform).
/// The field fills `fill` of the usable area, leaving room for the title bar and frame, with no
/// upper limit so large and high-density displays get a large window. It is kept at 0.25 or
/// more unless even that would not fit, and never exceeds the usable area. An unknown usable
/// area (zero or negative) gives 1.
[[nodiscard]] constexpr float window_fit_scale(float usable_w, float usable_h, float field_w, float field_h,
                                               float fill = 0.85f) {
    if (usable_w <= 0.0f || usable_h <= 0.0f || field_w <= 0.0f || field_h <= 0.0f) {
        return 1.0f;
    }
    const float fits = std::min(usable_w / field_w, usable_h / field_h);
    return std::min(std::max(fill * fits, 0.25f), fits);
}

}  // namespace shooter
