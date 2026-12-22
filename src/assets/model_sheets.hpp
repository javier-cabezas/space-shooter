#pragma once

#include <expected>
#include <string>
#include <string_view>
#include <vector>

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
    };
    /// The frame of a sheet that goes all the way round: `turn_deg` clockwise from its first
    /// heading, `bank` from -1 (all the way to its left) to 1.
    [[nodiscard]] Frame frame(float turn_deg, float bank = 0.0f) const;
    [[nodiscard]] int frames() const { return headings * banks; }
    [[nodiscard]] int rows() const { return (frames() + columns - 1) / columns; }
};

/// Reads models.txt, written by tools/art/models/render.py: a line for each sheet,
/// `<name> <frame width> <frame height> <scale> <columns> <headings> <sweep> <banks>`.
[[nodiscard]] std::expected<std::vector<ModelSheet>, std::string> parse_model_sheets(std::string_view text);

}  // namespace shooter
