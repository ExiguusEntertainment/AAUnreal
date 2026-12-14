# Paladin source and route audit

December 14, 2026. This is source evidence and proposed route work, not a completed Paladin campaign proof. Coordinate proposals below have not been verified in a running game.

## Missing Cleric runes

The authoritative imported maps are under `Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/`. Their binary `THINGS`, sector heights, vertices and sidedefs establish:

| Rune | Source pickup | Access candidate, untested |
| --- | --- | --- |
| 5 | L20 Thing 113, type 313, (240, 1328), sector 93, floor 88 | At the existing (-64, 1640) route anchor, detour through (180, 1620), (224, 1452), (240, 1368), then collect and reverse. Sector 96 floor 72 leads through sector 95 floor 80 and sector 94 floor 88. The final alcove is 32 units wide. |
| 6 | L60 Thing 245, type 314, (0, 1510), sector 63, floor 264 | From the entrance's north corridor before opening the south door, investigate the west stair route: sectors 34/32/74/249/248/18/220/3, then 68/67/66/65/12/63. West stair portal midpoints are approximately (-227, 705), (-292, 734), (-356, 767), (-420, 801), (-480, 835). Each stair rises 24 units. Full walking anchors and collision clearance still need verification. |

Use separate conditional detour phases rather than changing existing static action indices. Paladin starts with Cleric runes 1 through 4. Existing L60 actions collect Rune 7 at (1292, -1234) and Rune 8 at (4048, 3540), but do not collect Rune 6. Later Earthbind `637` requires 6; the controller otherwise falls back to Confuse. Rune 5 enables Rejuvenate `45`, Confuse `25`, Blood Shield `52`, and Lavawalk `215`.

### L60 Rune 6 detour candidate, untested

Start at the existing campaign anchor (-6, -432), before opening southern door 250. Walk to (0, 400), use ordinary E toward (0, 476, 170) to open northern door 248, and wait for its ceiling to reach 240. Then walk these anchors in order:

`(0,560) → (-96,656) → (-224,704) → (-480,832) → (-464,880) → (-496,944) → (-584,944) → (-600,1200) → (-560,1472) → (-480,1600) → (-256,1600) → (-64,1560) → (-32,1510)`

At (-32, 1510), aim at the actual type 314 pickup actor at (0, 1510) and press E. The proposed standing floor is 248; the rune shelf is 264. Horizontal pickup distance is 32 units, within the ordinary 64-unit E reach with room for the height difference. Reverse the same anchors, reopen door 248 from (0, 560), then return through (0, 400) to (-6, -432). Preserve the original pending campaign action and static route indices.

Door 248 spans x-64 through 64 and y464 through 488. Its original floor is 120. Thing 283 is its type 1500 marker, with no nonzero lock or required-item marker. `NativeWadImport.cpp::BuildDoors` closes the marker sector on import and computes its open ceiling from the neighboring 256 ceilings minus the source 16-unit lip, giving 240. Normal travel and hold times are 1.5 and 2 seconds, so the return must use E again.

Expanded source-footprint checks at player radius 10 found no blocked headroom along the proposed legs. The west stairs rise through floors 128, 152, 176, 200, 224 and 248; the route also crosses shallow source details at 232 and the rune shelf approach at 264. The north loop via (-480, 1600) avoids the solid square pillar around (-384, 1536). Use precise arrivals through the stair bends and around pillars; static sampling does not replace live movement checks.

Wizard Thing 268, type 1009, starts at (-536, 872), roughly 70 units from the adjusted stair exit. The route avoids its capsule center, but legitimate combat is expected. Trophy scenery type 38 at (0, 1604) stays more than 77 units away. Ambient markers and wall-scroll markers in this area do not create additional doors.

Source references: original `Exe/L60.MAP` THINGS, LINEDEFS, SIDEDEFS and SECTORS; `NativeWadImport.cpp::BuildDoors`; `NativeWadPlayer.cpp::Use` for E reach; `NativeWadScenerySource.cpp` and original object `.INF` definitions for scenery classification. No runtime success is claimed for this detour. Buying the missing rune is a separate alternative: original Store tier 2, catalog value 5,000 copper from `OBJS/rune14/rune14.INF`.

No Cleric rune pickup exists in the original L30, L301, L531, L31 or L22 maps. In particular, L531 has no Rune 7 pickup. Its Thing 118, type 378 at (1064, 108), adds a journal page on collection and destroys itself; it is not a spell scroll.

## Store stock and prices

`NativeWadItemSource.cpp::ReadWadShopStock` imports numeric adventure tiers from original `Source/STORE.C`; `ADVENTURE_NONE` is tier 0. Prices below come from authoritative object `.INF` files, not the older `OBJDESC.TXT` listing.

