# Notes for Claude

## Keep the RPG design in step with the code

`docs/design/RPG.md` is the design of record for pilots, ship parts, loot, items, skills and
the screens around them. Each section has a **Built** part (what the code does) and a
**Planned** part.

- Any PR that changes these systems (`src/game/pilot.*`, `parts.*`, `hangar.*`, `saves.*`, the
  crate, trader and docking code in `world.*` and `game.*`, or the hangar, loadout and trader
  screens) updates `docs/design/RPG.md` in the same PR. Move what the PR builds from Planned
  to Built, and correct any number it changes (drop chances, prices, caps, part stats).
- Build order steps are marked done with their PR number.
- Design changes the user asks for go into the Planned parts, and into `docs/PLAN.md` when
  they change the roadmap.
