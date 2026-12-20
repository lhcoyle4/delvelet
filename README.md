# Delvelet

A tiny NetHack-inspired roguelike in C — one file, ~8 KB of source,
libc only, built to expand.

## Build & run
- Linux/macOS: `cc -O2 -std=c99 -Wall -o delve delve.c && ./delve`
- Windows: `cl delve.c` or MinGW `gcc -O2 -o delve.exe delve.c`
- Optional seed for reproducible runs: `./delve 42`

## Controls
hjkl / arrows / yubn diagonals to move, bump to attack, `.` wait,
`g` pick up, `i` inventory (letter = wield/wear/quaff/eat, `d`+letter = drop),
`>` descend stairs, `S` save, `L` load, `q` quit.

## Extending
- New monster: add a row to `MONS[]` (glyph, name, hp, atk, ai, min depth).
- New tile: add to the tile enum + `TILES[]` row.
- New AI behavior: add an `AI_` enum value and a branch in `ai()`.
- New item: add a row to `ITEMS[]` (glyph, name, kind W/A/P/F, power, min depth).
- Sections are banner-separated (RNG / tables / world / gen / FOV /
  combat / I/O / main) so they can split into files when it grows.

## v1 features
Procedural rooms + corridors, fog of war with memory, bump combat,
wander/chase/flee monster AI, depth scaling, HP regen, status line,
items + inventory (weapons, armor, healing potions, food, scrolls of magic
mapping/teleportation/fireball; equip affects
attack/armor, consumables heal), XP + levels (kill XP scales with monster
and depth; level-up: +4 max HP, +1 attack every other level), save/load (`delve.sav`, versioned binary;
full state incl. RNG, map memory, monsters, floor items, inventory, equipment).

Born Dec 20, 2026 as the first test "Route:" order through Model Router
(design: Claude Sonnet 5.5 coding lane; implementation + verification:
Wintermute).
