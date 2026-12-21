# Notes for Claude

## Keep the RPG design in step with the code

`docs/design/RPG.md` is the design of record for pilots, ship parts, loot, items, skills and
the screens around them. Each section has a **Built** part (what the code does) and a
**Planned** part.

- Any PR that changes these systems updates `docs/design/RPG.md` in the same PR. That covers
  `src/game/pilot.*`, `parts.*`, `hangar.*`, `saves.*`, `part_drop_chance` in `combat.hpp`,
  the stat and refit rules in `player.*`, the crate, trader, docking and screen-flow code in
  `world.*` and `game.*`, and the pilot, hangar, loadout, trader and crate screens in
  `src/platform/menus.cpp` and `renderer.cpp`. Move what the PR builds from Planned to Built,
  correct any number it changes (drop chances, prices, caps, part stats), and update the
  screen-flow diagram when screens or their transitions change.
- Mark a Build order step done with its PR number once the PR is opened, in a follow-up commit
  on the same branch.
- Design changes the user asks for go into the Planned parts, and into `docs/PLAN.md` when
  they change the roadmap.
