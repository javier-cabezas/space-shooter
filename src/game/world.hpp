#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

#include "core/rng.hpp"
#include "game/background.hpp"
#include "game/boss.hpp"
#include "game/combat.hpp"
#include "game/effects.hpp"
#include "game/hangar.hpp"
#include "game/mission.hpp"
#include "game/player.hpp"
#include "game/skills.hpp"
#include "game/story.hpp"
#include "game/waves.hpp"

namespace shooter {

/// The whole simulation state for one run. Deterministic for a given seed and
/// input sequence: no clocks, no platform calls.
class World {
public:
    static constexpr float kWidth = BackgroundSim::kWidth;
    static constexpr float kHeight = BackgroundSim::kHeight;
    static constexpr double kTickSeconds = 1.0 / 120.0;
    static constexpr int kStartLives = 3;
    static constexpr float kRespawnDelay = 1.5f;   // seconds between death and respawn
    static constexpr float kGameOverDelay = 4.0f;  // seconds the game-over state lasts before a new run

    static constexpr float kJingleSeconds = 1.3f;    // an ending's explosion or jingle has to itself before the music
    static constexpr float kFanfareSeconds = 4.95f;  // after a boss until the flight's music: the fanfare's eighth beat

    static constexpr int kMaxLives = 5;
    static constexpr int kMaxBombs = 5;
    static constexpr int kStartBombs = 2;
    static constexpr int kMaxShield = 3;
    static constexpr float kRapidSeconds = 10.0f;
    static constexpr float kRapidCooldownScale = 0.55f;
    static constexpr float kMissileSeconds = 15.0f;
    static constexpr float kMissileInterval = 0.6f;
    static constexpr float kChargePerDamage = 1.0f / 45.0f;  // special meter fill per point of damage dealt
    static constexpr float kGrazeCharge = 0.05f;             // Wisp: meter per grazed enemy shot
    static constexpr float kGrazeDistance = 16.0f;           // beyond the hitbox
    static constexpr float kLanceChargeSeconds = 1.0f;
    static constexpr float kBeamStart = 24.0f;  // the Rail Lance beam starts this far ahead of the ship
    static constexpr float kTwinBeamOffset = 42.0f;
    static constexpr float kStickAimDistance = 170.0f;  // the aim marker is this far ahead of the ship,
    static constexpr float kStickAimMargin = 14.0f;     // or this far from the edge if that is nearer
    static constexpr float kBeamHalfWidth = 16.0f;
    static constexpr float kBeamDamage = 25.0f;
    static constexpr float kBeamSeconds = 0.35f;
    static constexpr float kDomeSeconds = 3.0f;
    static constexpr float kDomeRadius = 52.0f;
    static constexpr float kDashDistance = 120.0f;
    static constexpr float kDashSeconds = 0.3f;
    static constexpr float kBombDamage = 15.0f;
    static constexpr float kBombFlashSeconds = 0.6f;
    static constexpr float kMineArmSeconds = 2.0f;      // a mine starts to blink
    static constexpr float kMineFuseSeconds = 3.0f;     // and bursts
    static constexpr int kMineShots = 6;
    static constexpr float kSowerMineInterval = 1.3f;   // seconds between mines (times the wave's fire scale)
    static constexpr float kWardenShieldRadius = 56.0f;
    static constexpr float kWardenShieldHalfAngleDeg = 70.0f;  // either side of straight down
    static constexpr float kWardenShieldPoints = 30.0f;        // times the wave's enemy hit point scale
    static constexpr float kWardenFireSeconds = 2.6f;          // times the wave's fire scale
    static constexpr float kWardenShieldFlashSeconds = 0.12f;  // the glow when it stops a shot
    static constexpr float kWardenLeaveSeconds = 16.0f;
    static constexpr float kWardenEscortOffset = 28.0f;  // WardenScreen fighters, either side of the warden
    static constexpr float kWardenEscortGap = 72.0f;     // and this far above it
    static constexpr float kLancerTrackSeconds = 1.4f;  // drifting over the player before each shot
    static constexpr float kLancerAimSeconds = 0.8f;    // the aiming line shows for this long
    static constexpr float kLancerBeamSeconds = 0.35f;
    static constexpr float kLancerBeamHalfWidth = 7.0f;
    static constexpr float kLancerMuzzle = 28.0f;       // the beam starts this far below the lancer
    static constexpr float kLancerTrackSpeed = 70.0f;   // how fast it drifts towards the player's x
    static constexpr float kLancerRange = 150.0f;       // it drifts at most this far from where it entered
    static constexpr float kLancerLeaveSeconds = 18.0f;
    static constexpr float kGunnerFireSeconds = 2.8f;   // these four times the wave's fire scale
    static constexpr float kBurstFireSeconds = 2.2f;    // from the end of one burst to the next
    static constexpr float kEliteFireSeconds = 2.6f;    // an elite's extra gun
    static constexpr float kFlankerFireSeconds = 1.8f;
    static constexpr float kBurstGapSeconds = 0.12f;
    static constexpr int kBurstShots = 3;
    static constexpr int kSiegeShells = 12;             // in the ring between two fans
    static constexpr float kAmbushWarnSeconds = 1.1f;   // the edge blinks this long before a dart comes in there
    static constexpr float kRaiderHeight = 132.0f;      // a raider hangs this far above the gun it cuts at
    static constexpr float kRaiderEntryY = 560.0f;      // they come in low from a side, after a warning
    static constexpr float kRaiderWarnSeconds = 1.0f;
    static constexpr float kRaiderSpeed = 150.0f;
    static constexpr float kCutterSpeed = 196.0f;       // the same after a line that a ship pulls about
    static constexpr float kRaiderCutSeconds = 0.8f;    // between one hit on the station and the next
    static constexpr float kRaiderSetback = 0.05f;      // of a gun's mending that each hit undoes
    static constexpr float kRingArriveSeconds = 2.5f;   // a new ring takes to come down
    static constexpr float kTowEntryY = -90.0f;         // where a towed one's hauler starts from
    static constexpr float kTowMiddle = 590.0f;         // the height its round is centred on
    static constexpr float kThiefEntryY = 470.0f;       // they come in from a side, after the same warning
    static constexpr float kThiefSpeed = 150.0f;
    static constexpr float kThiefFlee = 105.0f;         // slower with a full tank
    static constexpr float kThiefReach = 108.0f;        // it hangs this far from the middle of a ring, to one side and above
    static constexpr float kThiefHoseSeconds = 0.7f;    // to run its hose out
    static constexpr float kThiefDrain = 1.5f;          // seconds of fuel it takes in a second
    static constexpr float kThiefTank = 12.0f;          // and all it can carry
    static constexpr float kThiefEnough = 3.0f;         // what it leaves with when every ring is dry
    static constexpr float kThiefHookSeconds = 1.1f;    // to get a hook into a part of the wing
    static constexpr float kThiefHaul = 62.0f;          // and how fast it climbs away with it
    static constexpr float kThiefPatience = 10.0f;      // how long it waits at a dry one with less
    static constexpr float kBreakerLine = 330.0f;       // a breaker comes down to here
    static constexpr float kBreakerDrift = 46.0f;       // and drifts after the ship this fast
    static constexpr float kBreakerFireSeconds = 2.4f;  // times the wave's fire scale
    static constexpr float kCaptainLine = 240.0f;       // the captain of the raiders sways this high, clear of the radio
    static constexpr float kCaptainSway = 190.0f;
    static constexpr float kCaptainFireSeconds = 1.25f;  // times the wave's fire scale
    static constexpr float kCaptainWarnSeconds = 1.1f;  // the column is marked this long before the dive
    static constexpr float kCaptainTrackSeconds = 0.6f;  // and follows the ship for the first part of it
    static constexpr float kCaptainDiveSpeed = 520.0f;
    static constexpr float kCaptainClimbSpeed = 230.0f;
    static constexpr float kCaptainBottom = 765.0f;
    static constexpr float kRiveterSpeed = 165.0f;
    static constexpr float kRiveterDistance = 205.0f;  // from the ship, above it,
    static constexpr float kRiveterSpread = 50.0f;     // this many degrees apart
    static constexpr float kRiveterClosest = 125.0f;   // they back off from a ship that comes closer
    static constexpr float kRiveterPatchSeconds = 6.0f;  // times the fire scale, between two patches from one riveter
    static constexpr float kRiveterStaySeconds = 15.0f;
    static constexpr float kRiveterArriveSeconds = 2.0f;  // it is on the screen by then, and stays there
    static constexpr float kSentryLine = 305.0f;       // below the radio
    static constexpr float kSentryFireSeconds = 2.6f;  // times the fire scale
    static constexpr float kSentryHit = 11.0f;         // what a shot of one takes off the other, or any machine, times the wave's hit points
    static constexpr float kQuarrelWarnSeconds = 0.9f;    // the line between them is marked this long
    static constexpr float kQuarrelGapSeconds = 0.11f;
    static constexpr int kQuarrelShots = 9;
    static constexpr float kFlankerInset = 42.0f;       // flankers hold this far from their side
    static constexpr float kFlankerStaySeconds = 10.0f;
    static constexpr float kSeekerMineSpeed = 48.0f;    // sideways, towards the ship
    static constexpr float kTurretTurnRate = 0.9f;      // radians a second: slower than a ship can fly round it
    static constexpr float kSweepSeconds = 1.0f;        // how long a sweeper's beam burns
    static constexpr float kSweepSpeed = 85.0f;
    static constexpr float kWaveIntroSeconds = 2.0f;    // "WAVE N" banner before the first group
    static constexpr float kMissionIntroSeconds = 4.0f;  // a mission's name and objective, or an act's, before its first wave
    // A mission's script wastes less time than the endless run: a wave comes in under its own banner, the
    // calm between its halves is short, and a group doesn't wait once hardly anyone is left. The way to a
    // boss keeps its pauses.
    static constexpr float kMissionWaveSeconds = 0.5f;
    static constexpr float kMissionBreatherSeconds = 0.8f;
    static constexpr int kFewEnemies = 2;
    static constexpr float kFewWait = 0.4f;
    static constexpr float kBossWarningSeconds = 3.0f;  // warning banner before the boss enters
    // The next wave comes even if stragglers remain, and enemies stop firing at this age. It was
    // 30 s on the 720-unit field and grows with the field, so a tank can still cross unshot.
    static constexpr float kClearTimeout = 30.0f * kHeight / 720.0f;
    static constexpr float kBreatherWait = 16.0f;    // most the breather waits for the first half to clear
    static constexpr float kBreatherSeconds = 3.0f;  // the calm before the second half
    static constexpr float kBreatherPickupY = 40.0f;  // where the breather's guaranteed pickup appears
    static constexpr int kSureWeaponLevel = 3;  // on Normal, those pickups are guns until this level
    static constexpr int kBossScore = 5000;             // times the boss's loop number plus one
    static constexpr int kScorePerSalvage = 200;        // a kill gives one salvage per this many points
    static constexpr int kScorePerXp = 20;              // and one experience per this many
    static constexpr int kBossSalvage = 60;             // times the boss's loop number plus one
    static constexpr float kShellFuse = 1.0f;  // seconds until a boss's firework bursts
    static constexpr int kShellShots = 9;      // into this many shots
    static constexpr float kTractorSpeed = 260.0f;      // how fast a tractor module draws power-ups in
    static constexpr float kTraderChance = 0.10f;       // a trader beacon after a wave without a boss
    static constexpr int kTraderCooldownWaves = 2;      // minimum waves between non-boss trader beacons
    static constexpr int kTraderOffers = 3;             // parts a trader brings
    static constexpr int kBossCrates = 2;               // part crates a boss leaves, Mk II or better