| Item | Minimum Store tier | Copper | Effect |
| --- | --- | --- | --- |
| 806 | 1 | 150 | Halves the current poison level |
| 807 | 4 | 600 | Cures poison |
| 313 | 2 | 1000 | Cleric Rune 5 |

None can be bought at starter tier 0. The initial basket therefore cannot exchange a healing potion for a cure or Rune 5. Resist Poison scroll 352 is not in Store stock.

## First quest survival evidence

L531 has Healing Potion 800 at Thing 87 (-1008, 388), sector 13 floor 56, and Thing 88 (2664, 1664), sector 17 floor -56. The western potion is 152 units above the entrance floor. The eastern potion borders sector 12 floor -8 across a 48-unit drop: a detour from the existing second ledge could collect it and jump back. This is untested.

L31 has Reduce Poison 806 at (2888, 152), (3042, -241) and (3004, -240), and Greater Healing 801 at (2848, 160). These are far beyond its entrance. L22 has full cures 807 at (-1904, 2242) and (-1604, 2064).

### L31 supply detour: original pickups verified

The existing (2448, 344) anchor is in sector 5, floor 40. A one-sided wall at x2520, y143 through 384 blocks a direct walk east toward the supplies. The pickup room is reached from the **east**, through the doorway at x3232, y-304 through -184.

Use the later existing (3880, -488) anchor as the proposed detour start: (3880, -244) -> (3200, -244) -> (3200, -96) -> (2848, -96) -> (2848, 104). Aim at the actual Greater Healing 801 actor centered near (2848, 160) and use E. Then move to (2888, 104), aim at the actual Reduce Poison 806 actor near (2888, 152), and use E. Reverse the same walking anchors to return to (3880, -488).

The entry crosses sectors 19 floor 16, 17 floor 32, 155/50/95 floor 16, then room 21 floor 0. Both pickups sit on sector 156's 40-high shelf, x2784 through 2912 and y128 through 192. Proposed standing y104 stays on the adjacent lower floor, 56 horizontal units from the healing potion and 48 from the weaker cure. E reaches 64 units; actual pickup-center height, sightline and collision clearance must be verified in game. A jump may be needed if the reach fails. Do not walk directly from (3200, -244) to (2848, -244): another 40-high shelf, sector 161 at x2944 through 3072 and y-256 through -192, blocks that shortcut.

Consuming 806 requires its own ordinary ready/use survival branch; helpers checking only 807 will leave it unused. The weaker potion changes poison to its upper half (77 becomes 39), and cannot clear the final point by itself. Normal poison decay can finish recovery.

L531's Druids are Things 85/105 at (1472, 2852)/(1272, 2860), both sector 5 floor 16. The existing route stays on sector 14 floor 128 through (660, 2520), then drops at (710, 2700). This offers a potential ranged approach before descending.

However, the explicit poison attacker is **Banshee Thing 116, type 1012, at (1584, 1900)**. Its scream triggers within 240 units, affects a 250-unit area, and carries Poison and Mana Drain. It resists Normal, Piercing, Mana Drain and Poison. Earth Smite deals Normal damage, so it is unsuitable for this target. Paladin already owns Push `43` (300 mana) and Wolf Speed `432` (1500 mana). Actual Push inputs to keep the Banshee outside scream range, or renewing speed after the long recovery rest, are legitimate tactics to test. Neither tactic is claimed verified here.

The carried 701/702/702/703 armor is already correctly worn. Types 246, 249, 247, 251 and 244 are water gourd, banana, meat, pineapple and carrot, not spare armor. Their ordinary consumption can maintain natural regeneration, whose health/mana rates depend on food/water.

## Controller assumptions identified

- First quest Town Hall completion and focused named reload still contain Priest name/class guards. Make these match the selected review class while preserving Priest defaults.
- L40's flight escape Confuse branch is gated on class 4. Cleric school plus actual owned runes 2/5 also permits Paladin.
- Preparation currently labels/checks Lavawalk prerequisites as 4/7/5; the actual spell is `215`. Align the projection and message with owned runes 1/2/5.
- Keep explicitly Priest-only L20/L60 regression fixture guards unchanged. Generic ManaAtLeast and Rejuvenate targets already clamp to character maxima.

Runtime update: L31AllCures31 opened original door 50 and collected Greater Healing 801 and all three weaker cures 806 through normal E. Door 50 is controlled by source Thing 108: floor/closed ceiling 16, open ceiling 160, 1.5-second travel and 2-second hold, no key. It must be reopened on return. The final two cures were reached from (3042,-181) and (3004,-181). Selected-class Town guards, the L40 Cleric-school gate and the Lavawalk prerequisite projection are corrected in this working pass. L22 completion and the later rune detours remain separate verification tasks.
