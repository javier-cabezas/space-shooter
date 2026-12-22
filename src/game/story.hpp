#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "game/mission.hpp"

namespace shooter {

// What people say: the briefings and debriefs around a mission, the radio during it, and the
// Tally's Statement after it. docs/design/STORY.md has the cast and the rule each voice keeps.

enum class Speaker { Mags, Pell, Anselm, Dov, Crabbe, Constance };

[[nodiscard]] std::string_view speaker_name(Speaker who);
/// The sprite of their portrait: "face_mags".
[[nodiscard]] std::string_view speaker_face(Speaker who);

struct Speech {
    Speaker who = Speaker::Mags;
    std::string_view text;
};

/// One of the two things the pilot can answer, and what that gets back. Neither is the wrong one.
struct Reply {
    std::string_view text;
    Speech answer;
};

struct Scene {
    std::span<const Speech> lines;
    std::span<const Reply> replies{};  // two after the last line, or none
};

/// A line on the radio as a wave of the script is announced, the first time through only.
struct RadioCall {
    int wave = 1;
    Speech line;
};

/// A line on the Statement: what the Tally charges for, and how much.
struct Charge {
    std::string text;  // empty if nothing was charged
    std::int64_t amount = 0;
};

struct MissionStory {
    std::string_view id;  // MissionSpec::id
    Scene briefing;
    Scene debrief;
    std::span<const RadioCall> radio;
    std::string_view charge;  // what the first win puts on the Statement
    std::int64_t amount = 0;
};

// What fits on the screens these are drawn on, in characters (see draw_scene and draw_radio).
inline constexpr std::size_t kSceneRow = 37;
inline constexpr std::size_t kSceneRows = 4;
inline constexpr std::size_t kReplyRow = 32;
inline constexpr std::size_t kRadioRow = 44;
inline constexpr std::size_t kRadioRows = 2;
inline constexpr std::size_t kChargeRow = 38;

/// What Mags borrowed. It is on every Statement and never changes.
inline constexpr std::int64_t kFirstSum = 49'200;
inline constexpr std::int64_t kMaxOwed = 999'999'999;

[[nodiscard]] std::span<const MissionStory> stories();
/// The story around a mission, or nullptr.
[[nodiscard]] const MissionStory* find_story(std::string_view mission_id);
/// What is said on the radio as wave `wave` of a mission is announced, or nullptr.
[[nodiscard]] const Speech* radio_call(std::string_view mission_id, int wave);

/// What the Tally charges for a mission: `first` is its first win. Nothing if it was left early.
[[nodiscard]] Charge mission_charge(const MissionSpec& spec, bool won, bool first, MissionState::Loss loss);
/// An amount as the Statement prints it: "49,200".
[[nodiscard]] std::string amount_text(std::int64_t amount);

}  // namespace shooter