    /// A part falling as a crate: flying through it puts it in the hold, if there is room.
    struct Crate {
        Part part;
        Vec2 pos;
        float anchor_x = 0.0f;
        float age = 0.0f;
        bool taken = false;
        static constexpr float kRadius = 16.0f;
        static constexpr float kFallSpeed = 50.0f;
        static constexpr float kSway = 8.0f;
    };

    /// An optional docking beacon drifting through space after a boss or occasional wave.
    /// Flying into it opens the trader (and docked hangar); steering past skips it cleanly.
    struct DockBeacon {
        Vec2 pos;
        float age = 0.0f;
        bool after_boss = false;
        static constexpr float kRadius = 28.0f;
        static constexpr float kDriftSpeed = 42.0f;
        static constexpr float kDockDelay = 0.35f;
    };

    enum class WavePhase {
        Intro,        // banner, nothing spawning yet
        Spawning,     // formations entering on their schedule
        Breather,     // between the halves: waits for the screen to clear, then a short calm
        Clearing,     // all in; the wave ends when the screen is clear
        BossWarning,  // boss wave banner
        Boss,         // the boss is in play
    };

    struct WaveState {
        int number = 0;
        int threat = 1;  // the wave of the endless run it is as hard as (its own number there)
        WavePhase phase = WavePhase::Intro;
        float timer = 0.0f;  // seconds left in Intro/BossWarning/Clearing/Breather, or until the next group
        std::size_t next_group = 0;
        bool calm = false;           // in the breather: the first half is cleared, the calm is running
        bool breather_done = false;  // the second half has started
        WavePlan plan;
        Difficulty difficulty;
        bool boss_defeated = false;  // this wave follows a boss that was just destroyed
        float intro = 0.0f;          // how long its banner shows
        float banner = 0.0f;         // seconds left of it: the first formations of a mission's wave come in under it
        bool act_start = false;      // the banner names an act of the mission
    };

