# Sound style guide

Javier picked the direction in December 2026: the sounds from a page with four styles for each, and the music from
two rounds of listening to it over a recorded flight.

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
- The volume is in the options (EFFECTS there, `sound=` in `settings.cfg`, in percent).

## Music

The style is **Pulse**: synthesizers, with a sequencer that never stops and a big lead over it. All of it is in D, like the
Synth sounds, so a pickup or a fanfare never clashes with it.

| Piece | When | What it is |
|---|---|---|
| `hangar` | The menus, the talks, a trader, and Hale's Hour until he stops. His calls have no music | **Deck**, the crew at work: a slow, heavy groove of struck iron, steam and a low growl. 46 s |
| `flight` | Waves of enemies | **Breaks**: a drummer's syncopated breakbeat, with a calm of eight bars in the middle. 2:04 |
| `boss_warning` | The three seconds of the warning | Seven beats that climb to the boss's first |
| `boss` | From the moment it arrives | **Machines**: rolling toms and struck iron over a growling riff, with two sections at half speed. 1:50 |
| `victory` | A boss beaten, a mission won | Up to D major |
| `defeat` | A run or a mission lost | The flight's tune, sinking to a low D |

- **It sounds like the game looks:** low and dark, the hum of the ship under the hangar. Nothing cheerful in the menus.
- **The drums are played, not looped.** Every section has a groove of its own, no bar comes twice in a row, and every eight
  bars there is a fill. The first version had five or six different bars and was turned down for it.
- **The guns are heard over it.** The master takes 3 dB out around 3 kHz, where the Steel sounds are, and the drums 9 dB
  more. Struck iron stays low, or it is taken for a shot that lands.
- **The big moments get room** from the music too, half as far as the guns go down.
- **Pieces change on the beat.** The hangar and the flight have the same tempo, and one takes over from the other on the
  next beat. What a boss does is never waited for: its warning, its arrival and its end change the music at once.
- **An ending has 1.3 seconds to itself**, for the explosion or the jingle, before its music. The menus let that play out.
- **The flight goes on where it was**, from the next phrase, after a boss or a trader. A new run starts from the top.
- **Behind a menu the run's music goes on**, dull and low, so that it can be set in the options.

`src/game/music.hpp` lists the pieces. `Game::music` and `World::music` say which one goes with what is on the screen,
`src/audio/music.*` gets from one to the next, and `src/audio/vorbis.*` reads the files as they play. The volume is in the
options (`music=` in `settings.cfg`).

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

## Making the music

```
pip install numpy scipy numba soundfile
python3 tools/audio/music/render.py               # all of it, about two minutes
python3 tools/audio/music/render.py flight boss   # or some
```

It goes to `assets/baked/music/` (Ogg Vorbis, stereo at 44.1 kHz, about 6 MB) and is committed too.

- `synth.py` has the oscillators, filters, echoes and the sequencer, `instruments.py` the synthesizers and drums,
  `drums.py` the grooves and fills, and `pieces.py` the pieces with how loud each one is.
- A piece that goes round is written with four bars of a second time round after it, and the game goes back by one length
  from the end. So it starts clean, and what rings on past its end is over its start from then on. A test compares the two.
- For a new piece, add it to `PIECES` in `pieces.py` and to `Music` and `kMusicSpecs` in `src/game/music.hpp`, with the same
  name, tempo and length in beats.
