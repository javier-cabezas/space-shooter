#pragma once

#include <array>
#include <vector>

#include "core/math.hpp"

namespace shooter {

// Blackout: a relay from the war as wide as the field, which has to be taken apart in the right order. What is still
// under power stops shots and sends a surge back if it is shot at for long. World runs it (world_relay.cpp).

/// What an act of a Crack mission takes apart.
enum class RelayStage { Fuses, Ring, Core };

struct RelayPlan {
    RelayStage stage = RelayStage::Fuses;
};

/// A wall of lightning that comes down the field, with one gap to be in.
struct PowerSurge {
    static constexpr float kWarnSeconds = 1.0f;
    static constexpr float kSpeed = 330.0f;
    static constexpr float kGapHalf = 62.0f;
    static constexpr float kHalfHeight = 9.0f;
    static constexpr float kTop = 372.0f;
    float gap_x = 300.0f;
    float y = kTop;
    float age = 0.0f;
};

/// One of the guns on the relay.
struct RelayGun {
    static constexpr float kRadius = 24.0f;
    static constexpr float kHp = 46.0f;  // times the wave's enemy hit point scale, as all of these are
    static constexpr float kFireSeconds = 3.3f;
    float hp = kHp;
    float facing = 3.14159f;  // radians clockwise from up
    float timer = 2.0f;
    float flash = 0.0f;
    [[nodiscard]] bool gone() const { return hp <= 0.0f; }
};

/// A fuse, and the cable from it to the two guns that it feeds.
struct Circuit {
    static constexpr int kSockets = 3;
    static constexpr float kFuseRadius = 18.0f;
    static constexpr float kFuseHp = 22.0f;
    static constexpr float kDarkSeconds = 10.0f;  // until the next fuse takes over
    int socket = 0;        // the one of its three that the fuse is in
    float fuse_hp = kFuseHp;
    float fuse_flash = 0.0f;
    float dark = 0.0f;     // seconds left without power
    [[nodiscard]] bool live() const { return dark <= 0.0f; }
};

/// One of the three locks on the core.
struct RelayLock {
    static constexpr float kRadius = 25.0f;
    static constexpr float kHp = 30.0f;
    float hp = kHp;
    float mend = 0.0f;     // seconds until a broken one is whole again
    float flash = 0.0f;
    [[nodiscard]] bool broken() const { return mend > 0.0f; }
};

struct Relay {
    static constexpr int kCircuits = 3;
    static constexpr int kGuns = 6;
    static constexpr float kGunY = 240.0f;
    static constexpr float kFuseY = 337.0f;

    // The ring, of plates that turn round the core.
    static constexpr Vec2 kRing{300.0f, 300.0f};
    static constexpr float kOuter = 150.0f;       // radius of the middle of its plates
    static constexpr float kInner = 92.0f;        // and of the second one, in the last phase
    static constexpr float kThick = 22.0f;
    static constexpr int kOuterPlates = 8;        // places for them
    static constexpr int kInnerPlates = 6;
    static constexpr int kPhases = 3;
    static constexpr std::array<float, kPhases> kPhaseHp{110.0f, 95.0f, 65.0f};  // less as it gets harder to hit
    static constexpr float kCoreRadius = 42.0f;
    static constexpr float kInsideSeconds = 2.4f;  // that a ship may stay in there
    static constexpr float kInsideWarn = 1.2f;
    static constexpr float kSettleSeconds = 1.0f;
    static constexpr float kFanSeconds = 3.0f;
    static constexpr float kBurstSeconds = 5.0f;

    // The core behind its three locks.
    static constexpr Vec2 kCore{300.0f, 250.0f};
    static constexpr float kLockY = 350.0f;
    static constexpr float kLockApart = 190.0f;
    static constexpr float kSlide = 62.0f;        // how far the locks slide to and fro, after the first time
    static constexpr std::array<float, 3> kMendSeconds{12.0f, 11.0f, 10.0f};
    static constexpr float kReachSeconds = 1.5f;  // until they go all the way
    static constexpr float kOpenSeconds = 8.0f;
    static constexpr float kRoundHp = 120.0f;     // a third of it, which is as much as it loses each time it is open