    /// Everything the player has picked up or charged during the run.
    struct Loadout {
        int weapon_level = 1;
        int bombs = kStartBombs;
        int shield_hits = 0;
        float rapid_timer = 0.0f;
        float missile_timer = 0.0f;
        float missile_cooldown = 0.0f;
        float special_charge = 0.0f;  // 0..1; the special is ready at 1
    };

    struct Afterimage {
        Vec2 pos;
        float age = 0.0f;
        bool fired_second = false;
        float facing = 0.0f;  // the way the ship pointed there
        static constexpr float kLifetime = 0.5f;
    };

    struct PhaseMine {
        Vec2 pos;
        float timer = 0.6f;
        float damage = 6.0f;
        float radius = 63.0f;
    };

    struct HoloDecoy {
        Vec2 pos;
        float timer = 0.0f;
        float duration = 2.0f;
        float facing = 0.0f;
    };

    /// State of the hull specials and active class skill effects, for simulation and drawing.
    struct Specials {
        float lance_hold = 0.0f;   // seconds the special has been held with a full meter
        float beam_timer = 0.0f;   // Rail Lance beam still visible
        Vec2 beam_from;            // where the ship was as it fired
        float beam_facing = 0.0f;  // and the way it pointed
        float beam_half_width = kBeamHalfWidth;
        bool twin_beam = false;    // Striker Twin Lance flanking beams
        float dome_timer = 0.0f;   // Bulwark active
        float dome_radius = kDomeRadius;
        float kill_surge_timer = 0.0f;     // Striker Kill Surge speed burst
        float impulse_timer = 0.0f;        // Striker Impulse Tap dash burst
        float impulse_cooldown = 0.0f;
        float tap_window = 0.0f;
        int tap_dir_x = 0;
        int tap_dir_y = 0;
        float repair_dome_cooldown = 0.0f;  // Vanguard Repair Dome cooldown
        int volley_count = 0;               // Vanguard Side Cannons counter
        int blocked_shots = 0;              // Vanguard Kinetic Feedback counter
        int wave_repair_counter = 0;        // Vanguard Field Repair counter
        float graze_buff_timer = 0.0f;      // Phantom Edge Adrenaline / Razor Edge
        int graze_salvage_counter = 0;      // Phantom Graze Salvage counter
        int graze_bolt_counter = 0;         // Phantom Tempest Graze counter
        std::vector<Afterimage> afterimages;
        std::vector<PhaseMine> phase_mines;
        std::optional<HoloDecoy> decoy;
    };

    /// A gamepad rumble the platform layer may play: motor strengths 0..1 for a duration.
    struct Rumble {
        float low = 0.0f;   // the heavy, low-frequency motor
        float high = 0.0f;  // the light, high-frequency motor
        float seconds = 0.0f;
    };

    /// `first_wave` is where every run of this world begins, including restarts.
    /// A stock hull, as it leaves the factory.
    World(Hull hull, std::uint64_t seed, int first_wave = 1);
    /// A hull as the player built it in the hangar, with optional pilot skills and starting XP.
    World(Hull hull, std::uint64_t seed, int first_wave, const Outfit& outfit, const SkillRanks& skills = {},
          std::int64_t base_xp = 0);

    void tick(const PlayerInput& input);

    /// Flies `spec` from its first wave instead of the endless run. Call it before the first
    /// tick; the spec must outlive the world (those in missions() do).
    void begin_mission(const MissionSpec& spec);
    /// Where a mission can be taken up again: how the act that was reached last began. The first act has
    /// none, because that is the start.
    struct Checkpoint {
        int act = 0;  // an index into the mission's acts
        int weapon_level = 1;
        int bombs = 0;
        int thrust_level = 0;
        Station station{};
        int caught = 0;  // parcels
        float clock = 0.0f;  // of a Race
        int lights_left = 0;  // of Kane's
    };
    /// The same from `from`, with all ships, instead of the first wave.
    void resume_mission(const MissionSpec& spec, const Checkpoint& from);
    [[nodiscard]] const std::optional<Checkpoint>& checkpoint() const { return checkpoint_; }
    /// Whether the script in flight keeps the pauses short.
    [[nodiscard]] bool brisk() const {
        return mission_ && mission_->spec->kind != MissionKind::Boss;
    }
    /// The mission being flown, or nothing in the endless run.
    [[nodiscard]] const std::optional<MissionState>& mission() const { return mission_; }
    [[nodiscard]] std::optional<MissionState>& mission() { return mission_; }
    /// How many times as often as usual the ship fires.
    [[nodiscard]] float fire_tempo() const;
    [[nodiscard]] bool mission_won() const {
        return mission_ && mission_->outcome == MissionState::Outcome::Won;
    }

