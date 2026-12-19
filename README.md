# Space Shooter

An original vertical space shoot 'em up written in C++26 for Windows and Linux.
All artwork, music and sound are made for this project.

**Status: Phase 0, art direction.** No game code yet: the look is being chosen first.

- Plan: [docs/PLAN.md](docs/PLAN.md)
- Round 2 concept art (current): [docs/design/round2](docs/design/round2), hull specials in
  [docs/design/SHIPS.md](docs/design/SHIPS.md)
- Round 1 concept art: [docs/design/round1](docs/design/round1) (three directions: neon vector,
  painted hard-surface, retro pixel), each with three player hulls, four enemies, a boss,
  eight power-up icons and an in-game scene mock-up.

## Regenerating the concept art

The concept art is generated from shared vector geometry, so a change to a ship's
outline updates all three styles:

```sh
python3 tools/concept_art/gen_round1.py
python3 tools/concept_art/gen_round2.py
```

Requires only Python 3 (no packages). Output goes to `docs/design/round1/` and `docs/design/round2/`.
