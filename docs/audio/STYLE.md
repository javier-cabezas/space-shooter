# Sound style guide

Javier picked the direction in December 2026 from a page with four styles for each sound. Music comes later.

## Direction

| What | Style | What that means |
|---|---|---|
| Guns, missiles, enemies' fire, hits, the boss warning | **Steel** | Heavy metal and air: a short, dry crack with weight under it |
| Every explosion but the smart bomb's | **Core** | A reactor letting go: a dense note that dives and stutters as it runs down |
| The smart bomb, specials, pickups, rewards, menus | **Synth** | Bright synthesizers and bells, in D |
| What the pilot hears of the ship itself: the hull hit, the radio | **Cockpit** | Close and boxy, with the panel's beeps |

What he didn't pick by ear follows the same table: a new sound takes the style of what it belongs with.

## Rules

- **Everything is made by code.** `tools/audio/` synthesizes every sound in Python. No recordings, no samples and
  nothing by third parties.
- **Science fiction, not TNT.** An explosion is a pitch that falls. No bang of noise and no low rumble after it:
  only what is above the bass goes into the echo.
- **What is heard often is short and quiet.** Guns and hits sit well under everything else, and have several takes, played
  a little higher or lower each time, so none is heard as a loop.
- **The big moments get room.** A boss, a bomb, a hull hit or a pickup turns the guns down for a moment
  (`dip` in `kSoundSpecs`).
- **What warns is never drowned.** The lancer's aim, the alert before a dive or something from the side, the race's last
  ten seconds and the hull hit don't give way to anything.
- **A sound goes off with what it belongs to.** No swell before the smart bomb: it lands on the press.
- **A pause is a pause.** What the run was playing waits behind a menu and goes on with the run.
- **Position and size are heard.** A sound comes from its side of the field, but never from one ear only. The
  bigger the explosion, the deeper and louder.

## How it works

- `src/game/sound.hpp` lists the sounds. The run and the menus only ask for one; nothing in the simulation depends on
  whether anyone listens, and each is asked for at most once a frame, the loudest of them.
- `src/audio/mixer.*` mixes them without SDL, so it is tested like the rest. `src/platform/audio.*` reads the files
  and feeds the device. A computer without sound plays on, with a line in the log.
- The volume is in the options (`sound=` in `settings.cfg`, in percent).

## Making the sounds

```
pip install numpy scipy
python3 tools/audio/render.py              # all of them, about half a minute
python3 tools/audio/render.py laser beam   # or some
```

They go to `assets/baked/sounds/` (16-bit mono WAV at 44.1 kHz) and are committed, so a normal build needs no Python.

- `kit.py` has the oscillators, filters and echoes, and `sounds.py` a function for each sound. The list at
  the end of `sounds.py` has how loud each one is and how many takes it has.
- For a new sound, add it there and to `Sound` and `kSoundSpecs` in `src/game/sound.hpp` with the same name and number
  of takes. A test checks that every file is there and none is left over.