    [[nodiscard]] const Player& player() const { return player_; }
    /// Where a machine at `from` aims at a recorder that is falling, if that is closer than the ship.
    [[nodiscard]] std::optional<Vec2> recorder_target(Vec2 from) const;
    /// Bear on his line, or nullptr.
    [[nodiscard]] const Tow* towed() const;
    /// The freighters on their way to the town, or nullptr. And the guns of a toll gate that can be hit from here.
    [[nodiscard]] const Convoy* convoy() const;
    [[nodiscard]] std::vector<Vec2> toll_marks() const;
    /// Which side of a shut gate's curtain that is: 1 inside, -1 outside, or 0 with no such gate.
    [[nodiscard]] int curtain_side(Vec2 at) const;
    /// Hale's hour, with everything that searches for a warm engine, or nullptr.
    [[nodiscard]] const Quiet* quiet() const;
    /// What enemies aim at: the holo decoy while one is up, else the ship, or nothing if it is dead. While
    /// Bear is looked after, one at `from` aims at him if he is closer.
    [[nodiscard]] std::optional<Vec2> enemy_target(std::optional<Vec2> from = std::nullopt) const;
    /// Kane's relay, in the mission that takes it apart, or nullptr. And what of it can be hurt right now.
    [[nodiscard]] const Relay* relay() const;
    /// Hale has stopped at the end of his hour, and nothing can be lost any more.
    [[nodiscard]] bool hale_stopped() const { return quiet() != nullptr && mission_->quiet.stopped > 0.0f; }
    /// It has gone dark for good: his machines are on their own, and the ship is safe.
    [[nodiscard]] bool relay_out() const { return relay() != nullptr && mission_->relay.dark > 0.0f; }
    [[nodiscard]] std::vector<Vec2> relay_marks() const;
    /// Wren while she is outside with her torch, or nullptr.
    [[nodiscard]] const Welder* welder() const;
    /// Where she is, if a machine at `from` sees her and the ship is no closer to it.
    [[nodiscard]] std::optional<Vec2> welder_target(Vec2 from) const;
    [[nodiscard]] Player& player() { return player_; }
    [[nodiscard]] const BackgroundSim& background() const { return background_; }
    [[nodiscard]] BackgroundSim& background() { return background_; }
    [[nodiscard]] const std::vector<Bullet>& bullets() const { return bullets_; }
    [[nodiscard]] const std::vector<Enemy>& enemies() const { return enemies_; }
    [[nodiscard]] std::vector<Enemy>& enemies() { return enemies_; }
    /// What only shows what happened: explosions, sparks, flashes, smoke and debris.
    [[nodiscard]] const Effects& effects() const { return effects_; }
    [[nodiscard]] const std::vector<Explosion>& explosions() const { return effects_.explosions(); }
    [[nodiscard]] const std::vector<Spark>& sparks() const { return effects_.sparks(); }
    [[nodiscard]] const std::vector<PickupFlash>& pickup_flashes() const { return pickup_flashes_; }
    [[nodiscard]] const std::vector<PowerUp>& power_ups() const { return power_ups_; }
    /// Whether the ship's lamp, or the bit of light round it, falls on this place. Only in the dark is there one.
    [[nodiscard]] bool in_lamp(Vec2 at) const;
    [[nodiscard]] const std::vector<Crate>& crates() const { return crates_; }
    /// Parts collected from crates this run: kept when the run ends. (Bought parts go
    /// straight to the pilot.)
    [[nodiscard]] const std::vector<Part>& found() const { return found_; }
    /// Hands over what the hold has found (docking at a trader stop): the parts leave the
    /// hold and take their places among the pilot's spares, so the room stays taken.
    [[nodiscard]] std::vector<Part> take_found();
    /// Refits the ship mid-run (docked at a trader stop): its stats follow the new parts, hull
    /// points lost stay lost, and shield layers and bombs gain or lose what the parts changed.
    void refit(const Outfit& outfit);
    void refit(const Outfit& outfit, const SkillRanks& skills);
    /// Pilot skills active for this run.
    [[nodiscard]] const SkillRanks& skills() const { return skills_; }
    /// Rail Lance charge duration in seconds (shortened by Striker's Quick Charge).
    [[nodiscard]] float lance_charge_seconds() const;
    /// Experience earned during this run, pilot's starting XP, and live level-up banner state.
    [[nodiscard]] std::int64_t xp() const { return xp_; }
    [[nodiscard]] std::int64_t base_xp() const { return base_xp_; }
    [[nodiscard]] int current_pilot_level() const { return pilot_level(base_xp_ + xp_); }
    [[nodiscard]] float level_up_timer() const { return level_up_timer_; }
    [[nodiscard]] int level_up_level() const { return level_up_level_; }
    /// A part just collected from a crate, shown for a moment.
    struct FoundNotice {
        Part part;
        float age = 0.0f;
        static constexpr float kSeconds = 2.5f;
    };
    [[nodiscard]] const std::vector<FoundNotice>& found_notices() const { return found_notices_; }
    /// How many parts this run may keep (the pilot's free spare places); 0 for no pilot.
    void set_cargo_room(int room) { cargo_room_ = room; }
    [[nodiscard]] bool cargo_full() const { return static_cast<int>(found_.size()) >= cargo_room_; }
    /// Whether this run finds parts: kills and bosses drop crates and trader beacons appear between
    /// waves. Only a pilot's runs do; a run with no pilot has nowhere to keep them.
    void set_loot(bool on) { loot_ = on; }
    /// How often power-ups drop. Set it before the first tick; restarts keep it.
    void set_challenge(Challenge c) { challenge_ = c; }
    [[nodiscard]] Challenge challenge() const { return challenge_; }
    [[nodiscard]] bool loot_enabled() const { return loot_; }
    /// The optional in-world docking beacon currently drifting on the field, if any.
    [[nodiscard]] const std::optional<DockBeacon>& dock_beacon() const { return dock_beacon_; }
    /// True once when the player flies into a docking beacon; the game then opens the trader
    /// while the run waits.
    [[nodiscard]] bool take_trader();
    /// True if the current trader stop opened right after defeating a boss (mission complete).
    [[nodiscard]] bool trader_after_boss() const { return trader_after_boss_; }
    [[nodiscard]] int bosses_defeated() const { return bosses_defeated_; }
    [[nodiscard]] const std::vector<Part>& trader_offers() const { return trader_offers_; }
    /// Buys trader offer `index` with this run's salvage first, then `wallet` (the pilot's), and
    /// hands it over: the caller stows it with the wallet, so the two are saved together. It
    /// still takes a place in the hold. Nothing if there is no such offer, no room in the hold
    /// or not enough salvage.
    [[nodiscard]] std::optional<Part> buy_offer(std::size_t index, std::int64_t& wallet);
    /// Drops a part crate at `pos` (tests use it; kills and bosses drop them too).
    void add_crate(const Part& part, Vec2 pos);
    [[nodiscard]] const Loadout& loadout() const { return loadout_; }
    [[nodiscard]] Loadout& loadout() { return loadout_; }
    [[nodiscard]] const Specials& specials() const { return specials_; }
    [[nodiscard]] Hull hull() const { return hull_; }
    /// Where to draw the aim marker: the mouse's point, or a point ahead of the ship while the
    /// right stick aims. Nothing while the player isn't aiming.
    [[nodiscard]] const std::optional<Vec2>& aim_mark() const { return aim_mark_; }
    /// Seconds left on the smart-bomb screen flash.
    [[nodiscard]] float bomb_flash() const { return bomb_flash_; }
    [[nodiscard]] const WaveState& wave() const { return wave_; }
    [[nodiscard]] const std::optional<Boss>& boss() const { return boss_; }
    [[nodiscard]] std::optional<Boss>& boss() { return boss_; }
    /// Jumps to wave `n`, starting with its banner (also used by --wave).
    void start_wave(int n);
    /// When off, the run stays finished after game over instead of restarting (the game
    /// returns to ship select).
    void set_auto_restart(bool on) { auto_restart_ = on; }
    /// Buttons held as the run starts or resumes (the press that confirmed a menu line) are
    /// ignored until released or pressed afresh: no shot, bomb or special from the menu press,
    /// and a Rail Lance charge is dropped so letting go can't fire the beam.
    void hold_buttons(const PlayerInput& held);
    [[nodiscard]] bool run_finished() const { return run_finished_; }
    /// The strongest rumble asked for since the last call, if any; clears it.
    [[nodiscard]] std::optional<Rumble> take_rumble();
    /// The sounds asked for since the last call; clears them.
    [[nodiscard]] std::vector<SoundCue> take_sounds() { return effects_.sounds().take(); }
    /// The music that goes with how the run stands.
    [[nodiscard]] Music music() const;
    /// Seconds since a boss was beaten or the mission won.
    [[nodiscard]] float beaten_age() const;
    [[nodiscard]] std::uint64_t ticks() const { return ticks_; }
    [[nodiscard]] std::uint64_t score() const { return score_; }
    /// Salvage collected this run: kept when the run ends, spent in the hangar.
    [[nodiscard]] std::int64_t salvage() const { return salvage_; }
    [[nodiscard]] const Outfit& outfit() const { return outfit_; }
    /// What the installed parts add.
    [[nodiscard]] const ShipStats& stats() const { return stats_; }
    /// The most bombs the bay holds: the usual five and what the reactor adds.
    [[nodiscard]] int max_bombs() const;
    [[nodiscard]] int lives() const { return lives_; }
    [[nodiscard]] bool game_over() const { return game_over_timer_ > 0.0f || run_finished_; }
    /// The run is decided and playing itself out: lost, or a mission won. Nothing pauses it.
    [[nodiscard]] bool ending() const { return game_over() || mission_won(); }
    /// Parts that came aboard as a mission was won but found the hold full.
    [[nodiscard]] int parts_left_behind() const { return parts_left_behind_; }
    /// Seconds since this run started (resets after game over).
    [[nodiscard]] float run_time() const { return static_cast<float>(run_ticks_) * static_cast<float>(kTickSeconds); }