    static constexpr float kFlakForce = 2.0f;     // flak bursts what is open: that is what the heavy ship is for
    static constexpr float kLoad = 34.0f;         // damage to what is under power that makes a surge
    static constexpr float kLoadCalm = 0.5f;      // seconds after the last of it before it wears off,
    static constexpr float kLoadFade = 0.4f;      // so much of it a second
    static constexpr float kDarkSeconds = 7.5f;   // at the end, while his machines shoot at each other
    static constexpr float kStrayHit = 9.0f;      // what one of their shots does to another of them
    static constexpr float kFlashSeconds = 0.06f;

    /// The circuit that each socket and each gun is on, from the left. They are mixed, so that the cables cross.
    static constexpr std::array<int, kCircuits * Circuit::kSockets> kSocketOf{0, 1, 2, 1, 2, 0, 2, 0, 1};
    static constexpr std::array<int, kGuns> kGunOf{0, 1, 2, 0, 2, 1};

    std::array<Circuit, kCircuits> circuits{Circuit{.socket = 0}, Circuit{.socket = 1}, Circuit{.socket = 2}};
    std::array<RelayGun, kGuns> guns{};
    float outer = 0.0f;    // how far the rings have turned, radians
    float inner = 0.0f;
    int phase = 0;         // of the ring, and then the times that the core has been open and hurt
    float core_hp = 0.0f;
    float core_full = 1.0f;  // what it had at the start of the phase
    float core_flash = 0.0f;
    float fan_timer = 2.5f;
    float burst_timer = 3.5f;
    float inside = 0.0f;   // seconds that the ship has been in the ring
    std::array<RelayLock, 3> locks{};
    float open = 0.0f;     // seconds that the core is still open
    float slide = 0.0f;    // where the locks are on their way to and fro, radians
    float reach = 0.0f;    // and how much of the whole way they go, from 0 to 1
    float settle = 0.0f;   // seconds until the plates of a new phase hurt a ship
    float load = 0.0f;     // from 0 to 1: at 1 it sends a surge
    float calm = 0.0f;
    int surges = 0;
    std::vector<PowerSurge> waves;
    float dark = 0.0f;     // seconds since it went out for good, or 0
    float age = 0.0f;

    [[nodiscard]] static constexpr Vec2 gun_pos(int i) { return {60.0f + 96.0f * static_cast<float>(i), kGunY}; }
    [[nodiscard]] static constexpr Vec2 socket_pos(int i) { return {44.0f + 64.0f * static_cast<float>(i), kFuseY}; }
    /// The place, among all nine sockets, of the fuse that feeds a circuit.
    [[nodiscard]] int fuse_place(int circuit) const {
        int nth = 0;
        for (int i = 0; i < static_cast<int>(kSocketOf.size()); ++i) {
            if (kSocketOf[static_cast<std::size_t>(i)] == circuit && nth++ == circuits[static_cast<std::size_t>(circuit)].socket) {
                return i;
            }
        }
        return 0;
    }
    [[nodiscard]] Vec2 fuse_pos(int circuit) const { return socket_pos(fuse_place(circuit)); }
    /// Nothing is left on it that a fuse would feed.
    [[nodiscard]] bool finished(int circuit) const {
        for (std::size_t i = 0; i < kGunOf.size(); ++i) {
            if (kGunOf[i] == circuit && !guns[i].gone()) {
                return false;
            }
        }
        return true;
    }
    [[nodiscard]] bool powered(int gun) const { return circuits[static_cast<std::size_t>(kGunOf[static_cast<std::size_t>(gun)])].live(); }
    [[nodiscard]] Vec2 lock_pos(int i) const;
    /// Which plates a ring has in this phase, a bit for each place, and which of them are under power.
    [[nodiscard]] unsigned plates(bool inner_one) const;
    [[nodiscard]] unsigned live_plates() const { return phase == 0 ? 0U : phase == 1 ? 0b00100010U : 0b01000100U; }
};

}  // namespace shooter
