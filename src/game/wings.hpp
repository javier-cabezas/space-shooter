#pragma once

#include <array>
#include <optional>
#include <vector>

#include "core/math.hpp"

namespace shooter {

// Both Wings: Wren hangs on a line outside the Perch and welds the wings onto a fifth ship, one seam after another,
// while the machines shoot at whoever is closer, her or you. World runs it (world_wings.cpp).

/// What she welds in one act of a mission.
struct WeldPlan {
    int first = 0;          // of the seams on the ship, from 0
    int seams = 1;          // and how many of them
    float seconds = 10.0f;  // that each one takes
    bool parts = false;     // and each needs a part first, which has to be caught and brought to her
};

/// The ship that is being built, on its stand in front of the Perch.
struct Frame {
    static constexpr Vec2 kPos{300.0f, 640.0f};
    /// Where its seams are, from its middle: along the left wing from its root, along the right one, and then
    /// where both join the hull, and the engine.
    static constexpr std::array<Vec2, 15> kSeams{{{-37.0f, 3.0f}, {-64.0f, 5.0f}, {-90.0f, 8.0f}, {-116.0f, 11.0f}, {-143.0f, 14.0f},
                                                  {37.0f, 3.0f}, {64.0f, 5.0f}, {90.0f, 8.0f}, {116.0f, 11.0f}, {143.0f, 14.0f},
                                                  {-26.0f, -12.0f}, {26.0f, -12.0f}, {-26.0f, 20.0f}, {26.0f, 20.0f}, {0.0f, 58.0f}}};
    /// The gun in the left wing. Each works as soon as its wing is on.
    static constexpr Vec2 kGun{-104.0f, -6.0f};
    static constexpr float kRoot = 24.0f;  // how far from the middle a wing begins
    static constexpr float kTip = 158.0f;   // and ends
    static constexpr int kWing = 5;  // seams on each wing
    [[nodiscard]] static constexpr Vec2 seam(int i) { return kPos + kSeams[static_cast<std::size_t>(i)]; }
};

/// Wren, in a suit, on a line.
struct Welder {
    static constexpr float kRadius = 18.0f;       // a shot that comes this close makes her stop
    static constexpr float kDrawsFire = 330.0f;   // a machine this close shoots at her, unless you are closer to it
    static constexpr float kHideSeconds = 2.0f;   // she stays behind the wing this long
    static constexpr float kPeekSeconds = 1.5f;   // and nothing hits her for a moment as she comes out again
    static constexpr float kSpeed = 34.0f;        // along the ship, to the next seam
    static constexpr float kReach = 78.0f;        // close enough to hand her a part
    static constexpr int kSuit = 9;               // patches: each hit takes one, and she mends one with each seam
    static constexpr int kLow = 2;                // that are left as Bear starts to worry
    Vec2 pos;
    int seam = 0;         // the one she is at, of the ship's
    float welded = 0.0f;  // of that one, from 0 to 1
    float hide = 0.0f;    // seconds left behind the wing
    float peek = 0.0f;    // seconds of grace after that
    float flash = 0.0f;
    int suit = kSuit;
    int stops = 0;        // since the start of the mission
    int parts = 0;        // that she has been given in this act
    bool working = false;  // the torch is on right now
};

/// A part of the right wing, adrift.
struct LoosePart {
    static constexpr float kRadius = 17.0f;
    static constexpr float kFall = 62.0f;
    static constexpr float kFree = 0.8f;  // seconds before one that was dropped can be caught again
    static constexpr int kKinds = 5;
    int kind = 0;
    Vec2 pos;
    Vec2 vel;
    float age = 0.0f;
    float spin = 40.0f;  // degrees a second
    float free = 0.0f;   // seconds until it can be caught
    bool gone = false;
};

/// How the ship in the yard is coming along.
struct Yard {
    static constexpr float kFirstPart = 1.5f;     // seconds into the act
    static constexpr float kPartGap = 5.0f;       // between one part and the next
    static constexpr int kAdrift = 2;             // parts in the air at once
    static constexpr float kLoaded = 0.74f;       // the ship is this much slower with a part behind it
    static constexpr float kRope = 46.0f;         // and the part this far behind
    static constexpr float kTorchSeconds = 4.0f;  // a raider needs to hurt her through her line
    Welder wren;
    std::vector<LoosePart> loose;
    std::optional<LoosePart> carried;
    std::array<int, LoosePart::kKinds> given{};  // the kinds that Wren has, in the order she got them
    float timer = kFirstPart;  // until the next part
    int hits = 0;              // that the ship had taken when it last looked, to know a new one
    bool cut = false;          // a raider has its torch on her line
    float age = 0.0f;

    /// Seams of `plan` that are finished.
    [[nodiscard]] int done(const WeldPlan& plan) const { return wren.seam - plan.first; }
    /// The same with the one that is being welded, from 0 to 1.
    [[nodiscard]] float progress(const WeldPlan& plan) const {
        return (static_cast<float>(done(plan)) + wren.welded) / static_cast<float>(plan.seams);
    }
    /// Whether she has what she needs for the seam she is at.
    [[nodiscard]] bool supplied(const WeldPlan& plan) const { return !plan.parts || wren.parts > done(plan); }
};

}  // namespace shooter
