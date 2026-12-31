#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "audio/music.hpp"

namespace shooter {

/// Reads an Ogg Vorbis file held in memory, as it is played. Nothing if it isn't one, or not stereo at the player's rate.
[[nodiscard]] std::unique_ptr<MusicStream> open_vorbis(std::shared_ptr<const std::vector<std::uint8_t>> file);

}  // namespace shooter
