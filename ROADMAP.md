# Delvelet Roadmap — ordered by fun per effort

Route orders pick the next unchecked item unless Case directs otherwise.
Sources: NetHack (the ancestor), Caves of Qud (the successor), and
Delvelet's own design principles:
- Loot makes sense for where it came from (context-specific drops).
- Prices compute from scarcity x greed x environment; charisma is a nudge.
- Rare things are rare (scrolls from casters, hardly ever in shops).

## Done
- [x] Core loop: gen, FOV, combat, AI, depth (v1)
- [x] Items + inventory, equip/consume (v2)
- [x] Save/load (v3) · XP/levels (v4) · Scrolls (v5)
- [x] Context-specific drops, elite casters (v5.1-v5.2)
- [x] Economy: gold, shops, wandering merchants, scarcity pricing (v6)
- [x] Charisma as minor price factor (v6.2)

## Next — high fun, low effort
1. [ ] Traps & secret doors (NetHack) — hidden ^, search command
2. [ ] Hunger clock + corpses (NetHack) — food matters, eat what you kill
3. [ ] Status effects: poison, paralysis, confusion (NetHack)
4. [ ] Monster special attacks: dragon breath, shaman/wizard spellcasting
5. [ ] Identification game: unknown potions/scrolls, learn by use (NetHack)
6. [ ] Ranged combat: bows, throwing, line-of-fire
7. [ ] Haggling + merchant memory/reputation (Delvelet economy, deepened)
8. [ ] Factions & reputation (Qud) — goblins remember what you did
9. [ ] Cooking (Qud) — combine ingredients for buffs; rat meat + cheese = ?
10. [ ] Pets/companions: tame, follow, fight (NetHack/Qud followers)

## Mid — bigger systems
11. [ ] Character creation: classes, attributes (STR/DEX/CON/INT/WIS/CHA)
12. [ ] Mutations (Qud) — choose physical/mental mutations at level-up
13. [ ] Cybernetics/implants (Qud) — installable body upgrades, license tiers
14. [ ] Tinkering/crafting (Qud) — build gear from scrap and bits
15. [ ] Wands, rings, amulets, cursed/blessed, enchanting (NetHack)
16. [ ] Gods, prayer, alignment (NetHack)
17. [ ] Procedural history & lore (Qud) — generated legends, ruins with pasts
18. [ ] Dynamic settlements (Qud) — villages with roles, quests, gossip
19. [ ] Special levels: mines, Sokoban-like, vaults (NetHack)
20. [ ] Win condition: the Amulet at depth 10, climb out (NetHack ascension)

## Art & presentation
- [ ] Color palette pass: depth-tinted dungeon, rarity-colored items
- [ ] Tiles mode (optional): sprite glyphs alongside ASCII
- [ ] Message log with history scrollback
- [ ] Sound: terminal bell events -> optional chiptune hooks
- [ ] Death screen: epitaph, score, conduct summary (NetHack) / elegy (Qud)

## Long horizon
- [ ] Overworld map with zones (Qud) instead of pure descent
- [ ] Procedural quests from faction state
- [ ] Mod data files: monsters/items as external tables