    /// The whole field.
    [[nodiscard]] static constexpr Rect field() { return {0.0f, 0.0f, kWidth, kHeight}; }
    /// Area the player's centre may occupy.
    [[nodiscard]] static constexpr Rect play_bounds() { return {16.0f, 48.0f, kWidth - 32.0f, kHeight - 72.0f}; }
    [[nodiscard]] static constexpr Vec2 player_start() { return {kWidth * 0.5f, kHeight - 110.0f}; }

    // Test and tooling hooks: place entities directly.
    /// `weave_phase` sets where in its weave or strafe cycle the enemy starts; a wave
    /// shares one phase so its members move together. Defaults to random.
    void spawn_enemy(EnemyKind kind, Vec2 pos, std::optional<float> weave_phase = std::nullopt);
    /// Whether a warden's shield arc covers `pos` (the shield must be up).
    [[nodiscard]] static bool shield_covers(const Enemy& warden, Vec2 pos);
    /// Where a firing (or aiming) lancer's beam ends: the bottom of the screen, or the top of the
    /// Bulwark dome when the dome is up in its path.
    [[nodiscard]] float lancer_beam_end(const Enemy& lancer) const;
    /// Seconds from one of a lancer's shots to its next: tracking, aiming and firing.
    [[nodiscard]] static float lancer_cycle(const Enemy& lancer) {
        return kLancerTrackSeconds * lancer.fire_scale + kLancerAimSeconds + lancer_beam_seconds(lancer);
    }
    [[nodiscard]] static float lancer_beam_seconds(const Enemy& lancer) {
        return lancer.variant == EnemyVariant::Sweeper ? kSweepSeconds : kLancerBeamSeconds;
    }
    void add_bullet(const Bullet& bullet) { bullets_.push_back(bullet); }
    void add_power_up(PowerUpKind kind, Vec2 pos);
    /// Lays out a formation centred on `x`, just off the screen, scaled to the current wave.
    /// Its machines of `variant`'s kind are fitted like that, and `elite` has the toughest lead it.
    void spawn_formation(Formation formation, float x, EnemyVariant variant = EnemyVariant::Standard,
                         bool elite = false);
    /// Refits a machine that has just been spawned as a variant of its kind, or promotes it.
    void fit_variant(Enemy& e, EnemyVariant variant);
    void make_elite(Enemy& e);
    /// Brings in the current wave's boss from above the screen.
    void spawn_boss();
    /// Turns the automatic spawner off (tests use this to set up exact scenes).
    void set_spawning(bool on) { spawning_ = on; }

private:
    void fire_primary();
    void fire_missiles(float dt);
    /// Sets the run's starting bombs and shield from the parts, and clears what parts carry over.
    void fit_out();
    void earn_salvage(std::int64_t amount);
    void earn_salvage_hundredths(std::int64_t amount);
    void earn_xp(std::int64_t amount);
    template <typename SkillEnum>
    [[nodiscard]] int skill(SkillEnum s) const {
        return std::clamp(skills_[static_cast<std::size_t>(static_cast<int>(s))], 0, kMaxSkillRank);
    }
    void record_block();
    void spawn_echo_swarm(Vec2 from, int count);
    void update_skill_effects(const PlayerInput& input, float dt);
    void update_crates(float dt);
    void update_dock_beacon(float dt);
    void maybe_drop_part(Vec2 pos, float chance);
    /// A wave is over: maybe a trader comes (always after a boss that was beaten).
    void wave_ended(bool boss_beaten);
    /// Draws `item` toward the player when a tractor module reaches it.
    void tractor(Vec2& pos, float& anchor_x, float radius, float dt) const;
    /// The shield emitter brings back a lost layer after a while without a hit.
    void recharge_shield(float dt);
    void update_specials(const PlayerInput& input, float dt);
    void fire_rail_lance();
    void phase_drift(Vec2 move);
    void use_bomb();
    void update_power_ups(float dt);
    void apply_power_up(PowerUpKind kind);
    void maybe_drop(Vec2 pos, float chance);
    void drift_in_power_up();  // the pickup a wave is sure to give
    void add_charge(float amount);
    /// Applies damage through the shield. Returns true if the ship was destroyed.
    bool damage_player(int damage);
    /// `shot` is what did it, unless it was something of the ship's other than a shot. A breaker's plates
    /// don't stop those of a station's gun, and the kills of the squadron are their own.
    void damage_enemy(Enemy& e, float damage, const Bullet* shot = nullptr);
    void update_raider(Enemy& e, float dt);
    void hunt_courier(Enemy& e, float dt);
    void update_thief(Enemy& e, float dt);
    void update_breaker(Enemy& e, float dt);
    void update_captain(Enemy& e, float dt);
    void destroy_asteroid(BackgroundSim::Asteroid& a);
    void update_bullets(float dt);
    void update_enemies(float dt);
    void enemy_fire(Enemy& e);
    void update_guns(Enemy& e, float dt);
    void update_dart(Enemy& e, float dt);
    void update_fighter(Enemy& e, float dt);
    void lay_out(Formation formation, float x);
    /// A new enemy built for the current wave, not yet in play.
    [[nodiscard]] Enemy make_enemy(EnemyKind kind, Vec2 pos, std::optional<float> weave_phase = std::nullopt);
    void update_lancer(Enemy& e, float dt);
    void burst_mine(Enemy& e);
    /// Whether an enemy shot (or beam) can hurt the ship this tick.
    [[nodiscard]] bool player_hittable() const;
    void resolve_collisions();
    void update_effects(float dt);
    void update_waves(float dt);
    /// After a wave: the next one, or the end of a mission's script.
    void next_wave();
    /// `skip` is a button pressed to go on once it is won.
    void update_mission(float dt, bool skip);
    void update_station(MissionState& m, float dt);
    void hurt_station(Station& station, int damage);
    void update_station_guns(MissionState& m, float dt);
    /// What a gun would shoot at now, or nullptr.
    [[nodiscard]] const Enemy* gun_target(const Station::Gun& gun) const;
    void prepare_mission(const MissionSpec& spec);
    /// Sets up what an act has of its own: the rings to fill or the hauler with the big order.
    void furnish_act(MissionState& m);
    void next_act();
    void say(const Speech* line);
    void drift_traffic(MissionState& mission, float dt);
    void launch_couriers(MissionState& m, const CourierRun& run);
    void send_hunters(int count, bool from_left);
    void throw_from_hauler(MissionState& m);
    void lose_courier(MissionState& m, Courier& r);
    void set_off(Parcel& gift);
    /// Where the hauler's round takes it, this many radians into it.
    [[nodiscard]] static Vec2 tow_course(float turn);
    void tow(MissionState& m, HoldRing& ring, float dt);
    void drift_rings(MissionState& m, float dt);
    void update_rings(MissionState& m, float dt);
    void update_parcels(MissionState& m, float dt);
    // The lane of a Race (world_lane.cpp).
    void update_lane(MissionState& m, float dt);
    /// Keeps the ship out of the doors at the end. Returns whether it is through them.
    bool update_doors(MissionState& m);
    /// Puts time on the clock, or takes it off, and shows that it did.
    void win_time(Vec2 at, float seconds, bool hers = false);
    void break_lane_thing(LaneThing& t);
    void damage_lane_thing(LaneThing& t, float damage, bool hers = false);
    /// Whether something in the lane stops this shot, which is used up if so.
    bool lane_stops(Bullet& b);
    // The squadron, Wren's targets and Kane's lights (world_squad.cpp).
    /// Who joins or leaves with wave `wave` of the script, and the lights that come with it.
    void muster(MissionState& m, int wave);
    /// Settles what the act that ends asked for: the count against Tanaka, or the lights still on.
    void settle_act(MissionState& m);
    void update_squad(MissionState& m, float dt);
    void steer_wingman(const MissionState& m, Wingman& w, float dt);
    void wingman_fires(Wingman& w, float dt);
    void squad_shot(const Wingman& w, Vec2 aim, float speed, float damage);
    /// Bear in his act: what his shield stops, before it can hit the ship, and what gets through to him.
    void shelter_with_bear(MissionState& m, float dt);
    void guard_with_shield(MissionState& m, Wingman& bear, float dt);
    void update_targets(MissionState& m, float dt);
    void throw_targets(MissionState& m);
    void hit_target(MissionState& m, Target& t);
    void update_show(MissionState& m, float dt);
    void damage_light(MissionState& m, ShowLight& light, float damage);
    /// Whether a target or a light stops this shot, which is used up if so.
    bool props_stop(Bullet& b);
    /// Hits every target and light that `struck` says is reached: by a beam, a bomb or a blast. It comes from the ship, or `from`.
    void strike_props(const std::function<bool(Vec2, float)>& struck, float damage, std::optional<Vec2> from = std::nullopt);
    /// Has whoever it is say what they have to say about it, once in a flight.
    bool cue(Cue c);
    /// The same for what can wait: not while somebody is speaking, so that nobody is cut off in the middle of what a pilot
    /// has to know. It is said the next time that there is reason to.
    bool aside(Cue c);
    // The raid on the depot (world_crossfire.cpp).
    /// Something was shot down, which charges the guns, or the ship was hit, which takes half of it.
    void charge_up(const Enemy& e);
    void jolt();
    void update_overdrive(MissionState& m, float dt);
    void throw_patch(const Enemy& e);
    void update_patches(MissionState& m, float dt);
    void hurt_patch(Patch& p, float damage);
    /// Whether an armour patch stops this shot, from either side, which is used up if so.
    bool patch_stops(Bullet& b);
    void update_riveter(Enemy& e, float dt);
    void update_sentry(Enemy& e, float dt);
    /// Whether it is a sentry's shot that hits another machine, which is used up if so.
    bool rival_stops(Bullet& b);
    // The flight recorders of Roll Call (world_roll_call.cpp).
    /// Fills Kane's scow for the act, and forgets what was found of its squadrons.
    void restock_scow(MissionState& m);
    void shake_scow(float damage);
    void throw_recorder(MissionState& m, const RollPlan& plan);
    /// The bundle at this index comes apart, with so many of it broken already.
    void burst_bundle(MissionState& m, std::size_t at, int broken);
    /// One is broken, or has gone by.
    void lose_recorder(MissionState& m, const Recorder& d);
    /// Whether an enemy's shot hits a recorder, which uses it up.
    bool recorder_stops(Bullet& b);
    void drift_recorders(MissionState& m, float dt);
    void update_roll_call(MissionState& m, float dt);
    // Wren and the ship she is building in Both Wings (world_wings.cpp).
    void open_yard(MissionState& m);
    /// Something came too close: she loses a patch of her suit and stays behind the wing for a moment.
    void hurt_welder(MissionState& m);
    /// Whether an enemy's shot hits the ship beside her, which uses it up.
    bool welder_stops(Bullet& b);
    /// Sends the next part past, if it is time.
    void set_adrift(MissionState& m, float dt);
    void drop_part(MissionState& m, int kind, Vec2 from);
    /// A thief after the parts, and a raider after Wren's line.
    void rob_yard(Enemy& e, float dt);
    void cut_line(Enemy& e, float dt);
    void update_yard(MissionState& m, float dt);
    void drift_yard(MissionState& m, float dt);
    // The race against Tanaka in Keeping Count (world_beacons.cpp).
    void open_heat(MissionState& m);
    void settle_heat(MissionState& m);
    void count_beacon(const LaneThing& t, bool hers);
    void steer_rival(MissionState& m, Wingman& w, float dt);
    void rival_fires(MissionState& m, Wingman& w, float dt);
    /// How much of her wake the ship is in.
    [[nodiscard]] float in_wake(const MissionState& m) const;
    void fly_runner(MissionState& m, LaneThing& t, float dt);
    void update_race(MissionState& m, bool announced, float dt);
    // The chase through the dark in The Ninth Seat (world_chase.cpp).
    void open_chase(MissionState& m);
    void steer_quarry(MissionState& m, bool announced, float dt);
    void update_chase(MissionState& m, bool announced, float dt);
    void bolt(Chase& c);
    void update_sleepers(MissionState& m, float dt);
    /// Machines asleep within `reach` of a noise at `at` are that much closer to waking up.
    void hear(Vec2 at, float reach, float stir);
    void wake_up(LaneThing& t);
    // The relay of Blackout (world_relay.cpp).
    // Hale's Hour (world_quiet.cpp)
    void open_quiet(MissionState& m);
    /// Flies the ship with its engine low, or lets it drift. False in any other mission.
    bool steer_quietly(const PlayerInput& input, float dt);
    void bring_quiet_things(MissionState& m);
    void steer_hale(MissionState& m, float dt);
    void knock_on_hulks(Quiet& q);
    void spotted(MissionState& m, float x);
    void update_quiet(MissionState& m, bool skip, float dt);
    void hale_calls(MissionState& m, bool skip, float dt);

