#pragma once

#include <expected>
#include <string>
#include <string_view>
#include <vector>

#include "core/math.hpp"

namespace shooter {

/// One 3D model rendered from many angles into a sheet of equal frames, assets/baked/models/<name>.png:
/// all its headings for the bank furthest to the left, then for the next bank, wrapped into columns.
struct ModelSheet {
    std::string name;
    int frame_w = 0;  // pixels
    int frame_h = 0;
    float scale = 1.0f;  // pixels that make one game unit
    int columns = 1;
    int headings = 1;
    float sweep = 360.0f;  // degrees the headings cover together, clockwise; 360 goes all the way round
    int banks = 1;

    /// A frame, and the few degrees it still has to be turned to point exactly where it should.
    struct Frame {
        int index = 0;
        float turn_deg = 0.0f;
        float heading_deg = 0.0f;  // which way the model points in it
        float bank = 0.0f;         // and how far it is banked, from -1 to 1
    };
    /// The frame of a sheet that goes all the way round: `turn_deg` clockwise from its first
    /// heading, `bank` from -1 (all the way to its left) to 1.
    [[nodiscard]] Frame frame(float turn_deg, float bank = 0.0f) const;
    [[nodiscard]] int frames() const { return headings * banks; }
    [[nodiscard]] int rows() const { return (frames() + columns - 1) / columns; }
};

/// How far the camera that renders the models leans back (CAMERA_TILT in tools/art/models/kit.py), in radians.
inline constexpr float kModelTilt = 28.0f * 3.14159265f / 180.0f;
/// The heading a model was given so that its nose points `turn` on the screen (heading_for in kit.py).
[[nodiscard]] float model_heading(float turn, float tilt);
/// Where a point of a model shows, from the middle of its picture. `on_ship` is in game units with the nose
/// up the screen, level with the middle of the ship; `bank` is to its right, and `tilt` is the camera's lean.
[[nodiscard]] Vec2 model_point(Vec2 on_ship, float heading, float bank, float tilt);

/// The camera of a ship on the hangar's turntable, which sees it in perspective: `tilt` is its lean in radians
/// and `distance` how far it is, in game units. Points of a picture are from its middle, y down.
struct TurntableCamera {
    float tilt = 0.0f;
    float distance = 1.0f;

    /// Where a point `height` above the middle of the ship shows once it is turned to `heading`. `on_ship` is
    /// as in `model_point`.
    [[nodiscard]] Vec2 show(Vec2 on_ship, float height, float heading) const;
    /// The point of the ship at `height` that shows at `at` in its picture at `heading`: the opposite of `show`.
    [[nodiscard]] Vec2 find(Vec2 at, float height, float heading) const;
};

/// Reads models.txt, written by tools/art/models/render.py: a line for each sheet,
/// `<name> <frame width> <frame height> <scale> <columns> <headings> <sweep> <banks>`.
[[nodiscard]] std::expected<std::vector<ModelSheet>, std::string> parse_model_sheets(std::string_view text);

}  // namespace shooter
