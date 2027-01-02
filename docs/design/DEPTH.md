# What 3D makes possible

Step 2 of [the move to Godot](../PLAN.md#moving-to-godot): which new things to do in a flight the real 3D can carry, which to
build, which to leave, and where each would fit in the [campaign](STORY.md#the-eight-regions). Three of them can be played in
Tryouts today. This is a proposal: nothing here is decided before Javier has flown them.

## What a new dynamic has to do

- Be readable from above, the view of a crowd. Seen straight down, height is almost invisible: at the height of this
  camera, something has to lie far below the field before it looks a fifth smaller. So height can only have **two levels**, each
  with its own colour and marks, and never a scale to be judged. Older games came to the same. Zaxxon, which let the player
  fly at any height, needed [a shadow and an altimeter](https://en.wikipedia.org/wiki/Zaxxon) to make it playable, and RayForce
  has [two planes](https://www.hardcoregaming101.net/rayforce/), with one weapon for each.
- Work with a mouse and with a gamepad, on one button.
- Keep the rules flat. Every rule is on the 600 x 900 field, and the SDL version runs the same ones until the switch.
- Be something to decide, not only something to look at.

## The ideas

| Idea | What it is | Cost | Verdict |
| --- | --- | --- | --- |
| **The dive** | Hold a button and the ship goes under the field for a moment. Shots and ships of the field pass over it, and it can only hit what is down there too | Small: one number for the ship, each enemy and each shot | **Build.** In Tryouts now |
| **Enemies from below** | A group comes in under the field, in blue rings. Left alone, it surfaces behind the ship | Small, with the dive | **Build.** In Tryouts now |
| **The camera takes part** | It goes behind the ship by itself for a duel or a run through a lane, and back up for a crowd | Small: no rule changes | **Build.** In Tryouts now, for the captain |
| **A boss with an underside** | Its belly has the soft parts and its back the guns. Dive under it to get at them, for as long as the air lasts | Medium: a second set of parts for a boss, and its model from below | **Build**, with the next boss that is made |
| **Inside things** | The lane of Late for Dinner goes through a wreck or a station, with a roof that opens above the ship and walls on both sides | Medium: models, and the camera of the row above | **Build**, for one mission of each region that has a race |
| **Turning the whole flight** | The ship turns and the world with it, on a large area with a map | Large: the field, the waves, the stations and the autopilot all take the top of the screen for the front | **Later, on its own.** It makes another kind of mission (Tail, Quiet, Dark), not a better Tryouts |
| **A loop onto the tail** | The ship loops over whoever is behind it and comes down behind them | Small, but it takes the ship out of the player's hands for a second | **Leave.** The ship already turns to any side to shoot, so a loop wins nothing |
| **A roll that dodges** | A quick roll to one side that nothing can hit | Small | **Leave.** The dive does this, and the Phantom's dash is this |
| **Free height** | Climb and sink as far as wanted, and aim up and down | Large, and it can't be read from above | **Leave** |

## The dive

- `E`, or `X` on a gamepad (the left one of the four). It lasts for as long as the button is held, up to 1.3 seconds of air. All of it is back 2.6
  seconds later. Run dry, the button has to be let go first. A tap is a short dive of a third of a second. The arc beside the ship is the air that is left.
- The ship gathers way, puts its nose down and levels out at the bottom, half a second later, and the same way up with its nose
  up. It is safe from a quarter of the way down, a tenth of a second after the button, until it is back at that height. A
  ring runs out over the field where it goes through.
- Down there nothing of the field hits the ship, and the ship hits nothing of the field. Its shots stay below. Bombs, missiles
  and the special stay on the field. Nothing can be picked up, filled, guarded or docked at from there, and a gate that is
  flown under is missed. Only the doors at the end of a race go all the way down.
- What is below is blue and has a thin blue ring around it. Seen from above it stays at the spot of the screen that it is aimed
  at and only gets smaller. From behind the ship it lies lower.
- A machine that comes in below neither shoots nor rams, and only drones do it so far. Past two thirds of the field its ring turns red and closes in
  for 0.9 seconds, and then it is on the field, behind the ship.
- In Tryouts, every other lot of Wren's targets hangs below. In every flight, one group of drones in three comes in
  below.

What to look for while flying it:

- Is it clear what is below and what isn't, in a crowd and from behind the ship?
- Is it worth a button? It has to be a choice between dodging and shooting, and not something to hold all the time.
- Does it make the Phantom's dash and the shields worth less? Then it costs part of the special's charge, or only some ships have it.

## Where they would go

| Region | Mission | With |
| --- | --- | --- |
| 1 | Victory Lap | The camera, for the last phase of the Victory. No dive: region 1 is finished and stays as it is |
| 2, The Boneyard | The Broker | An underside. Her crane is below her |
| 2 | Bulk Lot, No Reserve | Enemies from below, between the wrecks |
| 3, The Count | On the Beat | Inside: the nine gates as rooms of a fortress |
| 3 | The Gate | The camera: behind the ship between its two halves |
| 3 and on | Follow the Post, Dead Reckoning | Turning the whole flight, if it is built by then |

The dive would be something Wren fits at the start of region 2, so that the first region teaches the ship and the second the
dive.

## Playing it

`godot --path godot -- --dives`, or `try-the-dive` in the packaged game. It is the whole game with the dive in every flight. Without
it nothing of this is there, and the SDL version doesn't have it at all. The rules are in `src/game/dive.hpp` and `world_dive.cpp`.