    void open_convoy(MissionState& m);
    void bring_back(Convoy& c, Freighter& f);
    void hurt_freighter(MissionState& m, Freighter& f, float amount);
    bool convoy_stops(Bullet& b);
    void hurt_toll_gun(int i, float damage);
    /// `from` is where it goes off: outside the curtain it does nothing.
    void strike_toll_with(const std::function<bool(Vec2, float)>& struck, float damage, Vec2 from);
    /// Where the freighter closest to a machine at `from` is, if the ship is no closer to it.
    [[nodiscard]] std::optional<Vec2> freighter_target(Vec2 from) const;
    void board_freighter(Enemy& e, float dt);
    void update_toll(MissionState& m, float dt);
    void fly_freighters(MissionState& m, float dt);
    void ram_freighters(MissionState& m);
    void update_convoy(MissionState& m, float dt);
    void open_relay(MissionState& m);
    void load_relay(MissionState& m, float damage);
    void blow_fuse(MissionState& m, int circuit);
    void shut_core(MissionState& m);
    void go_dark(MissionState& m);
    /// Something of size `radius` hits the relay at `at`. False if nothing is there.
    bool strike_relay(Vec2 at, float radius, float shot, float force = 1.0f);
    void strike_relay_with(const std::function<bool(Vec2, float)>& struck, float damage);
    bool relay_stops(Bullet& b);
    /// Once it is dark, his machines hit each other.
    bool stray_stops(Bullet& b);
    [[nodiscard]] std::optional<Vec2> stray_target(Vec2 from) const;
    void shoot_from_ring(MissionState& m, float dt);
    void update_ring(MissionState& m, float dt);
    void update_relay_guns(MissionState& m, float dt);
    void update_locks(MissionState& m, float dt);
    void update_surges(MissionState& m, float dt);
    void update_relay(MissionState& m, float dt);
    // Bear on a line in Bring It Back (world_tow.cpp).
    void open_tow(MissionState& m);
    void hurt_towed(MissionState& m, float amount, Vec2 at);
    bool tow_stops(Bullet& b);
    void swing_towed(MissionState& m, float dt);
    void hook_towed(MissionState& m);
    void snap_line(MissionState& m);
    void saw_line(Enemy& e, float dt);
    void hurt_rock(TowHazard& h, float damage);
    /// A mine goes off, and up to `links` more on its chain after it, to each side.
    void set_off_mine(MissionState& m, TowHazard& h, int links);
    void throw_hazards(MissionState& m, float dt);
    void drift_hazards(MissionState& m, float dt);
    void strike_hazards(const std::function<bool(Vec2, float)>& struck, float damage);
    void ram_with_towed(MissionState& m, float dt);
    void drift_tow(MissionState& m, float dt);
    void update_tow(MissionState& m, float dt);
    /// Whether every lamp of the mast at the end has been shot out.
    [[nodiscard]] static bool mast_dark(const MissionState& m);
    void win_mission();
    /// The ship on its own once a mission is won: it waggles its wings and flies off.
    void fly_home(const MissionState& m, float dt);
    void lose_mission(MissionState::Loss loss);
    void update_boss(float dt);
    /// Goes on to the next step of the boss's script.
    void next_boss_step(Boss& b);
    void begin_boss_step(Boss& b);
    void move_boss(Boss& b, float dt);
    void drift_boss(Boss& b, float dt);
    void lap_boss(Boss& b, float dt);
    void dive_boss(Boss& b, float dt);
    void boss_attack(Boss& b, float dt);
    void light_spotlights(Boss& b, int count);
    void update_spotlights(Boss& b, float dt);
    /// The volley that lands in a spotlight, whoever holds it.
    void land_volley(Vec2 pos, float radius, int damage);
    /// Says over the radio what the boss has to say about it, in a mission.
    void boss_says(BossCue cue);
    /// Whether something at `pos` is stopped by the boss: its hull or a gun still working.
    [[nodiscard]] bool boss_touches(Vec2 pos, float radius) const;
    /// A shot or a blast at `pos` reaches it. Returns the damage dealt: none on its armour.
    float hit_boss(Vec2 pos, float radius, float damage);
    /// A smart bomb: the hull takes it, or the guns share it while they are all that can be hurt.
    void bomb_boss(float damage);
    /// Shares `damage` out between the guns it struck.
    float damage_guns(const std::array<bool, Boss::kGuns>& struck, float damage);
    /// Damage to `gun`, or to the hull if it is -1. Returns the damage actually dealt (none while
    /// invulnerable, less past what its armour takes in at once, capped at phase thresholds).
    float damage_boss(float damage, int gun = -1);
    void defeat_boss();
    /// Whether the music for a boss that was beaten or a mission that was won is still to come or under way.
    [[nodiscard]] bool fanfare() const;
    void rumble(Rumble r);
    /// Asks for the sounds that go with how things stand rather than with one event: a charge that
    /// builds up or is let go, a lancer taking aim, the radio, the last seconds of a race.
    void listen();
    /// The input with buttons held over from a menu masked out (see hold_buttons()).
    [[nodiscard]] PlayerInput unheld(const PlayerInput& input);
    void fire_orb(Vec2 pos, Vec2 vel, bool big);
    void fire_ring(Vec2 pos, int count, float offset, float speed, bool big);
    void fire_fan(Vec2 pos, int count, float spread_deg, float speed, bool big);
    /// A shell at the player that bursts into a ring of shots.
    void fire_shell(Vec2 pos, float speed);
    void burst_shells(float dt);
    void clear_enemy_shots();
    void explode(Vec2 pos, float size, int sparks, Blast kind = Blast::Wreck);
    void kill_enemy(Enemy& e, const Bullet* shot = nullptr);
    void player_destroyed();
    void start_run();
    /// Where a homing shot at `from` should steer: the nearest visible enemy or the boss ahead.
    [[nodiscard]] std::optional<Vec2> nearest_target(const Bullet& shot) const;
    /// Makes `b` seek, ahead of where the ship points now.
    void make_homing(Bullet& b) const;
    float random_weave_phase();

