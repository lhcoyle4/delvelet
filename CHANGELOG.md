# Delvelet — iteration log

Built Dec 20, 2026 through Model Router "Route:" orders: Case directs,
Wintermute orchestrates, provider models take lanes. Each entry is one
routed iteration.

## v1 — Core roguelike (Route order #1)
- Design dispatched to the coding lane (Claude Sonnet 5.5): single-file C,
  data-table tiles/monsters, flat entity array, banner-separated sections.
- Implemented + verified by Wintermute: procedural rooms/corridors, fog of
  war with memory, bump combat, wander/chase/flee AI, depth scaling,
  HP regen, seedable RNG. 8.2 KB source, libc only, Linux + Windows.

## v2 — Items & inventory (Route order #2)
- Item table (weapons/armor/potions/food, depth-gated), floor items,
  `g` pickup, `i` inventory screen, wield/wear/quaff/eat, drop.
- Equipment modifies attack/armor; consumables heal. 11.9 KB.
- Testing found and fixed an EOF hang in piped input.

## v3 — Save/load (Route order #3)
- `S`/`L`, versioned binary save (`delve.sav`, ~3.9 KB): RNG state, map +
  explored memory, monsters, floor items, inventory, equipment.
- Pointers stored as table indices; corrupt/incompatible saves rejected.
  Round-trip verified. 14.2 KB.

## v4 — XP & levels (Route order #4)
- Kill XP scales with monster stats + depth; curve level*20.
- Level-up: +4 max HP/heal, +1 attack every even level.
- Save format bumped to v2. 14.7 KB.

## Repo
- Published to GitHub Dec 20, 2026 (Route order #5).

## v5 — Scrolls & spells (Route order #6)
- Scroll item kind `?`: magic mapping (reveals level), teleportation
  (random safe tile), fireball (6-12 dmg to nearest visible monster,
  XP on kill). Read via inventory letter; consumed on use. 15.8 KB.

## v5.1 — Scroll rarity & context-specific drops (design note from Case)
- Scrolls are rare: floor scatter includes one only ~2% of item slots.
- New elite casters: goblin shaman (depth 3+) and dark wizard (depth 5+),
  the only monsters that drop scrolls (60% on death, depth-appropriate).
- General drop system: MonDef.drop = item kind; loot is context-specific
  by construction. No fireball scrolls off slimes. 16.6 KB.

## v5.2 — Context-specific loot everywhere (Case's design principle, retroactive)
- Rats drop food (rat meat / piece of cheese, new drop-only items) 50%;
  goblins weapons 30%; orcs weapons 45%; trolls armor 40%;
  dragons potions 80% (hoard); shaman/wizard scrolls 60%.
- Per-monster dropchance field; drops are depth-appropriate.
- Principle: loot makes sense for where it came from. 16.7 KB.

## v6 — Economy: gold, merchants, scarcity pricing (Route order)
- Gold: start 20; monsters drop context-scaled purses (richer prey pays more).
- Wandering merchants `h` on ~45% of levels; bump to trade, buy/sell UI.
- Prices = base x scarcity x merchant greed x environment:
  scrolls 3x scarcity and only ~5% stocked; food pricier deeper;
  each merchant has a greed personality 0.80x-1.60x. Sell at 40%.
- Save format v3 (gold persists). 20.4 KB.

## v6.1 — Proper shops (clarification: shops, not drops)
- Shopkeepers `H` (40% of traders): established shops stock 8 wares at
  fairer greed 0.70x-1.10x; wandering merchants stock 6 at 0.80x-1.60x.

## v6.2 — Charisma (minor) + ROADMAP.md
- Charisma stat (starts 10, +1 every 3rd level): price nudge +-1%/point,
  capped +-10%. Scarcity/greed/environment remain dominant (Case's call).
- ROADMAP.md: NetHack + Caves of Qud systems ordered by fun/effort.
  Save v4. 

## v7 — Traps & secret doors (Roadmap #1, "Route: next")
- Hidden traps ^: dart (1-4), pit (2-6), teleport; 2-4+depth/2 per level.
- Secret doors look like walls; bump (1/3) or search `s` (50%) reveals;
  search also reveals adjacent traps (60%). Save v5. 22.4 KB.

## v7.1 — Browser version
- delvelet.html: full JS port (all v7 systems), save via localStorage.
- Live at https://lhcoyle4.github.io/delvelet.html for playtesting on Lemur.

## v7.2 — Combat log (playtest feedback)
- Browser: running log panel right of grid, newest first, turn-stamped,
  <=140 chars/entry. Attacks narrate weapon, verb, body part, damage
  math (raw-armor), and target HP remaining.

## v7.3 — Persistent "look" (playtest feedback)
- Peripheral-vision panel above the log: <=140-char room description,
  updated every move, names visible monsters. 8 room themes (dripping
  cavern, sandy hollow, crystal grotto, ossuary...).
- Combat misses cite footing ("poor on loose sand") from room theme.

## v7.4 — Connectivity guarantee (playtest bug)
- Spawn room could be sealed off from the stairs. Gen now flood-fills
  from spawn; if stairs unreachable, carves an emergency corridor.
  Fixed in both C and browser builds.

## v7.5 — Corridor glyph (playtest feedback)
- Corridors no longer share '#' with walls: browser draws corridors as
  middle-dot, C as ':'. '#' means wall, only wall.

## v7.6 — Debug mode (playtest feedback)
- F2 (or backtick) toggles debug: log entries append hit roll vs needed,
  damage dice, armor. F11 avoided (browser fullscreen).
- Debug expanded: AI decisions (pos/hp/dist/sees/mode), shop price math
  (base x scarcity x greed x cha), state line (rng, counts, equipment).
