# Classic interface follow-up, December 27, 2026

The first [RC33 playtest](../PlayerReview-v0.04.md#first-playtest) led to four connected changes. The checks below used the UE 5.6 Editor build of source `2caad2cf` on main. The v0.04 tag and tested installer still describe the earlier build.

## What changed

- Town shares the dungeon HUD's right-hand pages, bottom gauges, rune entry and cast logic. Projectile, Leap and Blink casts need a dungeon view and give a message in Town. Town services keep their own transactions and display feedback in the tan bar. Modal dialogs take priority over spell input. The communication button remains reserved for multiplayer.
- New characters receive the 23 introductory pages, the spell index and their school's starter spell pages before the first save. Existing saves keep their own journal. At zero XP the Town HUD opens page 0 when present.
- Right mouse in cursor mode shows the original eye and inspects on release. Shift-click sells one eligible bag item at the active merchant. Alt-click on a world pickup attempts an empty equipment slot before storage. Left Shift takes precedence. A drop can displace one physical item, with compatible stacking taking priority. An incompatible multi-item stack cannot fit in the hand.
- The port clears all eight printed armor values, preserves their borders and uses the original glyph inset. Animated masks retain only the source glow pixels in the jewelry art. Pressed controls move one logical pixel down and right and use cue 6003.
- The standalone title sequence uses the supplied COMPANY, PRESENTS and BEGIN1 images, existing TITLE music and cue 3501. Normal automated runs skip it. Use the explicit preview option below for a rendered check. The single new asset is `Content/WadInterface/Graphics/ClassicInterface.uasset` (267,970 bytes, SHA-256 `4af8898e61567fc4781665e1cc26caef51c2b54d58297b85e42827605132c73d`).

## Verification

| Check | Result |
| --- | --- |
| UE 5.6 Editor and asset import | Editor build passed. Import produced three screens, both eye cursors, two samples and 23 jewelry masks with zero errors and warnings. |
| Focused native run | 72 of 72 passed in 35.31 seconds. Coverage includes character slot isolation, help for each spell school, Town panels and casting, merchant refusal, sale and disk reload, swaps, pickup modifiers, form pixels, glow masks and title timing and skip. |
| Rendered standalone tests | Two isolated, muted runs at 1280 by 800 passed. The first skipped the intro. The second ran it to completion and waited for the healing flash to expire before comparing Bank frames. |
| Full native run | 467 of 467 passed in 148.90 seconds. No crash or verification errors. |

The rendered scenario held the Create button down before releasing, created a Priest and entered through the saved character preview. It opened the journal, cast Rejuvenate in the Inn, examined a Bank ring on release, switched to Equipment and visited the Store and quest dialog. Rejuvenate spent 50 mana entering runes and 1,000 casting. Health was already full. Two Bank frames differed at exactly 2, 4, 4 and 2 source pixels across the four ring cells, with no other changes in the stock grid. The mana waveform and potion gauge frames also changed.

The first focused run (ClassicTarget2) passed 71 of 71 in 98.44 seconds. The first full run (ClassicFull3) passed 466 of 467 in 168.23 seconds. CharacterSlotIsolation still required an empty journal for a new Rogue. It now checks the exact starter pages in the active and saved Rogue slots and verifies that the Priest kept the correct spells and earned page 407. Only the tests module changed between that full run and the final checks.

## Local evidence

- `ReviewArtifacts/NativeIteration/ClassicTarget4` and `ReviewArtifacts/NativeIteration/ClassicFull4` hold the final receipts. The earlier runs remain alongside them.
- `Saved/ClassicVerification/Classic4.json` covers 456 plugin source files, with snapshot SHA-256 `1567c93405fa20633911bc1d9c2422fe441be01661cf0f6523f90a61e080351a`.
- `Saved/ClassicUI-Import2`, `Saved/ClassicUI-Render01` and `Saved/ClassicUI-Render03` contain the import and rendering logs. The 15 final images are under `Saved/ClassicUI-Render03/Screens`. The final captures and both final test runs used the same runtime module, SHA-256 `467109ce16887c7e7c2c4a472994ffeff9f18f650dd5ea9c9385872a417b3701`.

For another capture, run the Editor in standalone game mode on `/Game/Maps/WadTown?WadTitlePreview` with `-ExecCmds=aa.ReviewClassicUI`, a fresh absolute `-UserDir` ending in `ClassicUI-<unique ID>`, and the normal hidden, muted, offscreen verification flags and local network overrides. The command refuses an existing SaveGames directory. The interface asset can be regenerated with the `ImportNativeWadInterface` commandlet using the bundled originals.

Audio playback by ear, hands-on feel, new Shipping campaigns and installer acceptance remain pending. No release payload was generated or published by this pass.