    Hull hull_;
    Outfit outfit_;
    SkillRanks skills_{};
    ShipStats stats_;
    Rng rng_;
    Player player_;
    std::optional<Vec2> aim_mark_;
    BackgroundSim background_;
    std::vector<Bullet> bullets_;
    std::vector<Bullet> bullet_births_;
    std::vector<Enemy> enemies_;
    unsigned enemies_made_ = 0;
    unsigned acting_ = 0;  // the serial number of the enemy whose turn it is, or 0
    std::vector<Enemy> births_;  // enemies made while enemies_ is being walked; they join at the end of the tick
    Effects effects_;
    std::vector<PickupFlash> pickup_flashes_;
    std::vector<PowerUp> power_ups_;
    std::vector<Crate> crates_;
    std::vector<Part> found_;
    int parts_left_behind_ = 0;
    std::vector<FoundNotice> found_notices_;
    std::vector<Part> trader_offers_;
    std::optional<DockBeacon> dock_beacon_;
    Rng loot_rng_;  // its own stream, so parts never change what else a seed plays out
    int cargo_room_ = 0;
    bool loot_ = false;
    bool trader_pending_ = false;
    bool trader_after_boss_ = false;
    int last_trader_wave_ = -10;
    int bosses_defeated_ = 0;
    Loadout loadout_;
    Specials specials_;
    PlayerInput prev_input_;
    float bomb_flash_ = 0.0f;
    bool auto_restart_ = true;
    bool run_finished_ = false;
    bool fire_held_over_ = false;     // see hold_buttons()
    bool special_held_over_ = false;
    std::optional<Rumble> rumble_;
    struct Heard {  // by listen(), a tick ago
        bool charging = false;
        bool lancer_aims = false;
        const Speech* radio = nullptr;
        float radio_age = 0.0f;
        float clock = 0.0f;
    };
    Heard heard_;
    std::uint64_t ticks_ = 0;
    std::uint64_t score_ = 0;
    std::int64_t salvage_ = 0;
    std::int64_t salvage_carry_ = 0;  // salvage find's hundredths, not yet a whole piece
    Challenge challenge_ = Challenge::Normal;
    std::int64_t base_xp_ = 0;        // pilot's XP when this run started
    std::int64_t xp_ = 0;             // XP earned during this run
    float level_up_timer_ = 0.0f;
    int level_up_level_ = 1;
    int armour_carry_ = 0;            // damage reduction's hundredths, deflects a hull point at 100
    float shield_timer_ = 0.0f;   // towards the emitter's next layer
    int lives_ = kStartLives;
    std::uint64_t run_ticks_ = 0;
    std::optional<std::uint64_t> beaten_at_;  // the tick a boss was beaten or the mission won, for the music
    int start_wave_ = 1;
    WaveState wave_;
    std::optional<Boss> boss_;
    std::optional<MissionState> mission_;
    std::optional<Checkpoint> checkpoint_;
    bool boss_beaten_ = false;  // the last boss was destroyed rather than cleared away
    float respawn_timer_ = 0.0f;
    float game_over_timer_ = 0.0f;
    bool spawning_ = true;
};

}  // namespace shooter
