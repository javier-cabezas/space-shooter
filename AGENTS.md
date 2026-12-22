# Project instructions for AI coding agents

These instructions apply to Antigravity, Claude Code, and any other agent working in this repository.

## Keep the RPG design in step with the code

`docs/design/RPG.md` is the design of record for pilots, ship parts, loot, items, skills and
the screens around them. Each section has a **Built** part (what the code does) and a
**Planned** part.

- Any PR that changes these systems updates `docs/design/RPG.md` in the same PR. That covers
  `src/game/pilot.*`, `parts.*`, `hangar.*`, `saves.*`, `part_drop_chance` in `combat.hpp`,
  the stat and refit rules in `player.*`, the crate, trader, docking and screen-flow code in
  `world.*` and `game.*`, and the pilot, hangar, loadout, cargo, trader, result and crate
  screens in `src/platform/menus.cpp` and `renderer.cpp`. Move what the PR builds from Planned
  to Built, correct any number it changes (drop chances, prices, caps, part stats), and update
  the screen-flow diagram when screens or their transitions change.
- Mark a Build order step done with its PR number once the PR is opened, in a follow-up commit
  on the same branch.
- Design changes the user asks for go into the Planned parts, and into `docs/PLAN.md` when
  they change the roadmap.

## Review with Neon before opening a PR

Every PR first goes through a local review loop with agy Neon in the clone on Javier's PC. Push
the branch, have Neon review the diff against `main` (read-only), fix what is real, and repeat
until nothing critical or major is left. Then open the PR.

## Build, tests, and code style

- Language is C++26 across GCC 14+, Clang 20+, MSVC, and `clang-cl` (see `CMakePresets.json`
  and `.github/workflows/ci.yml`). Always test with `-DSPACE_SHOOTER_WERROR=ON` and run
  `ctest --preset <preset>`.
- Core simulation (`shooter_core`, under `src/game/` and `src/core/`) has no SDL dependency
  and is deterministic for a given seed and input sequence, so gameplay and menu logic are
  tested directly in Catch2 (`tests/`).
- The built-in bitmap font draws uppercase ASCII (`A-Z`, `0-9`, spaces, `-`, `:`, `.`, `+`,
  `%`, `/`, `<`, `>`, `_`, `?`, `!`, `,`, `'`); anything else is drawn as a gap, so keep to these in in-game text.
- All artwork is generated vector SVG in `tools/art/` following `docs/art/STYLE.md`, except the
  portraits of the squadron and the aces: 3D renders kept as PNG in `assets/src/portraits/`. Baked
  PNGs and `icon.ico` under `assets/baked/` are committed so normal builds need neither Python
  nor `resvg`.
