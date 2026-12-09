# Development log

Progress is appended here while the unattended playable-loop work continues. PLAN.md remains the feature checklist; a passing focused replay does not imply complete campaign parity.

## 2026-11-27 13:15 CST

- Resumed from `cf98408a` with the carried original-class Priest's successful L61/L40 route.
- Built the Editor module successfully and ran `FinalCampaignReload` in a fresh process. Verified Priest class 4, level 8, 825,122 XP, all seven quest-return maps, consumed Orb of Destruction, 101 gold, and no repeated reward after dismissing the result pages normally.
- Saved `NativeWadOriginalClassCampaignCompleteReview`. Evidence: `Saved/Logs/PlayableLoops-OriginalClassFinalReload.log` and `PlayableLoops-CampaignTown6Chain-OriginalClassL61GroundedInvisibility.log`.
- Committed and pushed milestone 218 as `2f2553cc` (`Verify original-class Destruction return and final save restart`). Loop 5 remains open for missing creature families; loop 13 still requires the final continuous Windows campaign.
- Started parallel source work on missing Destruction creatures, consumable gaps, and the classic Notes/Journal forms. Builds, imports, and gameplay readers remain serialized to avoid sharing live assets or DLLs.
- Confirmed Cure Poison item 807 is skipped because its source uses `SET PLAYER POISON LEVEL` with zero data. A bounded importer fix and use regression are underway.
- Confirmed the current HUD's Journal button occupies the original Notes position. Notes is a separate editable character text field, not the authored journal pages. Restoring both source positions and the original Notes/Journal switches is underway.
- Existing unrelated editor settings, review artifacts, launch scripts, and session handoff files are being preserved.

## 2026-11-27 13:23 CST

- Source changes are ready for verification: both poison cures; classic Notes/Journal editing and persistence; Wyvern, Orange Dragon, Hydra, and Momma Dragon encounters; and unrestricted original Orange Wizard/Gargoyle placements.
- New creature behavior includes the Wyvern's grounded acid attacks, flying dragons that advance while firing, and the Hydra's liquid confinement, dipping/emergence, and sink death. The original Momma Dragon uses DRAGON4 art. Its source treasure key is commented out, so no extra key drop is being invented.
- New regressions cover cure rounding/consumption, Notes editing and the source text limit, and creature behavior. A combined serial Editor build has started; none of these changes is marked verified yet.
- Prepared normal-input replays for partial cure → restart → full cure → second restart, and Notes typing/editing → original Journal switches → map travel → fresh-process reload. Rendered Notes verification will follow the headless checks.
- Jewelry audit found a broader missing system: the original equips one necklace and four rings independently of the ready hand. The current port's passive jewelry is tied to the single ready hand. Equipment slots and persistence must be restored before claiming Bank jewelry parity.

## 2026-11-27 13:25 CST — cross-review findings

- The new creature review found a missing Hydra death transition: the source removes it after sinking, while the first implementation left an exposed corpse. The fix must also retain defeated state in checkpoints so hiding the corpse cannot make it respawn on reload.
- Flight needs a distinct source speed cap. Earlier step 212 correctly removed Unreal's inherited 600-unit default but equated the flying cap with walking step speed. The source separately specifies acceleration and maximum velocity. The new dragons expose this difference; the existing flying families are being audited too.
- Prepared `scripts/refresh_native_encounters.py`. It checks restored actor counts against the original WAD THINGS records and checks that existing native surface mesh references and transforms survive the gameplay refresh. Expected new L40 placements are four Orange Dragons, six Hydras, and one Momma Dragon; L71 has one Wyvern.
- The serial Editor build is still compiling the changed headers and modules. No build/import/gameplay verification result is claimed for this batch yet.

## 2026-11-27 13:27 CST — remaining spell audit

- Compared the native catalog with all 108 source spell definitions. Current coverage is 39: 35 projectile spells, three timed spells, and Rejuvenate. The 69 remaining definitions are now explicitly listed by effect group in PLAN.md.
- Confirmed the original has no extra spell-learning or minimum-level gate for these records: school and owned compatible runes control access. Runes remain physical inventory and are not spent on casting.
- Found a small casting discrepancy to correct: the source clamps a negative success threshold to zero, retaining a one-percent success chance on roll zero. The native generic spell path currently always fizzles when the calculated threshold is negative.
- Selected a bounded next spell group that reuses existing state: Purify Blood, Heal, Arcane Feather Fall, Mage Shield, and Mage Fly. The broader missing timed statuses remain separate work.

## 2026-11-27 13:28 CST — build correction

- The first combined build compiled the creature, importer, HUD, cure, and regression changes but failed on one Slate reply API name in Notes input. Corrected `FReply::SetKeyboardFocus` to this engine version's `SetUserFocus`; verification is still pending.
- Applying the cross-review Hydra death/persistence correction and distinct source flight caps before the next build. Grounded walking speeds remain separate. Full discrete flight acceleration, vertical slope, and source edge-escape navigation remain explicit follow-ups.

## 2026-11-27 13:39 CST — verified milestones 219–221

- Corrected build passed. All 22 WAD regressions passed, including both cures, Notes editing, independent flight caps, Hydra movement/death, and a complete level-checkpoint restore that does not resurrect a hidden defeated Hydra.
- Refreshed all five affected maps. Verified 42 restored creature placements against original THINGS records, with all 6,647 checked native surface meshes and transforms preserved. Evidence: `Saved/Logs/PlayableLoops-RestoredEncounters-PublicComponentsImport.log`.
- Imported the six original Notes graphics and refreshed the cure catalog. The first HUD import attempt used an incorrect command alias; the corrected import uses `AA.CreateClassicWadHUD`. Initial encounter-script checks used private/non-reflected APIs; the final script validates public movement, collision, art, and original thing identities.
- Poison-cure gameplay checks passed across three processes: partial cure 5→3, full cure 3→0 after reload, and a second reload with both potions consumed. Health, mana, unrelated inventory, and the 200-water cost were checked.
- Rendered Notes and Journal reviews passed normal typing/editing, tabs/newlines, scrolling, reciprocal buttons, focus return, map travel, and fresh-process reload. The null-RHI button fixture lacked a usable viewport, so interface verification uses real offscreen rendering.
- Inspected the original Notes form capture: [Notes](Saved/PlayableLoops-Rendered-Notes-notes.png) and [reloaded Notes](Saved/PlayableLoops-Rendered-NotesReload-notes.png). The known magenta-sky/palette question remains open in PLAN.md.
- The next parallel assignments are active: early-campaign creature families; necklace/four-ring equipment plus source passives; five additional utility spells and classic Options/Controls. Their source edits remain separate from the built snapshot being committed now.

## 2026-11-27 13:43 CST — checkpoint pushed and L40 replay

- Committed and pushed verified milestones 219–221 as `58addd5c` (`Restore classic Notes, poison cures, and Destruction creatures`), including 523 LFS objects / approximately 25 MB of saved content. The next parallel source changes remain unstaged.
- Replayed the carried Priest's actual L40 arrival with the restored enemies active. Both lifts, both gate switches, flight supplies, ledge crossing, Orb of Destruction, and Key 4 pass. Orange Dragon Thing 168 defeats the character on the return passage before the final door. Evidence: `Saved/Logs/PlayableLoops-CampaignTown6Chain-OriginalClassRestoredL40Encounters.log`. Loop 5 remains open; the earlier completed turn-in was before these encounters were restored.
- The next source batch now covers all four early creature families, jewelry slots and Bank passives, source melee variance/critical rules, five utility spells, classic Options/Controls, and creature Look. Ordinary Elf/Druid treasure drops and remaining conservation effects are also being implemented. These are pending integration build and runtime checks, not completed checklist claims.

## 2026-11-27 13:54 CST — second batch integration

- Froze the parallel source edits and started the next combined Editor build. The batch now includes 98 early-campaign creature placements, Elf/Druid drops, necklace/four-ring equipment, Bank attribute/regeneration passives, conservation items, six new utility spells including Sustenance, and classic Options/Controls/creature Look.
- Added normal UI reviews for original jewelry placement/remove/replace with a readied weapon and for Options/Controls persistence. Updated the elemental melee review to check the source variance/critical roll and exact typed result rather than assuming a fixed hit.
- Cross-review found periodic poison damage ignored poison protection. Added the source guard while retaining poison decay and a real needs-tick regression before the build.
- The build found one Options-slider coordinate type conversion; corrected that line for the next incremental pass. Other pending source audit fixes are the magical shield cap/order, Town ready-hand flight reactivation, and avoiding float-scaled treasure random draws.
- The original has a shared 4,096-entry random table. New treasure helpers preserve the item/quantity decision for each input; native random selection does not yet reproduce that synchronized table or its exact sequence/distribution. This remains a source-parity and future multiplayer consideration.

## 2026-11-27 14:20 CST — 35 regressions and rendered checks

- All 35 WAD regressions pass in `Saved/Logs/PlayableLoops-JewelrySpellsFormsCreatures-VerifiedAutomation.log`. The initial utility-spell fixture matched modifier shortcuts for keypad 6/7; matching the complete plain-key chord corrected the fixture. The runtime spell definitions passed afterward.
- Refreshed and validated all ten affected maps, including all 98 early-family placements. The combined checked placement count is 140, and all 11,259 checked native surface mesh references and transforms were preserved. Evidence: `Saved/Logs/PlayableLoops-EarlyCreatures-AllTenMaps-Import.log`.
- The original toggle graphics exist as `.PIC` files although their form references omit the extension. Added the real source-file fallback and completed the HUD/item import. The source Look catalog contains 47 creature descriptions, including packed Elymas identity 50158.
- Rendered jewelry checks pass placement in the original neck/four-ring boxes, weapon retention, independent effects, removal/replacement, save, and new-process restoration. The controlled fixture explicitly sets Accuracy 35 and uses an actual amulet in the neck slot; earlier fixture assumptions about a water-walking ring and legacy stat order were corrected.
- Inspected [worn equipment](Saved/PlayableLoops-VerifiedRendered-WornJewelry-equipment.png). Source art and the five original jewelry locations are visible.
- Rendered Options/Controls passes its in-session controls, gain ratios, toggles, scrolling, and focus return. Its new-process check found a real persistence defect: the custom GameUserSettings section is not written to disk. A dedicated user-config fix is underway; Options is not marked complete yet.
- Creature Look and source elemental-melee rendered checks are continuing independently.
- The next source phase is active and remains separate from the staged built snapshot: temporary effect ownership and additional source spells; full-type item identification/common starter grants; and the source DRK42 missing-texture fallback with material-only refresh support.

## 2026-11-27 14:27 CST — verified checkpoint scope

- Creature Look passed its rendered original portrait/text, source identity, wall-occlusion and mouse-look-return checks. Inspected [creature Look](Saved/PlayableLoops-VerifiedRendered-CreatureLook-creature.png).
- Source elemental melee passed with an actual raw roll of 110 producing 69 damage after chain's electric bonus and one resisted element. A new process retained the scroll effect, observed expiry, and exercised the enchanted mace's ready/unready behavior.
- Found a second real interface issue: inherited Unreal debug keys execute in addition to classic bindings. F1 switched to wireframe and compiled an extra shader; F5/F9 and page keys also conflict. Removed those specific debug bindings in DefaultInput.ini. The rerun stays lit, with no view-mode change: [Controls](Saved/PlayableLoops-KeyProof-Options-controls.png). This is not attributed to the user's still-unreproduced movement hitch.
- Milestones 222–228 are ready as an intermediate checkpoint. Options in-session UI is verified, but disk persistence remains explicitly open until its dedicated-file fix passes the next new-process test. Other pending source changes are excluded from this staged checkpoint.

## 2026-11-27 14:35 CST — third batch integration

- Pushed verified intermediate checkpoint `cebc5cbf` with the early encounters, wearable jewelry, source utility spells and classic forms (677 LFS objects, about 40 MB).
- All three subagents are assigned independent work: strict owner-state validation and remaining spell audit; identification and real Options disk persistence/retry; source missing-picture fallback and an all-map preservation script.
- Started the combined Editor build for owner-aware temporary effects, 36 additional source spell definitions (81 total pending verification), original identified/unidentified descriptions, Identify scrolls/spells, common new-character grants, and DRK42 surface fallback.
- Added a normal-input item/owner integration review that saves, travels L30 to L301, restarts, observes independent natural expiry and saves an explicit empty registry. These new checks are pending, not completed claims.

## 2026-11-27 14:39 CST — source dependencies and integration checks

- Original Store code identifies an item only after a successful purchase. Added that behavior and actual purchase/refusal/preview regression coverage; merchant previews alone remain unknown.
- Audited the remaining 27 spell records: movement 9, Magic Map 8, night vision 5, creation 3, life protection 2. Creation requires a genuinely retained mouse hand; Death Ward requires an alive state independent of zero HP. These remain open.
- The all-map fallback verification now uses a narrow read-only side-texture getter and public component names instead of private reflection, avoiding the access issue previously encountered during encounter imports.
- First integration compile found an Unreal Actor field-shadowing error in an effect-owner parameter. Renamed it; a corrective build is required before any runtime verification. Added real-player normal-rune casting coverage beyond static spell metadata checks.

### Additional source parity findings

- Flight suppression still uses one legacy flag across equipped amulets. Earthbind on amulet A, equipping B, then removing B can incorrectly reactivate A; source suppression belongs to each equipment owner. Source Dispel also reruns equipped READY effects, which should reactivate Earthbound flying equipment. Record both for the next equipment-owner pass; the temporary registry does not close these differences.
- Source Feather Fall's main vertical integration implies a cap near 256.35 map units/second, whereas native currently uses about 16.02. The next movement pass must compare the discrete source integration before claiming exact trajectories.
- Source creature treasure audit distinguishes ordinary defeat from stealing. Mighty Hunter has no ordinary defeat treasure case; Orange Wizard journal loot requires page AccData 407 and GET-trigger handling rather than an ordinary carried scroll.


## 2026-11-27 14:43 CST — parallel implementation without build interference

- Created isolated source copies under Saved/AgentWork; active subagents are implementing retained mouse-hand transfers/persistence, six movement spells with jump rules, and remaining ordinary creature treasure.
- Main Plugins source remains frozen while the current Editor build and verification run. Agents will deliver reviewable patches; none of the next-phase copies are represented as tested or shipped.
- Audited normal earned L40 tactic: replace the unused third electric scroll with a seventh invisibility scroll (+50 copper), and use it before the first flight crossing. This needs a real replay from the legitimate Town provisioning save; no extra item grant or encounter suppression is authorized as evidence.



## 2026-11-27 14:49 CST — 45 regressions pass

- Editor build succeeds and all 45 WAD regressions pass in Saved/Logs/PlayableLoops-OwnersIdentificationFallback-FinalAutomation.log. This includes all 33 new timed-status definitions cast normally, all 3 Identify spell scopes, strict owner codec/migration tests, actual starter creation/purchase identification, and real-file Options failed-write retry.
- Integration caught missing ring 417/418 catalog entries, an engine-outer error in an isolated GameInstance fixture, and absent source feedback after actual Identify rune casts. Corrected the catalog, fixtures and runtime feedback, then reran the full suite.
- Refreshed classic HUD/item descriptions for 366 source types (catalog count to be checked against import log). The all 30map material-only fallback validation is running next; owner/identification and Options process-restart reviews remain pending.


## 2026-11-27 14:54 CST — restart and all-map milestone verified

- All three owner/identification processes pass: normal identification/potion use and same-owner refresh; L30-to-L301 travel/save; separate owner restoration and independent natural expiry; another process confirms the explicitly empty registry and retained known/unknown item types. Profile: Saved/ItemOwnerReview-20261127-145152/Owners.
- Both rendered Options processes pass, including real disk reload from the dedicated per-user file. Inspected original Controls layout; user gains/toggles persist and F1 stays in the normal lit view. The existing magenta sky/mottled terrain remains a separate presentation audit.
- Material-only fallback refresh passes all 30 maps:169 missing-name surface bindings,67,629 preserved component states,11,325 unchanged mesh asset hashes. The first Python pass found a non-reflected overlap getter; the corrected reflected property pass completed. No geometry was rebuilt.
- Rendered native L30 door 147 opens in 1.5 sec, clears the capsule, reverses above the obstruction and recloses after its 3.5 sec hold. Inspected opening/open captures: original DRK42 brick fallback covers the raised wall bands correctly.
- Updated PLAN milestones229–233 and the remaining source gaps. Parallel MouseHand, Movement and Treasure patches are ready in Saved/AgentWork, still unintegrated/unverified. The separate L40 earned-tactic patch preserves every route action index and has not been run.


## 2026-11-27 14:58 CST — verified checkpoint pushed; next integration started

- Committed and pushed 9180c850, including 221 files and 188 LFS objects (about 82 MB). Source-owner/identification/Options/fallback changes and their saved content are online.
- Integrated the reviewed isolated mouse-hand, six-movement-spell and ordinary-treasure patches. Added explicit jump amulet 612 import. The next Editor build is running with two compiler workers after confirming about 25 GB physical/18 GB virtual memory available. New features are pending build/runtime verification.
- Dedicated retained-hand rendered/travel/restart reviews and normal-input fixture updates are being finished separately. Creation spells are being implemented in another isolated copy against the now-combined runtime.
- Palette audit corrected a visual assumption: L30 intentionally selects the purple 2BACK01 backdrop; FART3/GRASS2 are authored mottled art. Confirmed remaining differences are GAME.PAL versus standard VIEW00.PAL for first 224 view colors, and missing source minification/mips. Preserve the authored art; no guessed blue sky or new textures.



## 2026-11-27 15:04 CST — next core build and regressions

- Retained-hand/movement/treasure Editor build succeeds in 166 seconds with two workers; memory remained available. Imported source rules/art for 373 types.
-54/55 regressions pass, including full-page retained-hand placement, held restore/exclusivity, all 6 movement rune casts, real jump/apex/landing and swept thin-wall Blink, exhaustive treasure tables and actualcollection. OnlyOrdinaryTreasureLives fails: its EasternArcher fixture used normal damage against that family's source normal-damage resistance. Correcting the fixture to prove resistance before legitimate elemental defeat; gameplay remains unchanged.
- Integrated the separate normal-input fixture/rendered hand review and earnedL40tactic patches. Three creation spells are now integrated pending the next build, with source paid occupied-hand refusal and focused casting/use/checkpoint tests.
- Tightened new saved held-slot parsing so malformed or overflowing numeric tokens cannot alias slot 0; regression coverage added. Source spell catalog is 90/108 in pending code, not yet a verified completion claim.



## 2026-11-27 15:16 CST — 57 regressions and rendered hand state verified

- All 57 WAD tests pass in Saved/Logs/PlayableLoops-HandMovementCreationTreasure-Automation.log;375 source itemrules saved. Both rendered RetainedHand processes pass actual Ready/Equipment swaps, unknown-item rightmouse examination, F1/Notes/banner retention, identification scope, L30-to-L301 travel, restart, normalbagstorage and one equippedshieldowner withoutduplication.
- Inspected held-inventory and equipped-reloaded screenshots. The tiny 7x6heldring blendswithauthoredtrees, so independent pixelcomparison checked originalRING17.CPC+GAME.PAL atviewportcenter 360,210: all 24 opaque sourcepixels andall 96 scaledrenderedpixels match exactly. A repeatable QA script is being added.
- The earnedDestruction retry restored the legitimate Town 5 save but stopped before shopping: the seventhinvisibility replacement costs 50extra copper beyond its fixed budget. No campaigncompletionclaimed. Nextreview sellsone ofthree surplus earned fullcures 807 through the normalStore, retainingtwo, before buyingrequiredsupplies; no addedfunds oritems.
- Invulnerability/Orb 954 and sourcefallingdamage/Shock are separate isolated nextpatches; journalpickupmetadata/sharedfinishedpages are still being implemented in isolation. None is shipped yet.



## 2026-11-27 15:22 CST — earned shopping passes; new L32 encounter blocks replay

- Verified normal Store sales of two surplus earned 807 cures for 200 copper each, retainingone. Actual source-price mandatorysupplies cost 7850 copper; oldTown5purse7600could not fundthem. The sales fundnormal twoelectric/seveninvisibility/threeLavaWalking/manarecovery purchases without item/currencygrants.
- The actual carried Priest enters L32 with restored OrangeWizard/Gargoyle placements. At routepoint 17, CreatureThing177's 1000rawdamage missile defeats the player. Evidence: Saved/Logs/PlayableLoops-Destruction-RestoredEncounters-EarnedBudgetedSurplusSale.log. This precedesL71/L40; the earlier campaign replays lacked those L32 placements. Loop 5 remains open. Futuretactic needs real L32combat/cover or another earnedconcealment allocation; no disabledenemies/freehealth workaround.
- Core retained-hand/movement/creation/treasure milestone is verified separately by 57 tests andtwo renderedtravel/restartprocesses. Preparingits checkpoint now; pending invulnerability/fall/journalpatches remain excluded.


## 2026-11-27 15:37 CST — protection/fall verified; shared journal import completed

- Invulnerability/OrbDefense954 and physicallandingdamage/Shock buildpasses andall 65 WAD regressions pass (PlayableLoops-InvulnerabilityFall-Automation.log). Sourcecoverage 92/108 isverified inthatbinary; originaldamage/controlordering, orbactivationcostandDispel, realfalls andsourceShockgatepass.
- Mergedjournalmetadata buildpasses. Imported 259finishedoriginalNOTEddddbitmaps into sharedruntimecatalog andrefreshed 375itemrules. Expanded 68suitehas66passes: itsisolatedHUDRPC fixturefailedtoinitializeaHUD, andtheoldordinary-loot testexpectedplainquiversinthebagratherthancorrectsourceGETammo. Correctedbothfixtures; rerunpending.
- Metadataall 30refresh isprepared; addingpublicread-only Actorgettersforscriptverification ratherthanreadingprivateproperties. No geometryrebuildispartofthatrefresh.
- Separateisolatedworknowcovers sourceDeathWard/alive 0 HP semantics, originalMagicMap, andrealterrainfriction/StickyFeet. Sourceauditfinds nonnormalfrictionmarkers in 29of30 maps; onlyL34hasnone. Noneofthesenextpatchesisshippedyet.


## 2026-11-27 15:42 CST — Death Ward integration pending verification

- Integrated sourceDeathWard12 andseparate alive/defeatedstate. Strict exact/overkill health-hitmana rules, alive 0 HP afterexpiry, nativeversion 3 persistence andlegacydead migration areunderbuild; sourcecoverage 93/108 isnotyetclaimedverified.
- The corrected journal fixtures andread-onlymetadata APIsareincluded. A separate three-process Ward 0 HPsave/travel/expiry/revive reviewisbeing authored. Sourceactive-effect persistenceisadeliberate nativeextension; originalStatsSaveCharacter clears temporaryeffects.
- Previouslyverified 65testbinarycoversInvulnerability/Orb 954andShock/falling. Journalsharedcatalog 259 imported,66/68suitepassedbeforethetwofixturefixes. All 30metadatarefresh remains pendingpublicAPIbuild.


## 2026-11-27 15:50 CST - protection and journal verification

- All 72 WAD regressions pass, including source Death Ward, actual falling damage/Shock, Orb 954 and journal auxiliary data.
- All 30 saved maps now carry their exact source pickup auxiliary payloads. The refresh verified every bound pickup while preserving geometry, component state and non-map drops. A fresh-process idempotency check follows the rendered reviews.
- Five rendered process reviews are starting: active and expired living-zero Death Ward saves, defeat/revival, and normal journal 407 pickup/travel/restart.
- Agents remain active on Magic Map self-review, Night Vision source analysis and remaining authored creature placement coverage. Their isolated patches have not yet been shipped.


- All five rendered Ward/journal processes passed. Inspected the expired 0 HP alive HUD and restored original NOTE0407 bitmap. Evidence: Saved/Logs/PlayableLoops-WardZero-Rendered.log, WardZeroReload, WardExpiredZeroReload, JournalPickup and JournalPickupReload; profile Saved/WardJournalProcessProfile-20261127-155349.
- Night Vision audit confirms five remaining spells plus carrot 244/potion 823. Original shading lifts world shade indices while excluding sky; simple global exposure is unsuitable. Source owner start/stop behavior also differs from additive status power. Rendering work remains explicit in PLAN.


- Fresh-process all 30 reopen passed with zero changed payloads and identical map-file hashes: 1,942 authored pickup bindings and 81,588 component states verified. Protection/journal milestone source coverage is 93/108, with 72 passing WAD tests and five rendered process reviews. Preparing commit/push for PLAN238-240.

## 2026-11-27 15:59 CST - checkpoint pushed; terrain and treasure under build

- Pushed c78f655d to origin/main, including 259 original journal bitmaps and all 30 pickup metadata updates. LFS uploaded 405 objects/129 MB.
- Source terrain friction, Sticky Feet ring 432/two spells and Orange Wizard 373/407 treasure are integrated and under build. Their new tests and walking-route checks are pending.

## 2026-11-27 16:09 CST - terrain verification and completeness audit

- All 77 tests passed after the editor topology fix. Terrain refresh diagnostic then exposed only Python Transform wrapper addresses, not geometry changes; numeric transform snapshots now preserve the full invariant. All 30 terrain maps were saved; fresh-process reopen and actual walking-route checks are running.
- Independent 9,037-THINGS/475-types,443-script-body audit confirms all 1,942 inventory placements are bound. PLAN now lists concrete remaining creature, scenery, ambient/light/glass and script registrations. Existing native maps are not being mislabeled as fully populated scenes.
- Small Inn room costs 200 copper, so the carried Priest remainder 150 cannot buy it. L32 already heals to 3,200 before its fights. Further Destruction tactics must use real earned resources or combat/cover.

- Terrain saved/reopen checks passed all 30 maps (5,683 sectors); door 147 cycle passed. The older Slice stopped at action 7 Equip(type 200), not a walk: its default Priest is now correctly forbidden the dagger. Recording that legacy fixture incompatibility and running the independent actual walking/door/light route. Movement unit tests still pass; no collision/friction tolerance has been weakened.

## 2026-11-27 16:13 CST - terrain and Orange Wizard milestone verified

- All 77 WAD tests pass; source spell coverage 95/108. Source ground friction/Sticky Feet and Orange Wizard 373+407/104 loot are verified. All 30 terrain maps (5,683 sectors) reopen correctly without geometry/component/material changes.
- Actual L30 route walks from 1608,432 through door 147 to 2762.6,1515.9; lighting changes 84->160->84. Door cycle also passes. The older Slice stops at the class-forbidden Priest dagger equip, not movement; PLAN records fixture migration separately.
- PLAN now includes the all-map source completeness audit and concrete remaining map/type/script omissions. Preparing checkpoint 241-242, then original Magic Map, flight-owner and missing encounter integration.

## 2026-11-27 16:15 CST - map and flight integration; source inventory geometry

- Pushed a5aa4777 to origin/main (31 LFS objects/125 MB), covering verified terrain/Orange Wizard work and the concrete completeness backlog.
- Original 75x75 Magic Map, eight spells/ring 435, exploration/control persistence and individual 613 flight suppression are merged and under build. Map alpha/visibility sampling remain documented rendering approximations; no global player-light changes are used.
- Inventory audit confirms five 6x8 bags, source 17x14 spacing and variable bitmap footprints, unlike the current one-cell grouped pages. A pure layout/codec patch is frozen; normal-input/HUD/Town adapters are being implemented separately. Readied-stack refill remains an explicit followup.

## 2026-11-27 16:21 CST - integration checks and parallel packages

- Fixed MagicMap TMap key access, compile-time name shadowing and self-contained review includes; restoration now clears cached map lines so topology rebinds. Rebuild pending; map/flight runtime checks not yet claimed.
- EncounterCoverage.patch combines 19 missing L151 Barbarians and 5 L74 Skeleton Knights, preserving the existing L151Thing31/L34 identities; AcidTerrain and separate typed-lava fixes are frozen pending integration.
- Active agents now handle original inventory footprint adapters, neutral per-player Night Vision with sky/HUD exclusions, and missing authored ambient marker coverage. Night Vision is explicitly a native rendering approximation; strongest remaining owner policy replaces the source stop-reset interaction.

## 2026-11-27 16:26 CST - map/flight regression pass, rendered fixture correction

- All 86 WAD regressions pass, including all 8 original map spells, map ownership/visibility/raster checks and four flight-owner tests. Source coverage 103/108 is unit-verified, with rendered map verification still pending.
- Corrected the invisible-marker assertion to test actual output pixels, including a visible-object negative control; attributed invisible records are intentionally filtered at rasterization.
- First rendered map run passed initial ring placement, row controls, tier 4 cast and unREADY, then its helper toggled an already-open Equipment form incorrectly. Fixed the ordinary button sequence and rerunning the two process reviews. No gameplay permissions or map behavior were weakened.

## 2026-11-27 16:28 CST - original map and flight ownership verified

- All 86 WAD regressions pass;103/108 original spells verified. Both rendered MagicMap processes passed. Inspected tier 4 and actual opened-door frames; line 79 stayed unseen behind closed door 147, then ordinary E revealed it. Controls/owners/exploration survive L301 travel and process restart. Profile: Saved/MagicMapProcessProfile-20261127-162600.
- Individual Flying Amulet suppression, legacy migration, index remapping and source Dispel reREADY pass actual save/disk tests alongside Ward/Orb.
- PLAN243-244 are checked; full roadmap now explicitly distinguishes historical seven-quest archive proof from the current restored encounters. Preparing commit/push before encounter/hazard work.

## 2026-11-27 16:33 CST - next binary built; encounter/hazard content under verification

- Pushed 59377afc with verified original MagicMap and flight owners.
- EncounterCoverage, acid terrain, typed lava and the pure source bag-layout/codec model now compile. MSVC required splitting exported constexpr declarations; unrelated actor proofs now compare numeric transforms. Four-action build stayed bounded with~25 GB physical/~20 GB commit headroom and completed compilation in 118 seconds.
- Targeted L34/L74 Skeleton, L151 Barbarian and L75 acid refresh/reopen proofs are running before the expanded 100-test suite. Expected visible geometry remains unchanged; acid may change only its hidden bottom and bordering collision spans. Bag UI integration remains separate and unclaimed.

## 2026-11-27 16:36 CST -100 regressions and saved-content proofs pass

- All 100 WAD tests pass, including source 20 L151 Barbarians/35 Skeleton Knights acrossL34/L74, actual typed acid/lava behavior, save/revisit and four source bag-layout/order/codec groups.
- Targeted encounter imports and independent reopen preserve legacy actor identities and geometry. Acid first proof used a zero-padded floor-name assumption; corrected unique sector 166 lookup and restored only our modified L75 to committed baseline before rechecking the actual collision change. Both refresh and fresh reopen now pass with visible mesh/material/UV bytes preserved and 14 bordering colliders updated.
- Rechecking real L30 door/walking collision after shared collision-code extraction before checkpoint. NightVision and all 334 ambient markers are frozen candidates; inventory HUD/Town adapters continue separately.

## 2026-11-27 16:38 CST - encounter/hazard/model milestone complete

- All 100 tests pass. Targeted content refresh and independent reopen pass for L34/L74 Skeletons, all 20 L151 Barbarians and L75 acid. Existing identities/visible mesh bytes remain intact.
- Both real L30 regressions pass after collision refactoring: door 147 holds/recloses 3.5 seconds and player walks original spawn through it with 84->160->84 lighting.
- PLAN245-247 checked, explicitly separating the tested bag model from pending visible UI wiring. Preparing commit/push, then NightVision/ambient/inventory integration.

## 2026-11-27 16:49 CST - next integration under final linking

- fa1a4222 is pushed. Integrated original five-bag UI/player/Town grids, neutral private-camera Night Vision and all 334 source ambient markers. Candidate source catalog now contains all 108 definitions, but final five shader/use proofs are not yet claimed.
- Resolved missing MaterialDomain include, test fixture Cast name shadowing and extreme-coordinate bag codec overflow. Added the RHI dependency required for material feature-level inspection; final link is running.
- Pending validation: saved PP material/rules import, expanded 111-test suite, real GPU swatch/two-view/HUD comparisons, rendered inventory/Bank/Store/restart, all 30 ambient import/reopen and explicitly muted live audio transport. Modern bag save corruption hardening and its rendered fixture are being finalized separately.
- Agents also have frozen L41 script missile restoration/migration, and near-complete original scenery coverage 3377 placements across 99 types;5 translucent ELMARK placements remain explicit. L30 outside-polygon TreeThing17 was resolved using original BLOCKMAP to sector 120, without moving its authored XY.

## 2026-11-27 17:02 CST - save/cold-resource defects caught before shipping

- First 111 suite passed 108: two bag tests exposed real footprint changes from asynchronous texture placeholders; now uses saved original icon dimensions everywhere. Modern bag save preflight/atomicity and full-catalog source-size regression are compiled;114-suite rerun starts now. Night CPU reference assertions used Equals(...,0), whose strict tolerance check rejects even exact equality; corrected to exact equality without changing shader math.
- Night GPU proof failed: even bright diagnostic cards were black; source shader-permutation readiness/fallback is the current hypothesis. Added diagnostic/readiness candidate retains all image thresholds; no visual success claimed.
- Ambient import verified all 334 in memory, but independent reopen caught L72 disk data still old. Source log proves one temporary-package-hash write failed;29 maps persisted, L72 did not. Strengthening explicit save-success proof and retrying that map before full readonly reopen. This is not being counted as complete from memory-only checks.

## 2026-11-27 17:13 CST -114 tests, inventory process reviews and persisted ambience

- All 114 regressions pass. InventoryGrid andInventoryGridReload both pass actual normal clicks, manual 2+1 potion stacks,64x64 source footprint, five pages, Equipment/F1/Notes retention, L30->L301 travel and separate-process exact positions/order restoration. Profile Saved/InventoryGridProcessProfile-20261127-170819; PNGs saved. Original type 712 bitmap is mostly padded; separate source-frame selection audit is ongoing, not presumed from pixels alone.
- Explicit public-save L72 repair passed. Independent fresh full 30 reopen now verifies 334 original ambient bindings,203additional,zero missing samples, unchanged geometry/meshbytes. Full persisted result is Saved/ReviewArtifacts/AmbientAudioReopen.json. Muted live-device playback still needs its separate check.
- Night shader resources are confirmed incomplete, explaining fallback captures; ordered DDC cache completion then shader job submission/finish is now under build, preserving all completeness and GPU thresholds. No NightVision visual success yet.

## 2026-11-27 17:20 CST - inventory/Town and live ambient checks verified

- Both rendered TownServices processes passed: original Bank deposits/withdrawals, Store affordability/buy/sell, footprint grids, page/equipment/close controls, purse/bank/item persistence. Screenshots reviewed. Profile Saved/InventoryTownProcessProfile-20261127-171758; earlier two inventory processes also passed. PLAN248 records this verified goal.
- Separate audio-enabled AmbientMutedPlayback passed on the actual XAudio 2 device, with fixture master gain 0 throughout. This exercised real procedural loop play, radius stop/restart and EndPlay release, not the no-device skip. Together with fresh all 30 persisted census, PLAN249 is verified. Exact original panning/mixer behavior remains open.
- The Night shader diagnostic was too strict for UE5.6's default on-demand shader job cache: engine source intentionally leaves legacy compilation-finalized false for complete ordinary maps. Replacing that diagnostic with actual rendering-thread fallback identity proof; all image thresholds remain unchanged. GPU success is still not claimed.
- Three agents are active on shader/runtime readiness, source world palette/mip provenance, and the 11-variant shield initial-frame fix. Frozen scenery/L41/packed-Druid packages await integration after this checkpoint.

## 2026-11-27 17:28 CST - Night Vision GPU proof passed

- Saved RHI import now proves the actual rendering resource is complete with no fallback. UE5.6 on-demand job-cache mode deliberately leaves the legacy finalized-valid flag false; no engine completion flag was changed.
- Controlled normal rune cast + two-view GPU review passes: dark grey 69.757->116.337, bright 242.588->243.588, neutral sky 109.132 unchanged, original sky 159.198 unchanged, independent viewerB max channel difference 0, and 45180 static original HUD pixels unchanged.
- Fixture corrections retained every threshold: raised sub-code-value test greys into a measurable range; scoped/restored r.Test.FreezeTemporalSequences to compare identical sampling; copied the actual player camera aspect constraints instead of ACameraActor's default letterbox. No gameplay shader/exposure was altered for those fixture repairs.
- Native vision is neutral SDR shadow gain with constant sky classification and private per-camera power, not exact indexed palette shading. Runtime cold-parent pending guard is the last change before the verified checkpoint commit.

## 2026-11-27 17:32 CST - verified checkpoint 250 ready for Git

- Night cold/pending guard compiles. All 115 WAD tests pass (final stdout has the complete last test; the abslog omitted its final flush). Separate real-RHI PendingLifecycle passes cold proof, genuine PostEditChange invalidation and fresh renderer proof. Final normal-cast GPU review passes again with the guard active and all 45180 static HUD pixels unchanged.
- PLAN248�250 now records original bag/Town grids, all 334 persisted campaign ambient markers and private-camera Night Vision. Native behavior covers all 108 source spell definitions; exact original indexed shading, original feedback and full current campaign remain open.
- Committing source, required shared effects/catalog and all 30 map assets; user Editor settings and unrelated local review files are excluded. Next source packages are ordinary scenery, L41 missiles, packed Druid variants and source-art corrections.

## 2026-11-27 17:34 CST - checkpoint pushed; ordinary scenery integration

- Pushed 1212f6fb to origin/main, including 33 LFS objects/127 MB. All verified inventory, ambience and Night Vision source/content are on GitHub; unrelated local Editor settings remain uncommitted.
- Integrated the frozen ordinary-scenery package and started compilation. Expected supported source census is 3377 placements/99 exact types, with five translucent ELMARK placements explicit. Actual saved omissions are measured by the editor script rather than assumed from the earlier 1537 registration gap.
- Strengthened the new scenery proof with a positive public save result on every refresh pass, using the lesson from the caught ambient L72 failure. Import, fresh reopening and runtime collision/mounting checks are pending.

## 2026-11-27 17:45 CST - ordinary scenery verified across all 30 maps

- Source/saved census:3377 supported placements/99 exact types;1532 actual missing actors restored. Five ELMARK834 placements remain explicit (L151x3,L152x2). Existing identities, edits/material overrides, pickup links, components/geometry and pre-existing sprite asset bytes survive two refresh passes and independent read-only reopening.
- L73's first native map-save temp hash failed; immediate positive public save and second native/public saves recovered it. Fresh all 30 reopening independently passed. Initial strict command wrapper correctly stopped on the logged error; the final persisted proof is the separate clean reopen log, not that initial process.
- All 119 WAD regressions pass; actual L30 door 147 cycle/walking/light regression passes with new obstacles. L151 day/dusk PNGs reviewed at Saved/PlayableLoops-OrdinaryScenery-L151-{day,dusk}.png. Existing fixed unlit sprite shading and source palette/minification remain explicit presentation gaps.
- Multiplayer note: existing CPU billboards still face the first view. Future multiplayer needs per-view orientation/directional frames without moving shared collision/actor transforms. Private Night Vision already has a separate two-view proof.
- PLAN251 complete; committing/pushing matching source, scripts and required map/art assets before L41/packed-variant integration.

## 2026-11-27 17:49 CST - scenery pushed; L41 and packed Druids compiling

- Pushed 1fbf32bc to origin/main,904 files including 892 LFS objects/137 MB. Source geometry remains unchanged; all 3377 supported ordinary placements are persisted and reproducibly verified.
- Integrated frozen L41 missed Dispel/Slow/ManaDrain/Pull trap commands, typed script impacts and source-byte-offset wait migration. Registered its bounded console refresh.
- Integrated 13 Mithril poison Druids 33787 plus Jugurtha 46075, exact source profiles/treasure/variant art and retained Thing/boss identities. Registered its bounded refresh. Compile, catalog/art import, targeted preservation/fresh reopen and expanded 127 tests are pending.
- Source-family audit also records remaining shared NPC muzzle/3D-normalized flight approximation, distinct from source-exact L41 opcode 54 launch math. Next 66 packed actors are in isolated work with shared source-art recipes; sprite shading/sector feedback remain staged separately.

## 2026-11-27 17:58 CST - L41 and packed Druids verified

- Targeted L41/L31/L22 import and independent fresh reopening pass, retaining prior actor/tag/component/geometry/script/override state. L41 has seven restored control trap shots; L31 has five packed 33787 Druids, L22 eight plus Jugurtha 46075.
- All 127 WAD regressions pass. New source tests verify four Druid CPC/variant stances pixel-for-pixel, full profiles/treasure/drop/reuse/checkpoints, source script velocity, legacy waits and real typed impacts. Headless tests now inspect saved editor texture samples/source bytes rather than inactive SM5 shader-cache usage. The isolated movement component required activation; Pull now queues exact 236.25 source impulse and accelerates toward the blast origin.
- Fixed test-module private API/include and int64 dimension issues without widening production APIs. UI/item rules remain 375 types/55 usable consumables. Dangerous 825/826/827 USE effects and 907 READY electricity remain explicitly queued, not silently considered working because their art imports.
- PLAN252�253 complete. Committing/pushing this source and required three-map/art checkpoint before the source-frame/provenance work.

## 2026-11-27 18:03 CST - source frame/provenance foundation compiling cleanly

- Pushed 3c2aabd9 (57 files,39 LFS objects/15 MB). L41 and packed Druid checkpoints are on origin/main.
- Integrated pure world-art palette/mip/provenance foundation, strict all-stance item frame parser and bounded 11-variant shield migration. Editor build succeeds; all 30 migration/audit and expanded 137-test suite are running.
- Parser census:542 mapped object types,70 multi-stance;56 resource entries differ under corrected first-frame offsets, but inventory impacts exactly 11 variants of base 712. Both oldPLH02 and correctPLH01 have intentional 64x64padding. SourceMAPs contain zero authored affected shields; actual saved bindings are audited rather than assumed.
- Shared world-palette/mip and exact creature-art manifests are frozen for the next integration. No world colors or mip sampling have been changed in this foundation checkpoint. Agent work continues on remaining 66 packed actors, disabled source-light metadata/kernel and dangerous item effects.

## 2026-11-27 18:09 CST - source art foundation and shield migration verified

- All 137 WAD regressions pass after correcting a test assumption that every shield variant had armor 10; the test now independently reads each exact original DES descriptor and preserves its own 10..80 value. No gameplay armor rule changed.
- All 30 shield migration and independent readonly reopening pass: one currently catalog-bound icon and one world-material ref migrated, zero saved actor bindings, zero custom overrides encountered, oldPLH02 asset bytes retained. Eleven source variant IDs are eligible, not eleven existing native catalog entries.
- Strict full-stance parser/source census, five exact palette/mip/provenance test groups, original CPC pixel/source-tag/override checks and real pickup/scenery rebind tests all pass. World palette/material mip behavior remains unchanged at this checkpoint.
- PLAN254�255 complete. Committing source, shared catalog and the two new originalPLH01 assets before the world-only art migration batch.

## 2026-11-27 18:13 CST - world-art integration and corrected source inventory audit

- WorldArtProvenance/Assets/sharedCreatureCore/exactManifest/ShieldWorldCompat/DruidPaletteTests are integrated; build succeeds after adding the required FAssetData definition include. Expanded 144 WAD tests and strict L30 pilot refresh are running before all 30.
- Exact manifest is shared with actual producers, not guessed RGB/name matching. Source recipes retain full types, frames, variants and mirror context. Palette/mip source arithmetic is exact; GPU derivative LOD and RGBA shade response remain native approximations. Approved UI Game pixels/file bytes are protected.
- Corrected a mistaken backlog assumption: original Ready does NOT auto-refill. Taking splits one object; Ready USE destroys that record without a next-item search. Real remaining source feature is left+right mouse bag quick-use in LOOK mode. PLAN wording corrected; no invented refill will be added.
- Original Journal physical transfer requires held 373 AccData and strict source coordinates. Source character serialization actually loses AccData; native per-object preservation would be an explicit correction. Agent is preparing a pure sidecar/codec foundation separately before runtime changes.

## 2026-11-27 18:36 CST - world migration source coverage and active workers

- Expanded 144 WAD regressions pass; strict L30 migration and muted rendered door/walk reviews pass with original VIEW world colors and authored mips. Shader input constructor defaults were corrected before asset rollout. Approved interface GAME pixels remain protected.
- Readonly all 30 preflight exposed four old inventory-decoration families outside the ordinary scenery catalog. Actual shared 39-row producer tables now resolve exact BGVASE/JAW/SKULL/STONE frames, with tests against OBJS.FL; no guessed filenames.
- L72 prototype T/M_PlasmaBolt has no material referencers. Preserve this explicitly audited unused legacy pair without inventing source provenance; strict live coverage must still refuse it if any saved reference appears.
- Workers remain assigned to carried-object runtime persistence, ELMARK translucency, and source sprite-shading audit. Packed 66 encounters, dangerous item effects, cloud 37, source-light metadata/feedback and carried-state codec are frozen separately awaiting integration/runtime proof; none are marked completed yet.

## 2026-11-27 18:43 CST - original world-art checkpoint verified

- Strict all 30 refresh and independent readonly reopening pass with zero unresolved live identities/custom overrides. Correct world palette and original mip chains are saved; geometry, actor/component/material-slot paths, mesh bytes and approved interface file bytes remain unchanged. The unused L72 prototype pair has zero material referencers and SHA256 equal to its HEAD LFS contents; its unknown source is reported, never guessed.
- All 144 WAD tests pass after the final legacy scenery fixes. L30 door/walk reviews passed earlier; fresh real-RHI L151 day/dusk captures show original art/mips without missing materials or geometry. Compared with the earlier captures, distant authored mip patterns now change as expected; original near-field mottling remains.
- Repeated controlled Night Vision GPU proof passes: dark 69.905?116.156, bright 242.588?243.588, independent viewer max 0, sky unchanged and 45,180 original static HUD pixels unchanged. No shader compile errors.
- PLAN256 complete;257�265 list the already bounded next integration checkpoints. Committing/pushing required world material/texture assets and source now. Source sprite lighting audit confirms true PALINDEX hue remapping, so candidate indexed shaders will use original lookup data rather than claim parity from an RGB gain.

## 2026-11-27 18:49 CST - world checkpoint pushed; packed 66 import starting

- Pushed 6dee7a62 to origin/main:4,482 files,4,459 LFS objects/41 MB. All required generated world textures/materials are checked in. User DefaultEditor.ini and unrelated review/launcher files remain untouched.
- Git commit succeeded, but automatic maintenance found an invalid loose refs/heads/main (1) file. Preserved its exact 41 bytes in Saved/AgentWork/RepositoryRecovery/invalid-space-ref-main-20261127.txt and removed it from the ref namespace by a checked single-file move. Canonical main/HEAD stayed 6dee7a62; for-each-ref now reads cleanly. No valid branch or commit was removed.
- Packed 66 integration builds successfully. Root preserved independently added shield/source-missile code in reviewed additive merge conflicts, registered the bounded refresh hook, added explicit positive public map saves, and corrected the isolated Pull fixture to activate movement and consume its actual queued impulse. Production force arithmetic is unchanged.
- Exact COLORT masking audit found a future renderer edge: colorize before zero-mask, preserving CPC coverage separately. No present imported Obsidian Hydra frame uses the affected indices; candidate indexed renderer will handle this explicitly rather than changing canonical art during this checkpoint.

## 2026-11-27 18:53 CST - packed refresh preservation caught a generator side effect

- First packed import verified L153/L231, then correctly refused L75: the shared creature importer still ran its separate flying-potion generator pass during a targeted refresh and rewrote its two named assets. No failed checkpoint was committed.
- Added targeted early return before that generator pass; restored only this attempt's L75 map and potion M/T files from the verified HEAD checkpoint. Existing packed-family outputs remain available for safe reuse. Added explicit generator binding/settings export to readonly script diagnostics so pool pointer duplication/rebinding is compared, beyond checkpoint counters.
- Python cannot access the private non-Blueprint generator struct map directly; the attempted preflight stopped before mutations. The native readonly diagnostic now supplies that data without exposing writable properties. Rebuilding this bounded diagnostic before the clean seven-map import/reopen.


## 2026-11-27 18:57 CST - packed 66 verified for checkpoint

- All 150 WAD regressions pass. Corrected stale no-treasure exclusions for newly restored families; maximum plate piercing is source 68% of INT_MAX, not saturation to INT_MAX. Headless art verification now reads saved material samples instead of inactive SM5 caches, with explicit missing-sample errors. No combat arithmetic was weakened for these fixture corrections.
- All 66 saved actors across seven maps pass source counts, exact variants/provenance, typed missiles, treasure and dipper checkpoints. Clean import/reopen verifies old art/geometry/script/checkpoint and actual generator bindings/settings; L75 potion assets equal HEAD again and the targeted path now skips all generator passes.
- Preserved another invalid duplicate remote-ref file in RepositoryRecovery. git fsck --connectivity-only --no-dangling now passes; canonical main and origin/main matched before this new commit.
- PLAN257 complete; committing/pushing required seven-map/art/source assets. Next are typed dangerous items and per-object carried data, with their separate journal/quick-use worker packages.


## 2026-11-27 19:02 CST - unity-safe packed test helpers

- A later header rebuild rejoined committed PackedEncounterFamilyTests into Unreal unity and exposed generic anonymous helper collisions with earlier tests. Renamed this file's helpers uniquely; test behavior and production gameplay are unchanged.
- Explicit -DisableAdaptiveUnity build succeeds, proving the fix without dirty-file exclusions. Pushing this small standalone build fix before the harmful-item/runtime-metadata checkpoints.
- DangerousItems and pure carried-data codec are integrated but still uncommitted/unverified at this point. Corrected private test class references, unsupported FString.Init fixture call and explicit parser output initialization; refreshed catalog and 157-test run are in progress.


## 2026-11-27 19:03 CST - harmful items and carried codec verified

- All 157 WAD regressions pass and full non-adaptive unity build succeeds. Refreshed catalog retains 375 types,70 melee/80 armor and now 58 consumables: the three harmful potions have real USE effects.
- Source 825 poison 1000,826 fire 1000,827 normal 1000 and 907 READY electricity 200 preserve trigger, typed defenses, identification, ordinary actions and ownership. Used harmful potions detach before immediate defeat drops; tests cover no duplicate drops, invulnerability, Death Ward, Dispel reREADY and actual firing. Native checkpoint restoration does not re-charge READY; that deliberate difference from original character-load reREADY remains explicit.
- Pure carried-data codec passes three additional groups for ordered full-type witnesses, recorded uint16 payloads, strict modern malformed refusal, missing-only legacy migration, atomicity and bounds. Runtime append/remove/drop/travel/save wiring is not yet installed, so PLAN259 remains open.
- PLAN258 complete; committing/pushing source, required catalog and pure codec foundation before runtime ownership integration.


## 2026-11-27 19:13 CST - carried runtime and genuine legacy migration verified

- All 162 WAD tests and full unity build pass. Runtime sidecar follows central append/remove, held/Ready/worn remaps, class starters, Town money/items, exact physical world GET/drop/death and version 4 disk/travel saves. Corrupted modern ownership refuses atomically; failed saves preserve earlier records. Original source type-only visual stacks stay intact; per-object auxiliary preservation intentionally improves original character saves.
- Real old Town 0 save exposed Unreal default-delta serialization: it contained no Version tag. Bumping the CDO default to 4 misread it as modern. Fixed stable read default 1 plus explicit production writer CurrentVersion4; strengthened Persistence to assert an actually absent serialized tag and load it through the production reader. Modern stripped-field rejection remains tested.
- Both muted rendered TownServices and TownServicesReload pass after this fix: classic grid/buttons/hand/arrows/equipment, deposits/withdrawals, buying/selling, wallet, potion and bank balance survive a separate process. Profile Saved/CarriedTownProcessProfile-20261127-191207. Earlier failed real review was not counted as proof.
- Initial compiler writes to two intermediate objects were denied; unchanged retry succeeded. No source access-policy bypass was needed. Namespaced Dangerous/Carried test fixtures also preserve full-unity safety.
- PLAN259 complete. Committing/pushing source/save compatibility before disabled source-light metadata, candidate lighting reviews and remaining source effects.


## 2026-11-27 19:20 CST - disabled lighting metadata tests pass; all-map persistence starting

- Integrated source-light metadata/kernel and renamed four groups into the WAD suite. All 166 regressions pass with full unity build. Census remains 655 owners (200 signed 924 markers/455 props),78 rawglow directives/151 effective animations,3 valid selfedges and 175 unaddressable two-sided lines excluded as original undefined memory access. No runtime model activation yet.
- Fixed test-only malformed UTF8 BOM text, UE5.6 TArray-versus-array-view Slice call, and invalid fixture self-aliasing Add that asserted before the validator ran. Source arithmetic/census/legacy-output checks passed before that fixture correction; final complete suite now passes.
- Metadata refresh snapshot includes BOTH CustomPrimitiveData defaults and actual transient CustomPrimitiveDataInternal, using exact C++ reflected names for non-generated Python aliases. Per-map two refreshes now require explicit positive public saves; a separate process must verify disk/source/current-center equality and unchanged actors/components/materials/brightness/CPD/asset bytes on all 30. Starting that proof now; PLAN260 remains open until it completes.


## 2026-11-27 19:31 CST - live renderer preservation inspection and continuing map proof

- Python can resolve CustomPrimitiveDataInternal by native name, but Unreal protects that runtime field from editor-property reads. The earlier preflight therefore stopped before changes. Added readonly NativeWadArtEditor.DescribePrimitiveData using public native default/live getters; existing legacy-mode test proves runtime 0.125 differs from empty defaults and survives metadata installation. Build/all 166 tests pass.
- Actual all-map write pass is progressing with no missing bound prop owners or changed rendering inputs; fresh-process readback remains mandatory. No campaign map has enabled feedback.
- Finished workers have queued SourceSpriteLighting (3 tests/candidate-only exact indexed LUT/mask prototype), PushEffects40 (5 tests/source blocked-motion event), Journal and bag quick-use core/real-pointer fixtures. They are not integrated or counted complete. Workers now audit earned Destruction cover/budget, source whole-item acid loss and reachable generic-effect COLOR_FLASH.
- Corrected PLAN shorthand for opcode 18: one authored stored S44 activity 2 body exists, but is unreachable per the existing import audit. Generic opcode 52 has 18 authored effect calls; only S41 activity 211 invokes effect COLOR_FLASH52, +50/+50/+50.


## 2026-11-27 19:35 CST - all 30 disabled source-light metadata verified

- Strict write pass and separate-process reopening both pass all 30 maps. Exact independent source/current-center metadata matches 655 owners (200 markers/455 props),78 raw glow/151 effective animations,3 source selfedges and 175 explicitly excluded invalid flagged references. No bound prop owners are missing.
- All 166 tests/full unity pass. Two refreshes and public positive saves per map retain actor/component transforms/tags/geometry/collision/materials, source file/asset hashes, brightness/ordinary light components, default/live CPD and legacy rendering mode. No new point lights or runtime feedback activation.
- Readonly native primitive-data inspector closes the Python protected-field verification gap without exposing writable properties. PLAN260 complete; committing/pushing 30 maps plus metadata/kernel/source QA before candidate-only runtime feedback.


## 2026-11-27 19:42 CST - source-feedback candidate integration in verification

- Pushed 3a67a65a (45 files,30 LFS maps/134 MB). All 30 metadata/source/current-center/output checks and independent reopening are complete; canonical maps remain legacy mode.
- Integrated candidate-only B runtime: fixed 70 Hz feedback, retained 16-step frame debt, prepared kernel/cooked lookup cache, owner movement/destruction and strict source-hash/phase/remainder checkpoint state. Added readonly cooked-byte getter for editor proof; candidate script uses the live-CPD inspector rather than protected Python fields. Existing canonical maps are not opted in.
- Fixed C++ local Owner shadowing AActor.Owner and explicit UPackage include in review code. Build 169-regression pipeline is running before L30/L64/L151 candidate creation/reopen and real GPU/restart timing proof. PLAN261 remains open.
- Additional frozen work remains unintegrated: source SpriteLighting candidate, clouds 37, ELMARK5, push 40, base 4080 armor 44, Journal/QuickUse, ColorFlash and acid whole-item loss. Current workers audit mouse-hand throws and a possible source projectile velocity /8 conversion gap; no gameplay change or confirmed velocity-parity claim yet.


## 2026-11-27 19:59 CST - candidate lighting GPU and restart checkpoint verified

- All 169 WAD/full unity pass. Three saved L30/L64/L151 B-only copies pass independent reopening with exact metadata/owner refs/cooked bytes and source/copy geometry/default-data checks. Every canonical map remains legacy and byte-identical.
- Real editor duplication exposed two initialization requirements: populate transient world Levels/owning-world state, then rebuild ComponentToWorld caches before sampling copied owner XY. Failed diagnostic copies are preserved in FeedbackCandidateRecovery. The corrected three copies match the independently reconstructed metadata; original worlds were never initialized/modified by the copier.
- Six muted real-RHI first/reload reviews pass, including actual accepted checkpoint state digests, continued phases/ticks, visible source-vs-legacy floor differences above 3x repeated-control noise and normal player disk saves. Static surfaces/torches checked visually; L64 negative owners produce strong dark-floor contrast.
- Lighting routine means/p95 ms: L30 first 0.197/0.506,reload 0.111/0.174; L64 first 1.069/2.185,reload 0.289/0.490; L151 first 0.013/0.022,reload 0.015/0.021. Changed pixel counts 246213..261062. These are controlled routine timings, not whole-frame/GPU/performance certification. Native RGB surface shading remains approximate; canonical sprites are unchanged.
- PLAN261 complete,267 records eventual campaign promotion/replay. Committing/pushing runtime/source and three required candidate maps before remaining source effects/UI/gameplay packages.


## 2026-11-27 20:01 CST - stopped for user review after PLAN261

- User requested finishing this pass and stopping. The pass is complete: source checkpoint 27b168fe is pushed to origin/main; all 169 WAD/full unity checks, three candidate create/new-process reopen proofs, and six actual GPU/save/restart reviews pass. Canonical campaign lighting remains legacy; review copies are Content/Maps/SourceLightingCandidates/L30_SourceB,L64_SourceB,L151_SourceB.
- All three workers stopped. No cloud/hazard/UI/physics followup was integrated after this checkpoint. Frozen pending packages/dependencies/hashes are recorded in Saved/AgentWork/PENDING_INTEGRATION.md; original static validation is not a runtime pass.
- MovingThrowRuntime is explicitly unimplemented. Its unverified metadata prerequisite is saved as MovingThrowRuntime-WIP.patch with WIP_NOTES.md and CHANGED_FILES.json. Pure MovingThrowCore remains separately frozen/unbuilt. NPC muzzle is audit-only at Saved/AgentWork/NpcProjectileMuzzle/WIP.md; no feature patch was created.
- EarnedDestructionConcealment and StraightProjectileClock remain frozen/unintegrated. Source raw movement divides by 8, while original ServerUpdate sync/carry cadence differs from the native fixed 70 movement convention; do not repeat the earlier unqualified exact-wallclock velocity claim. Current L32 OrangeWizard uses the still-approximate homing path.


## 2026-11-27 21:15 CST - review launch crash diagnosed and routed around

- The only captured crash report from the review launch is for process 82924 and is an Unreal assertion in ShaderCompilerThreadRunnable: it could not create a transfer file under `C:/Users/lysle/UnrealShaderWorkingDir`. That path is denied in this workspace sandbox; this report predates the successful WadTown session and does not identify a gameplay-code crash.
- Relaunched with `-ShaderWorkingDir=F:/lshields/UnrealAA/UnrealAA/Saved/ShaderWorkingDir`. The log confirms `/Game/Maps/WadTown` loaded and the current `UnrealEditor` process remains responsive; the successful run has no shader-transfer assertion.
- UE's normal Zen install copy also targets a protected profile directory. Started the bundled Zen server with Asio HTTP on port 8558 and project-local data under `Saved/ZenReviewCacheAsio`, then connected using `-NoZenAutoLaunch=127.0.0.1:8558`. No source/content changes were made.
- A background Turnkey SDK check failed separately when AutomationTool tried writing under the protected profile's `Programs/AutomationTool/Saved/Logs`; it is nonfatal to the already-running game. If a crash occurs during gameplay after this successful launch, capture a new crash report and correlate it with the in-game action.

## 2026-11-27 21:37:25 -06:00 - background launch helper cleanup

- The zenserver.exe --help terminal command had completed; I also stopped its leftover idle zenserver process (PID114804), which owned no network port.
- The PowerShell launcher command had returned. Its child Zen server (PID65664) is still listening on 127.0.0.1:8558 with active connections from the running game (PID55872), so it remains until the game closes.


## 2026-11-28 09:09:01 -06:00 - added direct game launcher

- Added RunGame.bat at the project root. It checks or starts the project-local Zen server, uses Saved/ShaderWorkingDir to avoid the confirmed sandbox shader-temp crash, and starts UnrealEditor with the game window visible on WadTown. It writes a timestamped log under Saved/Logs.
- The game process had been closed by the user; the Zen cache helper remained running and the launcher will reuse it. The batch was not started from the Codex shell so it can be launched directly from File Explorer in the user's desktop session.

- Final verification found no running Unreal/build process and main/origin matched. Existing unrelated local changes remain outside this work. This final review-stop record is committed/pushed separately. No further feature work will run until requested.
- Controls reminder: Tab toggles mouse look; Ctrl attacks/uses Ready, left mouse attacks in mouse look, right mouse/Enter casts (cursor right mouse without runes examines).
## 2026-11-29 - high-resolution PBR texture conversions

- Completed the L30 texture conversion set: 54 texture folders with six PNG maps each (base color, legacy/base texture copy, normal, roughness, metalness, height).
- Prepared L20 with 33 texture folders / 198 files. Eight textures reused the L30 generated set. `BLODRIP1` has no matching PNG in the authorized source texture folder.
- Prepared L10 with 57 texture folders / 341 files. Twenty texture names reuse sets from L20/L30. Thirty six unique conversions completed; `DGITEX05` is partial because its height map failed, and `FLAT5_2` failed before producing maps.
- The 3D AI Studio MCP reported only 2 credits remaining, so additional 7-credit material jobs could not start. L10 still needs: `FLAT5_2`, `NFTYWAL`, `RSTTIL2`, `SCLWAL2`, `SKUL`, `SPPRTSTN`, `SPTTIL`, `STAINWAL`, `STRNGDR`, `STRNWAL`, `T00133`, `T00136`, `T20`, `T26`, `T55`, `TILE1`, `TILE1LIP`, `TILE2`, `TILE3`, `TILE3A`, `TILE4`, `TILE5`, `UR`, `URMAJ`, `WALL1005`, `WALSTN`, `WDDN2`, `WDSPPRT`, `WODDR`.
- Generated source maps are stored under `Content/HighResTextures/{L30,L20,L10}`. Original game textures remain in place. The PBR maps have not yet been imported as Unreal assets or connected to a runtime comparison toggle.

## 2026-11-29 - consolidated high-resolution texture layout

- Flattened generated assets into `Content/HighResTextures` with no level or texture subfolders. There are 695 uniquely named PNG maps at the root.
- Duplicate filenames from textures shared across levels were SHA-256 checked and were identical; redundant copies were removed. No conflicts or zero-byte files were found.
- The map coverage and incomplete conversion notes above still apply. Original game textures remain untouched. Unreal import and the runtime comparison toggle are still pending.

## 2026-11-29 - original PNG texture backup

- Copied all 544 original PNGs from the authorized A&A texture source folder into `Content/OriginalTextures`.
- Verified every copied file against the source with SHA-256; no missing files or mismatches. The external source folder was left unchanged.

## 2026-11-29 - resolution and seamless-repeat requirements

- Audited the consolidated PBR base-color maps: 54 are 1024x1024; 62 retain smaller source dimensions (including 128x128 and 64x64). The recent image-to-material conversions did not consistently upscale the source art.
- `material_from_image` has no prompt or output-resolution parameter. For the next conversion pass, first use an image-edit step with the original texture as reference and a prompt that preserves/reinterprets its material and motif, creates a seamless repeating tile on both axes, and outputs a square 1024x1024 image. Verify its actual pixel dimensions and edge tiling before using it to generate PBR maps; verify all resulting maps are also 1024x1024.
- Prompt template: `Reinterpret this source texture as a detailed higher-resolution version of the same surface, preserving its recognizable material, colors, and motif. Make it a seamless, tileable repeating texture on both horizontal and vertical axes, with all four edges matching cleanly. Output a square 1024x1024 image. No lighting gradients, cast shadows, perspective, borders, or added objects.`
- Further MCP conversions are currently blocked by insufficient credits. The already-converted PNGs remain available; originals are preserved under `Content/OriginalTextures`.

## 2026-11-29 - 1024 seamless texture reprocessing, first three batches

- Reinterpreted the undersized textures from their backed-up originals with the MCP, explicitly prompting for a detailed square 1024x1024 surface that repeats seamlessly on both axes. A BIGDOOR3 3x3 tile preview showed clean joins, and its PBR maps verified at 1024x1024.
- Before the user requested pausing after batches, the MCP jobs had already been submitted for all 62 undersized textures; all 62 PBR generations completed.
- Downloaded and verified the first 24 sets (three batches of eight), then replaced their smaller high-resolution files. The added DGITEX05 height map also repaired its earlier partial set.
- `Content/HighResTextures` now has 696 PNGs; 468 are 1024x1024. The other 38 undersized sets have generated MCP results but are not yet downloaded into the project. Stop here and continue only when asked.
- Original PNGs remain unchanged in `Content/OriginalTextures`.

## 2026-11-29 - downloaded remaining 1024 texture results

- Downloaded the remaining 38 already-generated texture sets in batches of eight (last batch of six). No new image or material generation jobs were submitted.
- Replaced the prior smaller files in the flat `Content/HighResTextures` folder after checking staged files. Global audit: 696 PNGs across 116 texture names; all files are 1024x1024, and all 116 sets have BaseColor, Normal, Roughness, Metalness, and Height maps. `_Texture.png` aliases for the 62 reprocessed sets match BaseColor byte-for-byte.
- The 62 undersized texture sets are now fully downloaded and dimension-verified. Original PNGs remain preserved in `Content/OriginalTextures`.


## 2026-11-29 - next 30 map texture upgrades

- Completed the next 30 high-frequency map textures with exact original PNG sources: `DGITEX42`, `FINAL09`, `FLAT5_2`, `BIGDOOR2`, `FLAT4`, `SPTTIL`, `WALL3`, `WDFLOR`, `T20`, `T66`, `BIGDOOR4`, `DGITEX11`, `WODDR2`, `DGITEX32`, `DGITEX38`, `FINAL11`, `FINAL13`, `FINAL22`, `FINAL30`, `FLAT5_1`, `LAVA2`, `T13`, `T18`, `T55`, `WALL1004`, `WALL1005`, `AUTOP`, `BIGDOOR1`, `CRKLWAL`, and `CRYPGRND`.
- Each source was reinterpreted as a seamless 1024x1024 surface, then converted to BaseColor, Normal, Roughness, Metalness, and Height maps. Added matching `_Texture` copies. All 180 files were checked at 1024x1024; every alias is byte-identical to its BaseColor.
- `AUTOP`'s first PBR job failed to write its Normal map because the MCP reported no space left on its server. A single retry completed all five maps successfully.
- Added these 30 sets to the flat `Content/HighResTextures` library. It now contains 876 PNGs across 146 complete six-map sets. Original PNGs remain unchanged in `Content/OriginalTextures`.
- Staging and dimension checks are under `Saved/TextureUpgradeStaging/Extra30`. No commit or push was made.


## 2026-11-29 - following 30 map texture upgrades

- Completed the next 30 map textures with exact original PNG sources: `RSTTIL2`, `TOOMFLR1`, `T43`, `WODDR4`, `T50`, `DGITEX26`, `WALFNK`, `WALL1006`, `DGITEX19`, `DGITEX23`, `MARBLE3`, `STAINWAL`, `T26`, `BLDSTP`, `CRYPFCCD`, `CUR10`, `DGITEX47`, `FLORR3`, `FLORR5`, `NUTHWAL`, `T52`, `DOORBIFF`, `T1`, `T25`, `FINAL28`, `MARBL01`, `TRPWTR01`, `TUNNL4`, `ANUTHWL`, and `BLFLR`.
- Reinterpreted each source as a seamless repeating 1024x1024 texture, generated BaseColor, Normal, Roughness, Metalness, and Height, and added `_Texture` copies. All 180 files passed 1024x1024 checks; every alias is byte-identical to its BaseColor.
- Added the 30 sets to `Content/HighResTextures`. The library now contains 1056 PNGs across 176 complete six-map sets, with no resolution or completeness issues. Original PNGs remain unchanged.
- Contact sheet and 3x3 tiling previews are in `Saved/TextureUpgradeStaging/Next30/Preview.png` and `Saved/TextureUpgradeStaging/Next30/SeamPreview.png`. No commit or push was made.


## 2026-11-29 - standalone PBR texture preview tool

- Added a browser-based preview workbench under `tools/texture-preview`; it does not alter Unreal runtime code or imported assets.
- The viewer applies BaseColor, Normal, Roughness, Metalness, and Height maps through Three.js MeshStandardMaterial. It includes sphere, rounded-box, cylinder, and torus previews, three adjustable directional lights, a procedural sky reflection, and a checker-tile floor.
- Added texture search, repeat scaling, map toggles, normal/height controls, orbit/zoom/pan, and a launcher that rebuilds the manifest from the current high-resolution texture folder.
- Local server smoke check returned HTTP 200 for the page, generated manifest (176 textures), and a sample BaseColor PNG. The browser UI could not be visually inspected because the browser access host was unavailable in this session.


## 2026-11-30 19:13 CST - Loop 5 L32 and L71 investigation

- Built the Editor successfully and ran all 169 AAOriginal.WAD automation tests after the gameplay-review changes; all 169 passed. Evidence: Saved/Logs/PlayableLoops-Loop5-PostChange-WAD-Automation.log.
- The earned Town Store route sells the Priest's three surplus cure items normally and buys the eight invisibility scrolls, three Lava Walking potions, mana recovery, and permitted weapon from earned currency. A scroll now activates on the first L32 arrival tick through normal ready/use controls; the moving character is hidden from all 43 live L32 encounters. L32's delayed-switch gates pass. Evidence: Saved/Logs/PlayableLoops-Destruction-Loop5-L32ArrivalInvisibility.log.
- The first L71 route waypoint was wrong. A source-sector survey identified the 96-unit floor rise at the passage near (360, 96), so the review route was corrected to approach (360, 176) and jump toward (360, 88). The Priest's normal jump reaches 44 units and collides with the sector wall. An earned Amulet of Jumping would add 10,000 source jump power, but costs 32,000 copper; the carried wallet after necessary supplies is 8,200 and the Bank balance is zero. No supplies or money were granted. The full route remains unverified and Loop 5 remains open.
- Current code changes are uncommitted. The next investigation is an alternate source-authored L71 route or another legitimately earned traversal option. If none exists, the campaign's original-class Priest constraint and required equipment economy need review before proceeding through L70/L61/L40.

## 2026-11-30 20:55 CST - L71 walk-only route verified

Started the native `CampaignL71Chain` replay from `NativeWadCampaignL71Review.sav` in the earned Destruction profile, bypassing the failed Town-to-L32 replay. The Priest followed the walk-only L71 route and the game saved and verified arrival at L70. L70 then activated its gate-56 switch and exited into L61. The follow-on L61 route timed out at point 12 while trying to jump toward `(-416, 3160)`; that is a separate open Loop 5 issue. The current runtime evidence confirms the Priest does not need jump equipment for L71's alternate route.
## 2026-12-01 - Loop 5 L61 and L40 continuation

- Rebuilt `UnrealAAEditor` successfully after the movement and campaign replay changes. The L61 walk-around passes the pressure-plate/key route and enters L40; the Priest step height is 44 to clear source sector steps with the capsule.
- Fresh L61-to-L40 replays with restored L40 encounters verify the four Orange Dragons, six Hydras, and one Momma Dragon remain active; both lift puzzles, both switches and gate 41, the flight supply lift, the authored flight potion and amulet, and crossing the raised gate all pass.
- L40 now refreshes the last earned invisibility scroll at the L61 exit before the map transition. Travel initializes the player effects/concealment before the first encounter tick. The flight review readies the authored Flying Amulet before the potion expires and follows a raised direct flight approach toward the orb.
- The fresh route still fails before collecting the Orb of Destruction: Thing195's melee and Thing196's missile can kill the Priest on the orb approach. Several route iterations also showed capsule waypoints or gate-switch interaction positions that required correction. Final evidence is `Saved/Logs/PlayableLoops-Destruction-Loop5-StartupConcealment.log`: L40 gate and flight-ledged checks pass; the route fails at point 67 near `(2269, 3021, 390)` to Thing195.
- The older `PlayableLoops-CampaignTown6Chain-OriginalClassL61GroundedInvisibility.log` proves a prior orb pickup, Key 4, exit, Town Hall reward, and fresh-process reload, but predates the current restored-creature requirement. Loop 5 remains open until the active-encounter orb approach, turn-in, and reload pass together.
- No commit or push was made. Current code changes are uncommitted.
## 2026-12-02 - Loop 5 L70 east route

- Continued the fresh L70 campaign replay from the saved arrival checkpoint. Retained the earned Electric Attack scroll in the Town 5 supply profile so the priest can defeat the lava-crossing archer, then jump the sector rise. Fresh runs have verified that fight and the original invisibility use.
- Used the L70 WAD geometry to replace guessed straight-line waypoints with a path through gaps in the eastern boulder rows. The latest replay passed those gaps, defeated the east-side archer, and reached the east-corridor wall near `(694, 182)`.
- The route currently fails at the horizontal wall before the north hall. A new waypoint detours around its west end; that change is built but still needs a replay. L70 exit, L61/L40 with restored encounters, Town Hall turn-in/reward, and fresh-process reload remain unverified together. Loop 5 remains open; no commit or push was made.

## 2026-12-01 19:30 CST - Loop 5 progress audit

- User requested an audit of whether repeated replays are producing progress. Assessment: L32/L71 and earlier L61/L40 checks supply real partial evidence, but the recent L70 work has become an inefficient cycle of waypoint edits, rebuilds, and entrance replays. No complete Loop 5 proof or new Git commit exists.
- Latest L70 result: Loop5-L70RockCornerDetour.log fails at step 26, player (339.755,119.836), target (320,128), with no recorded movement hit. Prior versions reached other parts of the east connector but did not complete L70. Higher step indices reflect added waypoints and do not establish campaign progress.
- Most changes are in NativeWadGameplayReview.cpp (automation routes, combat driving, supplies), rather than new game features. Player runtime changes currently include step height 40 to 44 and initialization of timed effects/concealment after travel/checkpoint restore; these require separate parity review.
- Recommended next approach: diagnose stuck movement with target/detour/input/state telemetry, derive a capsule-clear route with floor/ceiling elevations, preserve immutable earned checkpoint inputs, and require repeatable L70 completion before another full campaign replay. Avoid further coordinate-by-coordinate retries. Latest Unreal review process has exited.

## 2026-12-01 - Loop 5 route diagnosis and lift proof

- Replaced L70's circuitous boulder/east-wall detours with the source stair lane at x=608. Separate jumps cross the two final stair lips; the live replay verifies activity 5 and the upper lift. An island-edge landing triggers activity 1 and opens the lower passage while leaving the central enemy active.
- Released review combat strafe controls before handing back to normal route actions. Added driver-state diagnostics for stalled movement.
- The revised replay reaches the lower switch approach, where expired lava protection caused death. Added normal Lava Walking refresh on L70 (already used on L61/L40), conserved already-active invisibility effects, and budgeted seven invisibility scrolls, two Lava Walking potions and four healing potions through earned Store trades. The revised full chain is pending.
- Headless diagnosis now uses fixed seed and fixed 60 Hz simulation to reduce repeated wall-clock combat time. This does not grant items, alter creature stats, or bypass collision. Evidence: Saved/Logs/Loop5-L70UpperIsland.log.
## 2026-12-01 - Loop 5 continuous-route verification

- The revised source-sector routes now complete L32, the walk-only L71 passage, L70's stair lane and switches, and L61's plate/key route continuously from the earned Town 5 checkpoint. Store provisioning uses nine Invisibility scrolls, two Electric Attack scrolls and one healing potion, paid for through the original wallet and normal surplus-item sales. Optional L72 gem and helmet-sale experiments were removed. Owned Lava Walking replaces purchased lava potions.
- `Saved/Logs/Loop5-L40ExitPass2.log` proves L40 with all eleven original dragon/Hydra encounters active: orb, Key 4, final switch, reopened return door, original exit, and Town Hall's 100 gold / 350,000 XP reward. Corrected the diagonal return corridor, door interaction, and flight steering/braking.
- The subsequent full Town 5-to-L40 replay (`Saved/Logs/Loop5-FullRoute.log`) reached the final return corridor but died to dragon Thing168. The isolated L40 pass is therefore insufficient to close the loop. Testing normal owned Cleric Confuse inputs as an escape tactic; no creature balance, item grants or collision bypasses are used.
- Fresh-process reward verification now compares XP and copper against the actual saved result because legitimate combat and Store purchases change those totals. Loop 5 remains open until the final continuous replay and restart pass.

## 2026-12-01 21:20 CST - Loop 5 completed

- `Saved/Logs/Loop5-FinalContinuous.log` passes the complete earned Town 5 -> L32 -> L71 -> L70 -> L61 -> L40 -> Town Hall chain in one process. All eleven restored L40 dragon/Hydra encounters are verified live. The Priest uses owned Confuse (runes 25, 100 mana) through ordinary input while steering out of dragon melee range; no gameplay balance or encounter suppression was added.
- The original Orb and Key 4 pickups, door 123, final switch/activity 40, return door and original exit pass. Town Hall consumes the Orb and applies exactly 100 gold and 350,000 XP.
- `Saved/Logs/Loop5-FinalRestart.log` opens that run's `NativeWadCampaignTown6Review` in a new process. Priest level 8, 829,829 XP, 10,000 copper, all seven completed returns and no final Orb restore. Enter dismisses the result without repeating gold or XP; `NativeWadOriginalClassCampaignCompleteReview` is saved. Profile: `Saved/Loop5FullProof`.
- Final Editor build succeeds. All 169 AAOriginal.WAD regressions passed in `Loop5-Final-WAD-Automation.log`; the final source-scope check repeats them in `Loop5-ReleaseCheckpoint-WAD-Automation.log`. Cheap Store provisioning and velocity-controlled flight are scoped to Destruction/L40 so earlier review routes retain their prior behavior. Timed concealment initialization after travel/restore and capsule step tolerance remain the runtime fixes.
- These are muted headless checks at fixed 60 Hz with a fixed seed; no new screenshots are claimed. The existing Windows release has not been rebuilt. Loop 13 remains responsible for the final packaged campaign from an empty profile. PLAN marks Loop 5 complete and replaces its stale blocked status.

- Final regression follow-up: the scope-check suite exposed a random `AliveZeroControls` failure. Its high-stealth fixture sometimes starts concealed now that BeginPlay correctly initializes concealment. The test now deterministically establishes visible exposure with a normal zero-delta player status tick before asserting enemy acquisition of an alive zero-health player. Gameplay concealment and enemy rules remain unchanged. The final rerun is `Saved/Logs/Loop5-Verified-WAD-Automation.log`.

- Final result: `Loop5-Verified-WAD-Automation.log` completed with 169 successes, zero failed tests and exit code 0 after the fixture correction. Source, test and plan/log changes are ready for the completed Loop 5 Git checkpoint.

## 2026-12-02 - Loop 8 and fixed exposure started

- User authorized remaining equipment/consumable work and requested eye adaptation off. Disabled project auto exposure, forced EyeAdaptation off across existing Editor/game views, and disabled local exposure. Native cameras and newly configured review/import postprocess settings now explicitly use neutral manual exposure, no physical-camera exposure or exposure curve. Saved map assets are preserved.
- Focused existing mapping/traction/jump/Night Vision tests already exist. Closing the earned acquisition and native terrain/restart gaps using copies of the completed Priest save; independent purchase branches will be clearly identified. No credits/items will be granted for earned-purchase claims.

- Source audit expanded Loop 8 beyond integration checks: restored 359 earthquake,369 experience,384 swept Blink,143 single-player thieving/lockpicking,956 raw READY/USE health cost,60 AccData gold pouches,117/4092 source GET coin denominations,378 journal GET and 401 water-breathing ownership. The supplied source has no water-breathing gameplay consumer beyond effect feedback; no oxygen/drowning system is invented. Original item flashes/sounds remain the presentation backlog, and player-to-player theft remains multiplayer work.
- Initial exposure validation failed during startup because Engine.ini cannot assign cheat ShowFlag CVars. Removed that setting and registered a post-engine-init view extension that disables eye adaptation/local exposure for Editor, runtime and captures. Native manual camera settings and non-cheat project settings remain. The failed startup/GPU attempts are not passing evidence; final rebuild and reruns are pending.

## 2026-12-02 - Loop 8 completed and fixed exposure verified

- Final Editor build succeeds. `Saved/Logs/Loop8-Final-WAD-Automation.log` has 180 successes and zero failures, including the real view-family exposure flags, source descriptors, normal utility use, raw Orb costs, GET wealth, worn water-breathing ownership, NPC theft/door picking, per-creature theft persistence/reuse and current saved 378 journal bindings. The initial failed tests exposed three omitted non-shop catalog entries, an invalid view-family test time, and a fixture attempting to ready hidden/unfit items; these were corrected, rather than weakening gameplay assertions.
- Item-rule refresh now saves 378 types and 63 usable definitions, adding original earthquake 359, water-breathing 401 and USA4092 icons/world art where missing. New source rules cover XP369, swept Blink 384, raw 956 READY/USE health, class-limited 143 thieving,60 AccData gold pouches,117/4092 GET coin denominations and 378 journal GET. Ordinary ammo/armor and all status/action families remain covered.
- Source authority audit:474 compiled 71-byte inventory definitions contain 546 effects, including compiler-generated ammoGET/armorREADY. All 423 comparable action records outside 826 agree with TXT. Shipped 826 applies 1,000 piercing damage although authoringTXT says fire. The importer validates the complete shipped record before its narrow override; tests compare actual INVDESC.RES bytes and twelve malformed/absent atomic refusals. The compiled resource is authoritative for this discrepancy.
- Two independent copies of the unchanged earned final Priest save (level 8,829,829 XP,100 gold) pass original Bank purchases and focused L25 gameplay. Mapping 435 costs 10,000 copper, controls/seen lines survive, and the already-carried 244 carrot supplies power 20 Night Vision. Traction 432 costs 2,600 copper and changes real source sector 151 friction 16 to 12; normal W/release velocity ratios are 0.436815 versus 0.540037. Original placed Thing59/ring 434 is collected with E, then normal Space raises measured apex 43.9444 to 75.7012. Existing encounters stay active. Arrival/camera positioning is explicitly a focused fixture, not a fresh continuous campaign.
- `Loop8-MappingPass.log` / `Loop8-MappingReload.log` and `Loop8-Traction.log` / `Loop8-TractionReload.log` prove exact inventory/accessory data, equipment, wallet, Bank, XP/casts and owned effects across new processes. Mapping ends with 0 copper; the independent Traction branch ends with 7,400. The saved manifests are under each `Saved/Loop8{Mapping,Traction}Profile/Saved/ReviewArtifacts`; these are separate budgets, not one combined loadout. Rendered images are under main `Saved/ReviewArtifacts/Loop8-*`.
- Project defaults and a post-engine-init view extension disable automatic eye adaptation and local exposure for Editor, gameplay and captures, including already-saved volumes. Native cameras/import settings explicitly use manual, nonphysical, neutral exposure. No canonical maps were reimported or resaved. The forbidden Engine.ini cheat ShowFlag attempt was removed after the first startup ensure. Review commands now use a persistent writable filesystem DDC at `Saved/ReviewFileDDC` with `-ddc=InstalledNoZenLocalFallback`, avoiding a Zen background service and repeated memory-only cache builds.
- `Loop8-FixedExposure-NightVision-Final.log` passes actual GPU proof after calibrating fixture swatches for neutral exposure: dark 52.383 to 94.321; white 242.770 to 243.770; classified sky 50.354 unchanged; original sky 6.502 unchanged; independent camera maximum channel difference 0. All 45,180 original static HUD pixels remain unchanged. Native SDR shadow gain remains an explicit approximation to the original indexed shade table.
- Remaining scope is explicit: original item flashes/sounds/canned feedback and the observed L25 skydome-coverage render warning are Loop 11; player inventory theft/network authority transport is multiplayer; physical journal withdrawal/reinsertion is 264; exact legacy integration and other pre-existing damage/rendering follow-ups remain listed. Supplied source water-breathing 401 has only effect ownership/feedback and no drowning consumer, so no new oxygen system was invented. The existing packaged release was not rebuilt in this loop.

## 2026-12-03 - Loop 9 in progress

- Audited original MAINUI/SMCCHOOS/STATS/SPELL/EFFECT sources. Restoring five character slots, original creation/load forms, fixed eleven class setups and optional local passwords, with isolated full checkpoints and legacy-save preservation. No attribute rolling or new creation features are invented.
- Implementing source rune-entry mana costs and retained repeat-cast sequences, original spell cues and owner-aware stop feedback, transient signed RGB flashes, original effect icons and source progression edge cases. Integration, builds, imports and end-to-end validation are pending; these are not completion claims.

### Loop 9 verification checkpoint

- Editor and Development game targets compile. Targeted asset refresh saved original character forms/descriptions/220 titles, 384 original body-part/color textures, 123 effect-icon variants and 27 live spell-feedback samples. L41 activity 211 received only the audited ColorFlash metadata, with retained commands guarded against replacement. Import caught two finished icons with nonstandard dimensions (ICO00026 21x25; ICO00038 19x20); decoding/rendering/tests now retain those source dimensions.
- `Saved/Logs/Loop9-Final-WAD-Automation.log`:205 successes, zero failures. Includes new character frontend, per-slot persistence/deletion, legacy preservation, all-class progression, spell/rune feedback, transient RGB/mana feedback, exact 49,398 effect-icon pixels and 384 miniature variants. Earlier fixture failures are corrected and not counted as passing evidence.
- Rendered `Loop9-NamedCharacter-UI-Final.log` passes original mouse-button creation/preview/Begin, password changes, wrong-password refusal and case-insensitive Begin into the same named slot. Inspected original creation/load/password PNGs; the real source equipment miniature and class title render correctly.
- Continuing actual route/feedback proof. New authentic gear exposes an obsolete raw 300 L30 damage assertion (source armor 5 resolves 294), and the Mage review assumed unowned rune 7. The ColorFlash GPU capture already proves world/HUD/cursor pixels and 70 Hz decay, but its retreat target overlaps an original solid chair; the controlled fixture approach is being corrected before re-running its once-flag movement proof. Loop 9 remains open until these replays finish.

### Loop 9 route and support follow-through

- The completed integrated suite has 207 successes and zero failures. Final source UI, Mage spell/restart and L41 ColorFlash/decay/once-flag replays pass. Clean rendered captures wait for outstanding shader/asset compilation.
- The prior earned final Priest is preserved through original roster migration and normal Begin: level 8,829829 XP,5550 maxHP,7570 maxMP,20 items and 30 worlds. The original legacy checkpoint SHA256 remains 21D018CD5411DEB9C332F8C8C95CEDEFB27030CB20D2191155B93BA44A7F0175. This verifies preservation of earlier earned campaign advancement, not a new seven-quest campaign.
- The freshly created named Priest clears restored L30 encounters with permitted starter equipment, real earned XP and owned healing supplies. Route work continues through the first quest. Source placement audit finds the required L22 book embedded in its table because native placement omitted original object-on-object support; the generic support fix retains authored solids and normal wall occlusion. Newly added source-rule and character-destination tests await the next build.

### Loop 9 tested implementation checkpoint

- The final native-support regression pass has 211 successes and zero failures (Loop9-Final-Verified-WAD-Automation.log). Moving floors/supports, strict ceiling clearance, first-placement sentinel versus later live height, preserved edits, aligned sprites/proxies and IGNORE_GRAVITY tick ordering are covered. Original character creation, source spell feedback and earned-final-character migration have already passed rendered/restart reviews.
- Authored pickups now cache nearby source-ordered supports once and follow their current heights without a per-frame world scan. Normal E collects the previously embedded L30 berry on its actual table. Full movable-object stacking and original pixel-opacity picking remain broader parity follow-ups.
- The new named Priest quest replay is still in progress. Review-controller corrections now select mana supplies by actual catalog effects (807 is cure poison), consider actual hostile bolt range, retain targets, respect safe ground, release combat movement and retrace walked corridors. Inventory focus can flush Unreal pressed keys, so review movement now reconciles cached commands with actual controller key state. Latest Editor build passes; final quest/restart and Development build are pending. This is an implementation checkpoint, not Loop 9 completion.

- Pushed implementation checkpoint e67dc6fe, including all 540 new/updated LFS content objects (11 MB). Core tests remain 211/0. Subsequent changes are confined to the review controller: correct carried cast-count comparison, recovered-source departure, close interception on the L301 approach, and restarting the idle-water observation after an encounter. The fresh quest proof remains open; no gameplay damage, AI strength, grants or map geometry were changed for those controller repairs.

### Original airborne climb verified

- Native source-sector collision now restores the original airborne 8+40 climb margin, with actual walkable-floor identity, swept clearance, strict original 60-unit headroom and no velocity/jump-power increase. The physical UE capsule and existing ground step remain unchanged. Actual movement fixtures verify +72/+56 ledges and refusals for +100, low/equal headroom, false door roofs, insufficient rise and walking without jumping. The initial synthetic-sector fixture omitted topology initialization; explicit sector/floor assertions now guard the corrected fixture.
- Loop9-SourceClimb-Verified-WAD-Automation.log has 212 successes and zero failures. Editor and Development game builds succeed. Source first-quest replay is still open: the Priest reaches L301's exit approach, but fighting optional interceptors there exhausted supplies. The next controller pass takes the authored exit and allows ordinary recovery at L531's original spawn when no active shooter can see it.
- Normal Store preparation spends the four-gold starter purse and sells the unused Identify All scroll for 166 copper, buying three original 362 mana scrolls for 450 and leaving 116 copper. All three poison cures remain. Reserves are retained through L30, whose covered exit supports natural health/mana recovery. No supplies are granted by this preparation.
- Recorded a separate existing unsigned shop-value importer issue for Loop 10; it is not a request to reprioritize that work during Loop 9.

2026-12-03 Loop 9 verification: actual named Priest checkpoint crosses all three L531 jumps with source airborne climb, follows western descent, and enters L31. Observed original startup lift timing and timed plate sequence; continued into L22. First poison room now passes with normal Blood Shield 52 and cleared-cover regeneration. Remaining journal/turn-in and canonical restart still open; no XP, health or inventory fixture supplied to this route.

2026-12-03 Loop 9 review-controller checkpoint: all 212 WAD tests and Editor/Game builds pass. L22 actual named route now reopens closing doors 16/101 with normal E, clears the upper guards and defeats Jugurtha. That attempt died from accumulated poison afterward; Loop 9 remains open. Review tactics now refresh/renew the original 60-second BloodShield, preserve one carried antidote for severe poison, and use real regeneration. Dense actual-path breadcrumbs use walking tolerance and bounded distance progress; a stale per-fight timeout was corrected. Fresh complete first-quest replay is also being verified from the untouched level 1/XP0 named save.

2026-12-03 LOOP9 COMPLETE: original UI-created named Priest completes the first quest through actual checkpoint continuations of all five maps. L22-PlateFinal defeats Jugurtha, survives poison using normal spells/supplies, collects the supported Journal with E, walks into source plate 163/activity 7, returns the Journal and receives 1000 copper. Final class 4/level 3/61046 XP/next 95000/wallet 1116. The step corner and narrow plate tip required a real walking detour, not a geometry/script bypass. A fresh Named-Earned-Restart canonical process verifies class, XP, level, maxima, six attributes, quest/journal state, five saved worlds and wallet; rendered PNG inspected. All 212 final WAD tests pass and Editor/Game Development builds succeed. Evidence is ReviewArtifacts/Loop9-verification.json plus original frontend/spell images and new earned-character-restored.png. The separate uninterrupted named run died in L531 after a low-health L301 exit; its actual failure remains explicitly tracked under Loop 13, along with the final continuous packaged campaign. Loop 11 presentation and Loop 10 unsigned-shop-value followups remain open.

2026-12-03 Loop 9 final additional checkpoint check passed: a separate profile reopens the actual post-Journal L22 save and walks the return, original sector 163 plate and Town Hall reward again. Subsequent live combat gives 61195 XP, not a fixed-XP fixture. The primary 61046 XP canonical profile and its rendered fresh-process proof remain unchanged. All review/build processes finished.

2026-12-03 Loop 10 started: bounded scope is classic Equipment live body/jewelry/shield fields, original Alt+keypad 1/8/9 shortcuts, ready-hand Look with bag open, source unsigned/packed shop prices, and earned Town-to-next-adventure controls/restart. Original source audit separates multiplayer Communicate, Esc/rebinding, physical Journal pages and history into existing followups. Source price census matches 452 INF words to compiledOAF records;16 amulets/seven Bank stock prices were signed incorrectly. Implementation is built; catalog refresh and rendered earned/controlled checks are underway.

2026-12-03 LOOP10 COMPLETE: original live Equipment body now shared by gameplay/Town, exact source jewelry centering and magical shield 506/weighted total 507, original Alt+keypad 8/9/1, and Ready Look with bag open. Source unsigned prices fixed:452 INF/OAF price words agree; sixteen signed-print amulets/seven Bank stock entries, source packed-color narrowing, refreshed ClassicHud catalog, no player-save migration. Actual earned Loop 9 Priest uses the Inn, Bank and Store, buys/stows two supplies, departs normally for Andrew/L25, uses original banners/Finances/Look and W movement, then saves. A fresh process verifies exact identity/growth/items/equipment/ready/held/wallet 16/bank 600/activequest 1 and previous map records; XP61046 unchanged. Separate declared price fixture proves Bank 611 refuses at 0, buys 35000, resells 11666. Separate declared five-jewelry fixture and fresh restart pass. All 216 WAD tests, Editor build and Game Development build pass. Initial stale tests were corrected against compiled source armor/price/body metadata; the old jewelry review now checks accuracy+10 above actual base instead of confusing Magic 35 with Accuracy 15. Screenshots inspected and saved under ReviewArtifacts/Loop10-*. Communicate remains multiplayer; Loop 11 presentation is next and Loop 13 uninterrupted campaign remains open.


## 2026-12-03 - v0.02 release build verification
- Shipping compile and 19,140-package cook passed (0 cook errors); installer is 386,506,191 bytes.
- Independent extraction verified all 33 payload hashes; manifests contain 31 maps (30 campaign plus Town) and 384 body textures.
- Extracted Shipping GUI smoke passed with isolated/muted profile: Priest creation/preview, Town-to-L30, Equipment, F5 save and F9 load. Canonical save contained L30. Screenshots and JSON are in ReviewArtifacts/Release-v0.02-*.
- Initial GUI harness could not focus the window; AttachThreadInput fixed harness focus. No source-game fix was needed. Tests closed their own game processes.
- Installer/upgrade UI was not executed; existing local v0.01 install registration remains unchanged. Full uninterrupted Shipping campaign review remains outstanding.
- Tag v0.02 points at dd0ecdc2 (release notes correction); compiled game provenance is cb0f4758, with identical Source/Plugins/Content/Config inputs.
- Published https://github.com/ExiguusEntertainment/AAUnreal/releases/tag/v0.02 with installer and SHA256 download. GitHub asset 829203127 reports 386,506,191 bytes and SHA256 4d8783ff13ff87afaa2afb978125da99c1b9b6a80e5e900f56ffbff2e32c08e9, matching the local build.

Loop 11 in progress: source descriptor feedback import/runtime consumers, original retained message history and shared jump/hurt/Leap voice channel implemented; regressions and rendered/audio fixtures are being prepared. Script AreaSound now being corrected to source horizontal integer gain. L25 warning baseline no longer reproduces on a later frame but shaders were still preparing; no speculative sky geometry change made. Missing original PCM9032 and canned MSG12 noted for follow-up, without substitute content. Verification/build still pending.

2026-12-04 LOOP11 COMPLETE: source presentation restored and reviewed.
- Imported all 474 compiled item descriptors and 88 canned messages into ClassicHud;19 required item PCM and 43 required shared PCM imports succeed. Runtime reads cooked metadata, not original archives. Successful GET/READY/USE and XP feedback preserve canned-before-level/damage ordering; explicit orb 956 flash survives lethal damage. Item-owner expiry now shares last-owner stop guards with spells, while ambiguous legacy owners remain silent.
- Restored 50 retained messages/four visible source Tiny rows, shadow/colors, PageUp/PageDown scrolling and persistent Town text. Added private source glow/flicker palette composition to make advancement 247 visible; saved palettes, world brightness and combat RNG are unchanged. Shared per-player jump/hurt/Leap/status voice channel refuses overlap and releases at source sample duration.
- Script AreaSound now uses source signed/integer XY distance, no height attenuation, live gain and distant one-shot minimum 10. Muted NonRealtime mixer proves 255/127/10, options mute/unmute, lifetime/shutdown and independent player voice gates using actual saved S30 activity 15/sample 5003 (19770 bytes/SHA1 6A626775812D5688EBC211272D6AE66A1CB23D11). Initial review incorrectly selected uninstalled activity 10; fixture corrected to installed 15 without changing Content maps.
- Actual normal walking from L30 spawn through door 147 verifies sector 14 light 84->160->84 and textures/collision. Separate declared exit approach verifies L301 transition. Music native-travel fixture verifies MUSIC2/MUSIC3/L1 beyond full loop; L301 stream/waterfall loops persist and stop outside 500 radius. These individual proofs are not a continuous seven-quest campaign.
- L25 exact saved view is clean with sky shader exact 1/complete 1/fallback 0 and 16 settled frames. Warning strip 1319->0 pixels; original earned save/map/sky assets unchanged. Fix is review readiness, not gameplay geometry or hidden warning suppression. Captured proof fields now survive reload-manifest reassignment.
- L41 actual-W plate 211 verifies private 50 RGB flash,70 Hz decay, once flag and HUD/held-cursor pixels. NightVision actual GPU/two-view proof: foreground 52.38->94.32, independent viewer max difference 0, sky unchanged and 45180 identical static HUD pixels. Review updated for restored 25-per-rune cost (26925 remaining after 957/cast) and waits for the real cast's negative RGB flash before postprocess-only HUD comparison.
- All 229 WAD tests pass in Loop11-Verified-WAD-Automation.log. Latest Editor/Game Development builds pass in Loop11-Editor-NightVision-Review-Build.log and Loop11-Game-NightVision-Review-Build.log. Earlier failures caught stale cure strings/PCM count, abstract test-view object and review fixture assumptions; corrected against source, without loosening gameplay protections.
- Evidence/reproduction: ReviewArtifacts/Loop11-verification.json, Loop11-audio-audit.json, selected PNG/JSON witnesses and scripts/verify_native_presentation.ps1. ClassicHud.uasset is the only changed Content asset.
- Missing source sounds 5/15/1508/1510/1514/1036/9032, message 12 and TITLE remain documented no-ops/dependencies. Exact indexed world DAC, shared icon chronology, pan/channel/random pitch/music timbre, sheath/cross-equipped reREADY chronology and rendered-pixel picking remain explicit parity work. Existing legacy Slice helper still requests Priest-forbidden dagger 200; PLAN already tracks it, so no permission was widened.
- Loop 12 is next; Loop 4 awaits the reported user location and Loop 13 the full current packaged campaign. Published v0.02 installer/tag unchanged. Multiplayer consideration: feedback/voice/text state stays per-player or per-HUD, script sound lifetime belongs to its level; network event delivery/authority remains future multiplayer work.


### 2026-12-04 - Loop 12 in progress

- Audited source defeat/drop/revival rules, quest failure/reward handling and changed-level checkpoint capture.
- Implemented source row-limited death drops and acid destruction, collision-checked revival, effect expiry while defeated, and transactional replacement of reused level snapshots.
- Editor Development build passes. Full WAD regression, Game Development build and isolated earned-save recovery reviews are in progress; Loop 12 remains open until those checks pass.


### 2026-12-04 - Loop 12 complete

- Restored original per-row death caps, acid destruction, exact death XY, all seven partial ammo quivers and denomination-specific coin penalties. Failed row placement rolls back; independent carried accessory identities and bank/runes remain intact.
- Fixed unsafe engine teleport adjustment with exact entrance capsule validation. Space uses the current floor and refuses a blocked entrance. Timed effects continue expiring while defeated without reactivating movement.
- Reused level checkpoint captures now replace their contents transactionally. Added a combined real disk/new-world player-and-world test for worn/ready gear, accessory data, Blood Shield duration, pending generator, moving gate, script state and consumed pickup.
- Editor and Game Development builds pass. All 241 WAD tests pass (12 new groups). Tests exposed and resolved the teleport adjustment bug and missing saved mana-drain quiver 150 world art; required catalog/material/textures are included.
- Earned L25: live defeat, byte-identical prior save after refused dead F5, normal Space, fresh-process drop restoration, ordinary recovery with earned Confuse, classic re-equipping and third-process exact-owner/no-duplicate verification pass. Twenty original carried owners return; 16 copper becomes 5 recoverable copper, bank 600 unchanged.
- Independent earned L22 branches: normal G leaves the actual book behind for an empty-handed return; failure reload/normal Quest+Accept launches fresh L30 with old quest snapshots cleared. Separate successful turn-in consumes the book and awards exactly ten gold, no XP; fresh-process results do not replay the reward. These are independent branches, not a continuous failure-to-completion replay. Owned Blood Shield/Confuse and physical source plate/door actions preserve live encounters.
- Review route corrections: open L25 entrance door 145; compare revival with authored spawn rather than the previous standing position; turn back when physically entering the L22 exit plate has already opened gate 193 rather than forcing an unnecessary approach into the guard.
- All four original earned save files retain their initial SHA256 hashes. Automation stayed muted. Evidence and native-policy/multiplayer limits: ReviewArtifacts/Loop12-verification.json and Loop12-defeat-source-audit.json. Loop 13 and the original Loop 4 Editor route remain open; no release installer was rebuilt.


### 2026-12-05 - Loop 13 started

- Starting current standalone Win64 Development package with cooked campaign maps and full automation logs. The published v0.02 installer is unchanged.
- Acceptance: one normally created original-class character, empty isolated profile, all seven quests in one process without checkpoint continuation, then a second process reopens the final Town save. Diagnostic retries do not count as continuity.
- Auditing whole-campaign review routes and the previously failed first-quest L531 approach. Loop 13 stays open until the packaged route and final restart pass.

- Audit: use NamedCampaignChain for original roster/Create/Priest/name/Begin and seven quests. The frontend legitimately reloads its just-created canonical slot once before L30; continuity rejects later saved-game continuation. Existing final reload has fixed level/XP assumptions and limited fields, so a strict named player/world witness comparator is being added without expanding gameplay APIs.

- Baseline diagnostic (Editor, FixedSeed, empty profile) traversed L30, L301, L531 and L31 continuously, including three L531 jumps, then reached L22. It was defeated at route point 84 near (-1772,2180) by Thing 64's authored missile. This is a failed diagnostic, not packaged completion; the exact ranged-threat/resource situation is under review.

- Current Windows Development package built successfully: full cook/stage/archive 829 seconds; code-only verification-tool rebuild/stage/archive 105 seconds. All 30 maps cooked, zero cook errors. Editor build and all 241 WAD tests pass.
- Added guarded Loop 13 observer/reload verification, per-attempt empty-profile/hash launcher, explicit Lost City wand-shot proof, and bounded source-input rest/control tactics. Bootstrap creation observation passes in an Editor diagnostic; whole packaged campaign and strict final reload remain open.
- First-quest tactic is source-faithful: Jugurtha/Ulfilas do not have to die for the original journal objective. Late corridor uses normal owned Confuse while walking; no named-guard kill is claimed when bypassed. Exiguus/Elymas required encounters retain normal player combat. Final results must distinguish diagnostics from continuous package proof.

- Launcher correction: Windows GUI process invocation needs explicit Start-Process/WaitForExit and redirected stdout; first packaged startup was stopped and is not counted. The fixed runner uses uncapped benchmark scheduling with unchanged fixed 60 Hz simulation.
- New Editor diagnostic caught an L22 door that reclosed during combat while the controller retained its pressed flag (point 70). Packaged attempt 02 caught oscillatory L30 pursuit/return at point 39; it was stopped after sustained lack of progress. Both are review-controller stalls; no gameplay/AI/damage rules are being relaxed. Exact source logs and isolated profiles are retained for diagnosis.

- Added bounded normal E retries for a reclosed L22 door, stalled-target deferral, and monotonic breadcrumb return. Updated the launcher to wait for the actual Windows GUI process, capture stdout, and run fixed 60 Hz simulation on uncapped benchmark scheduling. Current monolithic Development executable rebuilt successfully and copied into the cooked archive with an exact source/archive SHA256 match; cooked assets are unchanged.

- Packaged attempt 03 now passes L30's prior pursuit corner and has reached L531 continuously with the same newly created Priest. The final current Editor build passes; full WAD regression is being refreshed against that build while the packaged run continues. Source gameplay rules remain unchanged.

- Packaged attempt 03 has completed the named first quest continuously from original Create/Begin through L30, L301, L531, L31 and L22, with the actual journal turn-in. The observer recorded the ten-gold reward for quest 0 and the same hero continued directly into Andrew through L25/L20, now L60. No later checkpoint load or defeat occurred. Loop 13 remains open for the remaining six rewards and final restart.
- Latest Editor build succeeds and the refreshed full WAD suite again passes all 241 tests. First-quest milestone is recorded in PLAN.md; the active packaged process and executable/content hashes remain unchanged.

- Attempt 03 completed Andrew for twenty gold and entered Elmore/L64 (nine ordered maps, two exact successful returns), then stopped at a live Blue Barbarian in a narrow lane. Source Thing 448 matches the blocking collision actor. An explicit normal combat step is being added, plus guarded controller handling for live blockers; boulders and objective waypoints remain protected from false skips. An isolated copy of the actual earned L64 arrival will be used for diagnostics only; the final acceptance still requires a new full continuous run.

- L64 diagnostic defeated the authored blocking Barbarian, then caught door 38 reclosing while fighting a second interceptor. Source confirms a two-second hold, opening target 88, and sufficient room; this is not evidence of an import/capsule defect. Added bounded, nearby-source-verified normal E retries for that crossing, with no collision or door-state override. Also fixed repeated named diagonal-strafe input resets and added guarded detours/combat for actual live non-rail blockers; no automatic objective skipping was generalized.

- The renewed named L64 diagnostic now passes: it defeats both Blue Barbarians with actual attacks, reopens timed door 38 through three normal E presses, completes the authored lift/exit route and reaches L65 with the earned character. This is an explicitly resumed diagnostic, not continuous campaign proof. The next full attempt will start empty again using the tested controller changes.

- Reusable recent-door association also passes the same named L64 diagnostic: two ordinary Barbarian defeats, three normal E retries, actual arrival in L65. Association requires the recently completed imported door, nearby level collision, the same view-ray target and insufficient headroom; it expires after crossing/unrelated actions. Collision, door timing, player dimensions, NPC AI and damage remain unchanged. Evidence: ReviewArtifacts/Loop13-L64-diagnostic.json.

### Loop 13 - safe L30 return to pending waypoint
- Fresh attempt 04 stopped at a trap gate that closed behind combat. The pending Walk 43 remained on the player's current side of the gate.
- Added a review-controller rejoin only when the actual player capsule has a clear path, a clear destination, and safe ground sampled every eight units. It retains the pending objective and uses ordinary walking; no gameplay, collision, or gate rules changed.
- Game Development build passed; staged and source executable SHA256 values match. A new empty-profile campaign run is required before calling this verified.

### Loop 13 - current regression and reload package guard
- Latest Editor Development build passed and WAD automation completed 241 tests with 241 successes and no failures.
- Reload now verifies the exact archive filename set and hashes in the selected package root. PowerShell parsing and matching/mismatching manifest cases passed validation.
- Fresh attempt 05 has passed the L30 trap-gate return and reached L22. Full seven-quest continuity and final restart remain pending.

### Loop 13 - fresh campaign reaches lighthouse
- Attempt 05 completed both the journal quest and Andrew in one process, then passed L64 and L65 and reached L34 (eleven ordered maps, two exact Town returns).
- It stopped at Walk 20 beside source wall 540 after combat displaced its approach. The wall is correct; the entrance lies to the right. Loop 13 remains open.
- A copied earned L34 arrival diagnostic reached point 56 but died to a live Skeleton Knight. Neither failed run counts as campaign completion. Original earned-profile save hashes remain unchanged.

### Loop 13 - isolate L34 controller failures
- The copied earned L34 diagnostic reproduced death in a courtyard fight. Gating healthy potion preparation allowed the next diagnostic to clear that fight, retrieve the lighthouse key, cross the crusher, and reach the return passage before dying to a nearby attacker ignored by straight waypoint walking.
- Added narrowly scoped close-threat defense for L34 and closed inventory before review Rejuvenate input. A subsequent diagnostic exposed the broader control issue: combat displacement around corners requires retracing the actual walked path before resuming a pending waypoint.
- Implementing a separate campaign combat-return path using ordinary movement, with collision/ground-checked direct rejoin and bounded progress. Failed diagnostics are not continuous campaign proof; Loop 13 remains open.

### Loop 13 - conservative campaign movement and Priest tactics
- Grounded combat breadcrumbs now retrace actual movement or rejoin the same pending goal after full capsule/support checks. This passed the earlier L34 wall failures in diagnostic runs.
- The original Lich and a 400-mana scripted drain made a stationary optional duel fail. Source-supported Cleric Confuse allowed the key route to continue; no Lich kill was claimed.
- A later diagnostic caught combat following an enemy over a deep drop. L34 movement now checks combined input and drift against depth-aware support and headroom, while preserving gravity during any existing fall.
- That diagnostic passed the drop and crusher but exhausted resources after many optional duels. Extending normal Confuse control to optional L34 walking threats is being tested; explicit defeat objectives remain required.
- These are review-controller changes. The fresh seven-quest run and final restart have not yet passed, so Loop 13 remains open.

### Loop 13 - earned L34 diagnostic passes to L151
- Diagnostic 13 passes the complete lighthouse route from the actual attempt 05 arrival save to L151, including both required Skeleton defeats (Things 213 and 215), key, crusher, switches and return passage.
- The final observed player had 2,938 health and 4,470 mana. Optional encounters use owned Confuse; physically blocking bodies still use normal combat when checked detours do not fit.
- Source wall 443 explains the false Shadow fight: body contact began only 6.09 units before a waypoint already accepted within twelve. L34 blocker sweeps now stop ten units short; actual walking acceptance and geometry are unchanged.
- The latest Game Development build passes and staged/source executable hashes match. Evidence: ReviewArtifacts/Loop13-L34-route-verification.json. This resumed diagnostic does not satisfy the fresh continuous campaign checkpoint.

### Loop 13 - current code regression passes
- Commit ffbfdff4 is pushed. Its staged Game executable matches the source build and starts fresh campaign attempt 06 from a new empty profile.
- Current Editor Development build passes; full WAD regression completed 241 tests with 241 successes and no failures.
- A separate read-only audit found no item, XP, position or objective grants in the new control paths. Mandatory objectives remain gated by real action results. Four original earned-profile save hashes still match.

### Loop 13 - fresh attempt 06 exposes a moving return blocker
- Fresh attempt 06 completed the first two quests and passed L64/L65, then stopped in L34 Walk 20 while retracing six recorded positions. It never loaded a campaign continuation.
- The final position was only about ten units from the next recorded return point. Several confused creatures had moved within contact range; the pending-goal blocker check did not inspect the separate return segment.
- Adding actual return-segment body checks and explicit hit/input diagnostics, preserving the existing movement, collision, objective and timeout rules. New diagnostics use attempt 06's actual L34 arrival state, rather than the earlier attempt 05 arrival.
- All 241 current WAD regressions passed before this controller change. Loop 13 remains open; the passing L34 diagnostic is not substituted for fresh continuity.

### Loop 13 - return blocker handling passes earned L34 replay
- The latest Game build passes. Diagnostic 14, copied from attempt 06's actual lower-health L34 arrival save, completes the entire route and reaches L151.
- New return-segment sweeps record actual live Guardian capsule obstructions, including a Shadow on the lighthouse return. Normal visible-body combat clears these; nearby optional creatures are still excluded unless they actually block the return.
- Return failures now print the actual capsule hit, velocity and W/A/S/D state. Genuine fight interruptions reset only the short return-progress sample; the ninety-second overall bound remains in force.
- Source and staged binaries are identical. A new empty-profile run remains necessary; this diagnostic does not complete Loop 13.

### Loop 13 - fresh attempt 07 reaches the stair corner
- Current Game and Editor builds pass, with 241 WAD tests passing and no failures. Attempt 07 completed the first two quests and passed L64/L65 without continuation loads.
- Return-segment blocker handling passed the earlier Walk 20 stall. L34 then stopped at Walk 39 against source wall 443 after accepting the previous corner waypoint within its existing twelve-unit radius.
- Actual position (-732.326, 1805.844) leaves insufficient capsule clearance for the next northwestern chord. Checking a navigation-only clearance point through the original open portal; no geometry, player dimensions or objective rules will change.
- Loop 13 remains open. The successful resumed lighthouse diagnostics are not a substitute for whole-campaign continuity.

### Loop 13 - tolerance-safe lighthouse centerline passes
- Source geometry audit found a curved stair centerline with at least 24.93 units of clearance from relevant walls, exceeding the existing capsule radius ten plus arrival radius twelve and wall thickness.
- Both directions now walk the same original portal and stair lane through clear centerline points. Successive source floor changes remain sixteen units with at least 120 units of visible headroom; player collision, map geometry and objectives are unchanged.
- Diagnostic 15, copied from attempt 07's actual arrival, passes through L151 with both required Skeleton defeats. Game build and staged/source executable hash comparison pass.
- Starting another fresh campaign is still required; Loop 13 remains open.

### Loop 13 - Elmore resource and reservoir checks
- Fresh attempt 08 passed L34 continuously and reached L151, the twelfth ordered map. Its ninety-second combined combat/retrace budget expired during real progress with W held and no collision; five attackers and two Barbarian defeats were recorded.
- The combined allowance is now bounded at five minutes, retaining the ten-second no-progress check. Elmore walking routes use owned Cleric Confuse across their maps, rather than seeking every optional fight; a copied earned L151 replay now reaches L152.
- L152 precheck exposed an intended deep fall: source sector 27 is dry, and original arithmetic exactly matches 3,479 raw impact damage. No fall or protection rule was changed.
- The route now collects original L152 Thing 260's Feather Fall potion (817) from the west-bank room, consumes one through normal input, verifies the effect, descends safely, and collects all three original flying potions.
- The subsequent wait for flight expiry exposed drift and missing self-defense. Fixing that controller wait with normal braking/combat inputs before the next fresh run. Diagnostics remain distinct from continuity proof; Loop 13 is open.

### Loop 13 - earned Elmore diagnostics pass through Town return
- L151 now passes using normal owned Cleric Confuse for optional encounters. The combined five-minute combat/return bound retains the ten-second no-progress watchdog.
- L152's original west-bank Feather Fall potion is collected and consumed before the dry reservoir drop; effect and one-item consumption are verified. All three original flying potions are collected.
- Source Elmore1036 resists Normal damage, so the route uses remaining earned flight to leave through the original door/exit and lets it expire in L153's closed entry. The temporary stationary-duel controller was removed. No damage, resistance, duration or movement rules changed.
- Resumed L153 passes its keys, switches, both flight corridors and Orb of Defense, then turns it in for exactly 150,000 XP and zero gold. Earned result is level five, 262,591 XP. Evidence: ReviewArtifacts/Loop13-Elmore-route-verification.json.
- These checkpoints are diagnostic continuations. Starting a fresh whole-campaign run remains required before Loop 13 can close.

### Loop 13 - fresh attempt 09 reaches L152
- Commit 290d1d7a is pushed. Current Game and Editor builds pass; all 241 WAD tests pass.
- Fresh attempt 09 completed the first two quests, L34 and L151 continuously, reaching the thirteenth ordered map without continuation loads.
- It stopped at L152 Walk 9 after the prior corner was accepted within twelve units, cutting source geometry at a forty-eight-unit step. Checking a tolerance-safe centerline through the same passage.
- Parallel source geometry audits now cover remaining ordinary walking corners in later quests before the next full retry. They do not alter maps, collision, dimensions, objectives or gameplay rules. Loop 13 remains open.

### Loop 13 - wider static route audit and solid scenery
- Parallel source-WAD audits checked later grounded corner turns, distinguishing real wall-height overlap from active flight and stepable terrain. Same-passage navigation refinements were applied to high-confidence grounded cases; conditional L73 overflight and an unresolved L12 wall-slide segment remain unchanged.
- The new L152 bends passed the observed step wall in a resumed replay. That run then met a real solid scenery actor centered at (-208,552). Checked scenery avoidance had been limited to L70/L71; expanding it to campaign maps with capsule and dense-ground checks is in progress.
- No runtime victory is claimed for static candidates. The full fresh campaign and strict second-process reload remain outstanding. Static audit evidence: ReviewArtifacts/Loop13-route-clearance-audit.json.

### Loop 13 - contact blockers, scenery and combat input ownership
- L152 resumed replay now passes to L153 with measured scenery detours and a one-unit contact margin on the actual return-capsule probe. The previous return probe ended only 0.02 units away and missed a creature at 0.101 units; movement skin stopped normal walking there.
- L153 exposed an inventory input conflict: retracing closed the bag between ordinary equip inputs. Active route combat now retains ownership within its existing liveness, range, height, flight and invisibility rules. The replay then defeated the original Gargoyle and passed the first switch.
- Recovering fully in the closed L153 entry uses only the earned Rejuvenate spell. The current lower-level character still dies to three original 980-damage trap missiles at the center-key approach. Checking a source-valid avoidance/protection tactic; no damage or health rules were changed.
- Editor and Game builds pass. The first updated Editor suite passed all 241 AAOriginal.WAD tests with zero failures; another suite is checking the final ownership exclusions and entry recovery. Loop 13 remains open; no complete fresh campaign or strict final reload is claimed.
### Loop 13 - source-valid L153 trap and scenery routes
- The fresh character's maximum health is 2960 at L153 arrival. Full normal Rejuvenate recovery still cannot absorb three 980-damage electricity missiles; no health or damage values were changed.
- Source-sector and actual scenery bounds identify a narrow north/west lane outside the three missile plates. Eleven precise Walk arrivals now go east and south of the original dead tree, collect the same center key, and return. The resumed runtime replay passed the key, Orb vault, Orb pickup and return flight without activating the trap.
- The final return exposed an impossible old waypoint on Thing 340's solid rock box. Its replacement uses the same Door 212 passage and clears the nearby second rock by at least 24.821 units, exceeding capsule plus default arrival tolerance. Runtime validation is in progress.
- PLAN.md now records the best uninterrupted evidence separately from resumed diagnostics. Loop 13 remains open; the final candidate still requires the fresh campaign, final reload and rendered evidence.
### Loop 13 - final L153 diagnostic passed, fresh attempt 10 active
- Current executable passed L153 from its earned arrival checkpoint, collected the center key and Orb, returned normally, and verified the exact quest 2 Town reward of 150000 XP and zero gold. ReviewArtifacts/Loop13-L153-trap-route.json records this bounded runtime proof and executable hash; it is not fresh continuity proof.
- Fresh attempt 10 starts from an empty isolated profile at code commit 921a8ac0. The executable and runner hashes match its invocation. Latest Editor and Game builds pass, with all 241 WAD tests successful and zero failures.
- Independent verification audit found no new false-pass path. The final restart comparator covers named player options, inventory/equipment, quests/journal and every archived-world field; it does not claim byte equality of top-level checkpoint position/view or the needs-time accumulator. Keep that scope explicit in the final report.
### Loop 13 - precise detour arrival
- Fresh attempt 10 completed the first quest, then failed L25 Walk 31 while circling a two-unit scenery detour goal at normal running speed. The existing finite timeout correctly failed the run; no completion claim was made.
- A resumed copy of its earned L25 arrival passed the same obstacle to L20 after the review controller used short normal W strides near precise corners. Limiting this behavior to explicit arrival tolerances at most four units avoids changing ordinary route/return steering and flight. Final scoped candidate checks are running for L25 and L153 before another fresh attempt.
- Final scoped precision candidate passed both resumed diagnostics: L25 to L20 (Saved/Logs/Loop13-Precision-Final-L25.log), and L153 through its actual Orb turn-in (Saved/Logs/Loop13-Precision-Final-L153.log). Fresh attempt 11 uses committed code 638e9443 and a new empty profile.
- Read-only endpoint audit screened 631 explicit Walk destinations across 16 later maps against original solid scenery definitions and mounting heights. No additional high-confidence buried endpoint was found; five XY overlaps were ceiling-mounted props with 100 to 121 units of clearance underneath. This is a static screen, not runtime completion evidence.
### Loop 13 - bound the scenery change to the demonstrated need
- Fresh attempt 11 passed the first quest and L25/L20 continuously, then stopped at L60 Walk 8. Logs show the newly generalized static-scenery planner cycling around the same prop instead of completing an approach passed by earlier fresh runs.
- Restricted the new measured static-scenery planner to L152, where its need was reproduced. L70/L71 retain their previous static detour algorithm; all other maps retain their earlier static-prop behavior. Physical creature blockers keep their existing checked handling. This removes a demonstrated review-controller regression without changing any production collision or gameplay rule.
- Exact candidate diagnostic checks are running on earned L60, L152 and L153 arrivals before fresh attempt 12. None count as a substitute for the uninterrupted campaign.
- Scoped static-scenery candidate passed all three earned-state diagnostics: L60 actual Andrew turn-in, L152 transfer to L153, and L153 actual Orb turn-in (Saved/Logs/Loop13-Scoped-L60.log, Loop13-Scoped-L152.log, Loop13-Scoped-L153.log). Both Development builds pass and the final WAD suite reports 241 successes, zero failures.
- Fresh attempt 12 is running from an empty isolated profile at code commit 9cb2b7c0. The same exact package is reserved for the strict second-process reload; no executable will be replaced while this run is active.
### Loop 13 - finish ordinary readiness before controller handoff
- Fresh attempt 12 completed both early quests and L34 continuously, then died at L151 Walk 18. The decisive log repeats combat interrupt, inventory close and retrace every few frames; combat could not finish its normal item-readiness inputs. This is a second occurrence of the input ownership defect, not evidence for nerfing encounters.
- The shared ReadyCampaignItem helper now finishes synchronous normal I/select/ready/I inputs in one call instead of leaving its newly opened inventory for the next tick's competing spell/recovery controllers. It still uses actual carried slots and original UI equip rules, with no item grants or forced equipment assignment. Checking the exact failed earned L151 arrival before another fresh campaign.
- Input review confirmed Unreal queues I-key events until the next input tick. The shared readiness helper therefore completes the existing registered I binding synchronously in headless review, and uses the original HUD inventory/ready/close clicks when rendered. No private gameplay API was exposed. An intermediate direct-toggle attempt failed compilation because the toggle is private; no failed binary was staged or used as evidence. Checking both headless and rendered paths of the corrected candidate.
- Final shared-readiness candidate passed the exact earned L151 diagnostic both headless and rendered, each reaching L152 normally (Saved/Logs/Loop13-Synchronous-UI-L151.log and Loop13-Synchronous-UI-Rendered-L151.log). The rendered run exercises the original HUD selection and close paths. Fresh attempt 13 is active from an empty profile at commit f48b0c53; full campaign/reload evidence is still pending.
### Loop 13 - L22 emergency priorities and journal-resume plate check
- Fresh attempt 13 collected the L22 journal, then died on return with poison 238 while retaining enough mana to heal. All cures and earlier healing supplies had been legitimately consumed. Optional Confuse preempted healing and ward refresh after a long mana rest expired Blood Shield.
- The L22 review controller now prioritizes owned emergency cures, Rejuvenate and expiring Blood Shield before optional control. The generic optional-Confuse branch yields during its cooldown so actual walking can continue. Rejuvenate preparation respects the source strict greater-than mana requirement. No production spell cost, damage, effect, AI or character rule changed.
- A correct named-journal resume passed the lethal encounter and reached the exit plate at full health, then stalled on the gate/plate condition. Inspecting actual gate and script state before claiming this diagnostic passed. An initial diagnostic invocation used an incompatible CampaignRoute-only flag, exited with a launch error and is explicitly excluded from evidence; the local diagnostic runner now treats any LogTemp Error as failure.
- Source audit found the journal-resume plate predicate required transient GetWadScriptBlockCount(1), which is not checkpointed. Its source script variables and actual geometry are checkpointed. The predicate now requires the actual journal, source plate 163, opened journal passage ceiling 15 at 100, and exit gate 193 at its correct floor/ceiling 280/380. It still requires the original puzzle result and does not force or rerun any activity. An expanded stall probe records the actual gate/counter state on failure.
- Actual stall probe confirmed gate 193 at 280/380, journal count 1, block counter 0 after checkpoint resume. The corrected physical puzzle predicate then passed the same earned journal checkpoint through the exit and real ten-gold Town turn-in (Saved/Logs/Loop13-L22-Resume-State.log). Evidence: ReviewArtifacts/Loop13-L22-return-verification.json.
- Fresh attempt 14 is running from an empty isolated profile at code commit bc02c2b7. The full campaign and strict rendered restart remain open until their own explicit acceptance checks pass.
### Loop 13 - source Knight control on the exposed church approach
- Fresh attempt 14 completed L22 and its actual ten-gold turn-in continuously, then died in L25 despite arriving at full health. The original mounted/crossbow Knights deal 300 raw projectile damage; the route remained exposed while detouring around a live body.
- Source CREDATA/CRELOGIC confirms Knights 1008/1009 are susceptible to owned Cleric Confuse 25. The review now controls actually acquired, visible Knights within their ranged envelope while continuing to the existing church-wall cover. Native legacy Knight actors retain SourceType 0, so tactic identity uses their existing GetLookSourceType, with no profile or actor mutation. Nearby foot Knights remain eligible because their current native distance-keeping behavior can still shoot inside the original minimum range.
- A preliminary earned L25 replay reached L20 with health remaining using ordinary Confuse, no kill claimed. The final candidate adds full normal healing and mana recovery in the closed entrance and preserves nearby Knight eligibility; its exact replay is running. The feature and verification backlog remains open until fresh campaign and restart acceptance.
- The revised L25 candidate survived the exposed Knights, then revealed an existing generic creature-detour orbit: five-unit default acceptance was smaller than its roughly ten-unit running turning circle. Grounded, nonflying creature detours now reuse the validated two-unit corner/short-stride approach and initial brake. Flying/falling behavior retains its prior acceptance and movement. The earned L25 replay then reached L20; checking the exact scoped final binary before fresh attempt 15.
- Exact scoped L25 candidate passed to L20 (Saved/Logs/Loop13-Church-Scoped-Final.log). ReviewArtifacts/Loop13-L25-route-verification.json records the earned arrival, code and executable hash. Fresh attempt 15 now runs from an empty profile at commit b7753354; diagnostics do not replace its required continuous result.
### Loop 13 - revalidate live grounded detours
- Fresh attempt 15 completed both early quests continuously, proving the L22 and L25 fixes together. It reached the later L34 return, then stalled roughly nine units from an incidental detour endpoint while the original pending goal swept clear.
- Active grounded, nonflying detours now recheck the actual full capsule path and endpoint every frame. When real collision invalidates the planned detour, the controller discards both incidental points, releases stale steering, and rechecks the same pending objective normally. Flying movement, collision rules, objective completion and finite deadlines are unchanged. The earned L34 arrival is under diagnostic replay.
- Current live-detour candidate passed the same earned L34 arrival through normal travel to L151 (Saved/Logs/Loop13-Live-Detour-L34.log). Fresh attempt 16 is active from an empty isolated profile at commit 5cb7b4ef. This diagnostic is not continuous campaign evidence; final campaign and restart acceptance remain pending.
### Loop 13 - first three quests now pass continuously
- Fresh attempt 16, with code commit 5cb7b4ef, completed the original first quest, Andrew and Elmore in one process from the empty profile. Ordered entries now include L30/L301/L531/L31/L22, L25/L20/L60, L64/L65/L34/L151/L152/L153 and arrival at L231.
- This is actual fresh continuity evidence for the revised early routes, reservoir supplies/flight and real Orb turn-in. No continuation loads were used. The remaining four quests, strict final restart and rendered acceptance are still pending; the whole loop remains open.
### Loop 13 - L12 summon approach and new parity notes
- Fresh attempt 16 reached 18 ordered maps after completing three quests continuously, then died during L12 Walk 91. Five actual summoned Skeleton defeats prove weapon readiness and attacks worked; the controller kept kiting/retracing east, away from Exiguus, while new summons consumed healing and mana.
- Source-valid owned Confuse can interrupt acquisition on both Exiguus and Electric Skeletons. The approach now controls actually acquired/visible threats while advancing toward the mandatory summoner fight. It prioritizes Exiguus when reachable by the normal spell ray; summons are not claimed as defeated when controlled. The actual Exiguus defeat, original Orb pickup and plate/portal state remain required.
- Source audit also found separate native parity gaps: Exiguus's legacy typed melee/resistance flags, Electric Skeleton resistance flags, and a generator missing-pool-creature warning. Added explicit unchecked PLAN entries. These findings are not silently labeled source-complete or changed to ease the verification.
- The L12 approach replay actually defeated Exiguus, opened the chamber plate and collected Orb 955, but initially died to surviving summons during the post-kill floor wait. The normal owned-control tactic now also covers the required defeat/floor/portal stages, rather than stopping abruptly when Walk ends. Control logs now report actual geometric distance instead of a target-priority score.
- The exact earned L12 replay then completed the original kill, Orb pickup, plate/floor/portal escape and actual 50-gold, zero-XP Town turn-in. Evidence: ReviewArtifacts/Loop13-L12-route-verification.json and Saved/Logs/Loop13-Summon-Escape.log. This is resumed diagnostic proof; the fresh whole-campaign requirement remains open.
### Loop 13 - distinguish fresh boss pressure from checkpoint proof
- Fresh attempt 17 repeated the first three continuous quest completions and reached L12, but died during the boss approach while nearby Skeletons remained active. The completed L12 checkpoint replay is kept as diagnostic evidence, not substituted for the failed fresh result.
- During the L12 boss engagement the normal Confuse selector now prioritizes acquired nearby Skeletons once Exiguus is actually taking damage, instead of repeatedly confusing a boss whose next mace hit draws aggro again. Before engagement it still prioritizes interrupting the summoner. Both the real kill and Orb/portal outcome remain mandatory.
- Named-tactics diagnostics may now launch an individual quest from an actual earned Town checkpoint as well as a map arrival, still requiring explicit WadLoad and an isolated Loop13 profile. This enables later-quest preflight without replaying the first quests on every diagnostic; it never counts as fresh whole-campaign acceptance. PLAN now records the best continuous proof as three quests and 18 map entries.
### Loop 13 - Temple preflight, original fountain and earned advanced runes
- Temple preflight from the earned Town 3 result passed L51 and L52 after normal owned control of source-identified optional guards. The L51 column required a checked narrow source passage, now followed with precise normal Walk bends. L41 reproduced the static-audited rock obstructions; actual capsule/dense-support detours passed those props.
- The L41 Key 6 wing exhausted resources against Liches. The misleading shared 'authored drain' log is enemy Mana Drain, not a wrong-plate penalty. The source room contains one-use restoration sector 350/activity 211. A normal post-key north-wall detour activated it, verified saved source variable 21, and restored health and mana through the original interpreter. The replay then reached the later fire gallery before a generated Orange Wizard's 1000-fire-damage shot defeated the fire-vulnerable Priest.
- Source progression supplies the intended owned defenses: original Cleric Rune 8 lies beside the existing L60 necklace/healing stop; original Rune 9 lies in an open L12 side room. The controller now collects those actual pickups and uses normal Insulate/Frost Coat keypad casts in the corresponding dangerous galleries. No rune, resistance, vital or NPC state is granted. Early invisibility-store purchase was rejected because original stock tier 6 and 800-copper price make it unavailable here.
- Checking this earned progression from the real L60 arrival through successive normal Town launches. The later scenery audit is static evidence only: 358 checked legs, 12 nominal object intersections on 10 distinct legs. Measured detours are scoped to the audited maps, grounded/nonflying state and an actual blocking capsule hit; tower behavior and earlier unneeded static-detour expansion remain unchanged.### Loop 13 - bounded spell use and boss escape review
- Per-target Confuse attempts now wait three simulated seconds, alongside the global 0.75-second limit. Advanced-rune ward regions reserve more than 1,100 mana after optional control, allowing normal Insulate/Frost Coat renewal. Exiguus/Elymas may use a capsule-checked lateral step when backward and diagonal retreat are blocked. Production rules are unchanged.
- The earned L12 replay survived the earlier expired-ward death and actually renewed Insulate. It then timed out at mandatory boss defeat after combat displaced Exiguus behind an actual wall; this remains a failed diagnostic, not campaign acceptance. Investigating a valid normal-input approach before another fresh run.- The north-column bypass replay passed mandatory Exiguus defeat, Orb pickup, chamber plate/floor/portal escape and the actual 50-gold, zero-XP quest 3 turn-in (Saved/Logs/Loop13-Column-L12.log). Insulate renewed normally and the earned Town 3 save now retains both advanced runes. This remains resumed diagnostic evidence.
- Source audit found the repeated L70 lower-loop corner still used (-208,184), which allows the accepted arrival radius to clip a solid corner. It now uses the already source-checked (-224,176) bend; outgoing clearance with early arrival is 18.8 units for the 10-unit capsule. Runtime verification is pending.
- The prior controller candidate passed both Development builds and all 241 WAD automation tests; the four protected original saves remain unchanged. Later controller edits still require the final rebuild/regression pass.### Loop 13 - Temple gate recovery and static route audit
- Temple preflight passed L51, then timed out against L52's source wall west of gate 94 after combat shifted the approach. The exact nominal old chord crosses the gate; it is not an import/collision defect. Added explicit normal Walk anchors through the existing three-plate gate and around the source tree before the western exit.
- The source audit found two further capsule-clearance risks near the L52 exit and L74 return door; checking safe bends before runtime verification. No geometry, damage, AI, objective, item ownership or source script rules were changed.- The static route checks confirmed safe controller anchors: L52's final exit goal moves within the same source exit sector to (-3442,1440); L74's return through door 111 now passes (232,744) before turning west. These preserve existing locks, switches, floor heights and sector-driven exits. The repaired L52 route is under earned-state runtime replay.- Repaired L52 replay passed the three original plates, anchored gate crossing, western exit and actual travel to L41. The earned L41 arrival contains the legitimately collected advanced runes. Continuing L41/L44 in a chained diagnostic; final fresh continuity remains pending.- The earned L41 chain reached point 160, then orbited an unobstructed five-unit goal at about ten units instead of arriving. The existing short-stride helper applied only to explicit two/four-unit detours. It now also covers ordinary grounded arrival radii up to eight units, while flight and wider-radius movement stay as before. Replaying the same earned L41 arrival; this was a controller timeout, not a claimed game/collision failure.### Loop 13 - original L41 timed lift, not a collision defect
- The tight-arrival replay passed the previously orbiting point and the fire gallery with an actual owned Frost Coat cast, then waited against the north face of lowered lift 271. Source activity 6 raises over four seconds, holds eight, lowers over four and unlocks after twenty. The reported 246-unit wall is the correct height difference after lowering.
- The route now physically leaves west, waits read-only for saved variable 6 to clear (the diagnostic block counter is not the lock), verifies the floor at -256, reenters to trigger a new cycle, waits for floor 0 and immediately crosses north to (1856,5320). Optional casts and healing are deferred only during boarding/crossing. Frost Coat renewal and its optional-control mana reserve now cover all L41, because generated fire guards follow beyond the gallery. No scripts or timers are changed.- Expanding the L41 ward changed timing enough to expose a separate current-strip steering failure before the lift: point 140 drifted into sector 355 at (3117,-758). Its (-0.38,-0.38) current cancels the X component of direct goal steering, exactly matching the logged pending input. Checking an ordinary source-clear jump across the narrow strip; the lift change is compiled but has not yet reached runtime acceptance.- Source rules provide a better existing tactic than jumping: owned Cleric Water Walk 21 costs 500 mana for 120 seconds. It raises the player to the water surface and suppresses all currents in the timed route. Added actual keypad casting after normal health/mana preparation and before pressing the switch. The timed gate remains unchanged. Optional casts/healing yield during the short sprint; wide safe bends use 12-unit arrival, while the sharp (3320,-720) corner keeps a two-unit arrival. The geometry audit confirms standing headroom at the open gate and preserves the closed-gate obstruction.- The Water Walk/timed-sequence candidate passed L41 and L44 in one chained process: actual fountain, timed gate, timed lift, all three required Skeleton guards, Elymas defeat/notes, original plates/key/doors and the 35-gold/200,000-XP Town turn-in. Evidence: ReviewArtifacts/Loop13-Temple-earned-route-verification.json. This is earned-state diagnostic proof; the whole-campaign fresh run is still pending.
- Lost City preflight then found L74 door 111 closes during the required Knight fight. The controller now walks back within range and uses E again after the actual defeat. The source door timer is unchanged. Replaying the actual L74 arrival with the wand-shot review flag enabled.- Lost City replay now passes the Knight fight, reopened door and switch. It then stops at a different tight stair corner near (-1345,737), where the goal is nearly tangent to a 24-unit source step. Checking a wider source-clear bend rather than changing collision or accepting an unreached objective.- Source geometry clarifies the L74 corner: the original waypoint clips a floor-48 triangle before reaching the intended floor-24 diamond, exceeding the Priest's grounded native step. A simple westward shift would still be inside the raised triangle, so that candidate was rejected. Checking the proper stair approach or a source-clear floor-zero route; production step height remains unchanged.- Checked L74 stair candidate now uses the actual intermediate floor-24 approach via (-1344,680), (-1312,800), (-1312,1056), (-1440,1136), then the original (-1425,1249). Explicit two-unit arrivals keep the minimum 14.429-unit static clearance beyond the 10-unit capsule plus arrival envelope. Rebuilding and replaying the earned L74 arrival; dynamic encounter/runtime acceptance remains required.- L74's corrected stair route passed and traveled into L73. That replay defeated the required Legionaries, collected all three original flight potions, completed the plates, and returned through the timed doors. It then took 9,800 damage from the rolling boulder: source 10,000 normal damage after armor. The potion still had 8.61 seconds remaining, so native flight Walk speed 600 caught the eastbound boulder moving 210; ordinary ground speed is 190.
- Added a normal FlightEnded wait at the already reached safe return-wing point (-3329,1328), before the boulder lane. It waits for actual expiry and grounded movement; no effect or speed is changed. Replaying the actual all-potions checkpoint, then requiring the existing phase wait, lane crossing, recovery route, real wand shot and Town return.- The new wait verified real flight expiry and grounded movement, but the next replay still died to the boulder during a later Legionary fight. The flight-speed issue was only part of the problem: combat and breadcrumb return drifted back into the 70-unit rail contact band. Adding read-only per-second player/rail position and speed traces before choosing the next tactic; no hazard or collision changes.- The rail trace confirms one moving placed boulder at speed 210, two dormant pool actors, and player ground limit 190. The later fight retreats from safe Y855 into Y763 while the boulder wraps and returns. Added a named-review movement check on the final combined forward/back/strafe vector: do not approach an active rail's radius plus capsule plus 16-unit margin during combat. Moving away remains allowed, and normal attacks/heals continue. This changes only controller inputs, not NPC behavior or hazards. Current L73 has identity level origin; source rail coordinates and actor positions therefore agree.- The hazard-aware combat replay completed the L73 lane, recovery teleporter/sector, original return doors and actual travel to L72. It then died to Apollo's 2,000 raw fire missile (2,450 after Priest vulnerability/armor) while approaching the Wand portal, after spending five genuine healing potions. Extended ordinary owned Frost Coat use to L72; this retains native fire rules and actual spell cost/expiry. Replaying the earned L72 arrival with the actual wand-shot requirement enabled.- Lost City earned-state diagnostics now pass through the actual 75-gold, zero-XP turn-in. The L72 replay casts owned Frost Coat, lowers the hidden floor, takes the real portal, collects the Wand and deals the required 1,000 damage to Apollo from 637.2 horizontal units. Evidence: ReviewArtifacts/Loop13-LostCity-earned-route-verification.json. This is successive diagnostic proof, not a fresh continuous campaign.
- Preserved the already proven early-quest control cadence: the new per-target three-second Confuse limit applies to Undead/Temple, while Church and Elmore retain their previous global cadence. The rail safety calculation now mirrors the native rail actor's level-origin translation. Starting Destruction from the actual newly earned Town 5 result, including real Store purchases/sales and retained supplies.### Loop 13 - actual Destruction supply budget
- The earned Town 5 preflight had 7,916 copper after the normal spare steel-mace sale, versus 8,100 for nine Invisibility and two Electric Attack scrolls. No cure items remained to sell. Three earned Greater Healing potions were still carried.
- The controller may now sell surplus Greater Healing potions through the existing normal Store transaction, stopping at the verified one-potion Destruction reserve. Two 100-copper resales cover this actual shortfall. Item counts and real wallet growth are asserted; no prices, money, items or stock tiers are changed. Replaying the same earned Town 5 alias.- Destruction now funds supplies through actual resales and passes L32's initial concealment, required Bad Knight, exposed switch approach and first Wizard. The next required Wizard remains at full health behind the source CB03 box at (788,884); player (808,884) cannot swing or advance through it. This is the previously audited prop, now reproduced in combat rather than an ordinary Walk. Checking a clear normal approach before that mandatory fight.- The cabinet approach passed the required L32 Wizard and the rest of L32, then the earned chain completed L71 and reached L70. L70 arrived with low mana after real healing costs, entered lava without enough mana to cast Lavawalk, and died at the first Archer.
- L70 now prepares behind its entry door: normal Rejuvenate to 3,500 health, mana recovery to 4,000, the owned Cleric Lavawalk 215 cast, then normal concealment refresh before moving into the passage. Source spell cost (1,500), duration (30 seconds), mana regeneration, hazard damage and door rules are unchanged. Replaying the actual L70 arrival.- L70's first protected crossing passed, but the longer return exposed renewal starvation: repeated 1,000-mana healing left less than the 1,500 required for Lavawalk, and later terrain ticks defeated the player. The named L70 controller now reserves mana before Rejuvenate and restores mana before arrival healing. The existing lava helper renews the actual spell within five seconds of expiry while on lava, using normal 215 inputs with casting-cost headroom. No duration, damage or regeneration changes.- The reserve candidate reached farther but the latest fatal hit is explicitly a 600-raw fire missile from L70 Thing 82, increased to 735 by Priest weakness/armor; it was not a lava tick. Added owned Frost Coat to the remaining fire-heavy L70/L61/L40 routes and increased L70's normal entry mana target to 6,000. Healing now leaves enough reserve for both source protection costs. All damage, vulnerabilities and spell rules remain unchanged. This correction distinguishes the actual latest missile failure from the earlier unprotected-lava failure.- The fire-protected replay reproduced an input-interruption bug during the upper-hall jump: the ward helper stopped forward/jump momentum to cast. Protective casts now wait until the nonflying player lands; active flight casting remains allowed. L70's entry mana rest now targets the actual character maximum using a new zero-target full-rest convention, while every existing positive ManaAtLeast threshold remains unchanged. Replaying the same earned arrival.- The jump still timed out after deferring ward casts, exposing the underlying controller error: short-stride Stop also ran while falling and cancelled upward velocity near the landing goal. Restricted it to actual grounded movement. L70 joins the existing one-second grounded normal-jump retry policy used by L61/L71/L153; no extra jump power or airborne boost is introduced. The same earned L70 arrival is under replay again.- Replayed Town 5 with a better legitimate sale order: the unused previous flying potion plus surplus healing fund supplies while retaining the steel mace. L40 still collects and uses its own original flying potion before equipping its authored amulet. Positive item counts and real proceeds remain asserted.
- The new L70 replay activated source activity 1, but the second jump demanded an XY point inside the Mighty Hunter's moving radius-30 body. Source sector 4 at the first landing is floor 48; entering trigger sector 1 is only a 16-unit rise. Removed only that extra central jump and retained the actual TouchSector 1 and ceiling 53 checks. This verifies the true trigger at an accessible rim instead of requiring an occupied navigation point.
- Frost Coat now preserves the Lavawalk casting reserve while actually over lava, so the secondary fire ward cannot spend the funds needed for terrain immunity. Replaying the actual new L70 arrival with the retained steel mace.### Loop 13 - L70 passed, L61 pursuit correction
- The actual L70 replay now completes the trigger, both switch loops, original stair/lift route, source gates and exit to L61 with the retained steel mace. The next failure was L61's controller choosing a nearby Griffon duel after carried concealment expired, despite no mandatory Griffon kill in that route.
- Actual save inspection confirms L61 has one reserved final scroll, no healing/flight/cure potions, and its real equipped cloth set; runes are inventory-owned and unsellable. No new cloak pickups exist in L70/L61/L40. No supplies were granted or inferred from price alone.
- Named L61 automation now continues the authored route using normal owned Confuse on acquired visible pursuing Griffons, with the same three-second target cooldown. It does not pursue optional nearby Griffons; actual blocking capsules still use existing collision/detour/combat handling. Source Griffons fly at 131.25 versus player ground speed 190. Removed the unnecessary fire-ward upkeep in this Griffon-only map. Required objectives, enemies and collision remain active.### Loop 13 - earn the original anti-flight rune
- L61's running/Confuse replay reached the pressure plate, then the flying pursuer caught up during the script wait. The original counter is Cleric Earthbind 637, which requires actual Rune 7. Census confirms the only preceding Rune 7 placement is L60 Thing 244, not a later L61 supply or merchant-resale workaround.
- Added the checked original L60 side branch through unlocked door 209, normal Lavawalk across room 215, and actual Rune 315 pickup in dry room 222, then the same return path with normal door reopening. Minimum source wall clearance is 23.283 units. No enemy occupies this branch. Rune 7 remains unsellable/owned normally.
- Forest control now uses normal Earthbind inputs when runes 6/3/7 and mana are actually available, observes actual grounding duration, and avoids recasting on already grounded targets. Control also covers required plate/gate waits; ordinary Confuse remains the fallback. A new isolated profile copies the actual earned L60 arrival, then replays each intervening quest normally to carry Rune 7 forward. Existing diagnostic profiles remain unchanged for provenance; these continuations still are not fresh campaign proof.- The new earned L60 replay passed the complete original Rune 7 branch, including Lavawalk, door 209, actual Rune 315 pickup and ordinary 20-gold quest 1 turn-in. It is now replaying Elmore, Undead, Temple and Lost City normally before testing the grounded Griffon route. No rune or progression ledger was injected.- The replay caught and corrected a controller rune-entry regression: Unreal FString::StartsWith returns false for an empty prefix. The generic pattern code therefore needed an explicit empty-word case before entering the first rune. Elmore's new melee death occurred with no control casts; this was a bot-input bug, not a game-rule change. Rebuilding and replaying the actual L64 arrival before the remaining earned quest chains.- Elmore completed normally with Rune 7 after the empty-rune fix. The subsequent Undead replay died in an early clustered Bronze Knight fight after its earned healing stock was exhausted. Reused the existing source-valid optional Confuse tactic for early Undead guards and door/plate waits; Exiguus's separate target priorities remain unchanged. This is controller tactics, not reduced damage or extra supplies. Replaying the actual L231 arrival, then the remaining quest chains.- Early Undead control passed L231. L75's next timeout was traced to the nominal diagonal itself clipping a liquid depression with a 50-unit exit lip. Replaced it with checked dry-floor anchors (640,640) and (600,400), then the original (415,302). The replay passed L75 and L10 and reached L12; actual Exiguus/Orb/portal checks remain required.- The new L12 replay exposed a second column on its nominal approach. Added the checked south anchor (-3520,3600): both legs clear source solids by at least 48 units and use ordinary 16-unit steps. The earned Rune 7 progression then passed actual Exiguus defeat, Orb/portal escape and the 50-gold, zero-XP Undead turn-in. Continuing Temple, Lost City and Destruction with all nine collected Cleric runes.
### Loop 13 - L52 timed gate diagnostic
- Static east-side gate anchors clear the source geometry, but the two original Bad Knights approach through the opening and block it. Source inspection confirms they begin south of gate 94 and cannot fit its first two plate heights. The review now opens the real gate, fights both guards normally from the north approach, waits for the original reset, then repeats all three plates before its timed crossing. No enemy, collision, damage, timer or player supply changes.
- The prior crossing attempts failed and do not count as continuity proof. The new earned Rune 7 profile remains a diagnostic continuation; Loop 13 is open pending a fresh seven-quest process and matching final reload.
- L52's new ordinary knight fights and repeated three-plate puzzle passed. L41 then exposed a navigation-only timeout: a checked enemy detour entered its next original portal before reaching the approach anchor. The review now recognizes the actual portal destination at the same six-unit tolerance as its following Teleport check; it does not activate or skip the portal. Also retained admitted physical blockers across combat breadcrumbs, with normal visibility/range and reset on objective changes.
- Temple completed with the earned Rune 7, including the normal 35-gold/200,000-XP turn-in. Lost City then reached L73's recovery approach but its combat retrace demanded an intermediate grounded step-up Z 8.47 units above the settled floor, despite already matching XY. Breadcrumb arrival now accepts the actual movement component's normal step height; it moves no actor and changes no original objective.
- L73 passed the recovery approach and full return after the grounded breadcrumb correction. L72 reached its real wand-chamber portal but died to an Apollo missile with fewer than 980 HP after its carried healing ran out. Its flight controller had no Rejuvenate fallback despite available earned mana. Added normal Priest healing below 2,800 HP after potions are exhausted, preserving 2,200 mana for the wand and ward. No extra potion or protection is granted.
- The L72 healing-only replay still stalled while fighting a flying Apollo. Source audit confirms Apollo type 1010 is genuinely flying and has no Earthbind immunity; it is not a mandatory kill. The earned Rune 7 counter now also applies normal 637 to acquired, visible nearby L72 Apollos, observes their real grounded duration, and leaves original wand-shot verification unchanged. Flight healing now stops stale combat steering while entering runes.
- The next L72 trace showed only one melee hit before the player drifted west into a wall during healing readiness. Corrected that flight-input ownership: opening/equipping a healing dose now clears stale combat movement before returning to normal route steering. Added a once-per-creature read-only grounding measurement so future evidence distinguishes a real Earthbind effect from merely launching a spell.
- Correction after reading the complete L72 log: source activity 202 had already teleported the Priest into sector 322 before Fly point 30 completed. The later fighting, drift and damage occurred while the bot tried to reach its old-world approach point, not proof of a required Apollo fight. Replaced the specific L41 workaround with general adjacent Walk/Fly portal-arrival recognition at the original six-unit destination tolerance. The next Teleport check remains mandatory. No high-air route change was needed. This supersedes the earlier blocker diagnosis.
- L72 now passes the actual portal, positive measured Apollo grounding, original wand pickup, 1,000-damage shot and 75-gold turn-in. The new earned Destruction attempt then died in L32 to a 1,000-raw missile after invisibility renewal. Invisibility does not erase previously launched missiles. Added L32 to the same normal owned Frost Coat tactic already used in later fire-heavy maps; damage, source weaknesses and missile behavior remain unchanged.

### Loop 13 - fresh attempt 18 and Forest preflight
- Attempt 18 failed in L30 and remains archived as a failure. Its controller selected an Elf Archer 840 units away, then retraced more than 400 exposed breadcrumbs while draining healing mana. L30 now uses the same 150-unit close-interceptor limit as the other named maps. Safe rejoining of the same pending waypoint keeps full capsule, endpoint and dense ground checks without an arbitrary 256-unit length cap.
- The fire-protected Destruction replay passed L32, L71 and L70, reaching L61. Generator 1's attacker is another original Griffon, not an omitted creature family. The recorded Earthbind attempt fizzled; no positive effect was observed. Forest control now starts at visible acquired range up to 1,000 units, retries unsuccessful casts sooner, and covers normal entrance mana recovery. The Priest rests to actual maximum mana before and after entry healing. No mana, spell success, enemy or terrain changes are supplied.
- Source S40 activities 6 and 7 raise the small lifts for two seconds and immediately reverse, with no upper hold. The failed player was already on the west lift. Removed the fragile instantaneous Floor=840 waits and retained normal walking into the actual 840-unit landing sectors 18/19, now explicitly checked with TouchSector. Existing collision and 44-unit step height determine when the player can leave the rising lift. Scripts and timings are unchanged.
- L40 passed both timed landings, original flight supplies and equipped amulet, the reserved final concealment, Orb and Key 4, final switch and real 100-gold/350,000-XP Town turn-in. Later-quest diagnostic coverage is now complete, with measured real Earthbind effects. These separate continuations are archived as preflight only. The next full run starts from an empty profile and must pass before Loop 13 closes.
- Fresh attempt 19 reached L30's lower rooms, then failed while fighting optional Druids with depleted healing mana. Extended the existing normal starter-rune Confuse path to L30 Elf Archers and Druids. Control is cast from the current position against acquired visible targets within the existing 400-unit spell scan; the 150-unit pursuit cap remains. Old combat paths are discarded only through the fully checked same-goal rejoin. Required initial Guardian and source exit checks are unchanged.

### Loop 13 - status review after prolonged retries
- The user asked whether roughly nine hours of work had become a loop. It was not one long campaign run: twenty fresh attempts have failed, and too much time has been spent repairing the automated player's navigation and tactics. Earlier candidates reached three quests / 18 maps continuously; later earned-state diagnostics cover the remaining routes, but these do not establish a fresh campaign pass.
- Attempt 20 finished naturally with a timeout while alive in L30 at Slice point 76, unable to reach (20,816) from (67.420,769.031). It completed no quest. No further automatic retry is queued. The latest source checkpoint is 228c8ce4; Loop 13 remains open. The actual final same-build reload and rendered proof have not run.
- Current game/build/test processes were checked after the failure: none remain active. The last regression suite passed all 241 tests before the final private L30 controller adjustment; that adjustment compiled as a Game candidate, but it did not solve the fresh-run navigation blocker. A focused controller review is needed before another expensive whole-campaign attempt.

### Design clarification - repeatable quests and backtracking
- The user confirmed that repeating quests, including returning to earlier quests after advancing, is intended progression. Authored quest rewards/resources and XP support preparation, with earned gold and Store purchases usually central. The campaign must not assume exactly one forward-only run of each quest.
- Recorded the design in PLAN.md and revised Loop 13 requirements to permit legitimate repeats, backtracking and shopping with one character. Added open verification for quest availability/reset/reward rules and preserved the distinction between a newly earned completion reward and duplicate payment from redisplaying or reloading a result.
- Added an open controller/observer update: retain complete actual quest/map/reward/purchase history and verify coverage rather than an exact fixed-order 30-entry sequence. No gameplay or automation code was changed, no implementation is newly claimed, and no campaign attempt was launched. Loop 13 remains open for later work.

### Design guidance - L12 Exiguus priority and retries
- The user explained the intended tactic: kill Exiguus before too many Skeletons accumulate and stay on him despite random movement. Repeating this fight/story section is common. Recorded this beside quest replay design, plus a focused future test for sustained boss targeting, reacquisition, summon pressure and normal retry rules.
- This clarifies player strategy and test expectations; no AI, summoning, damage, navigation or retry implementation was changed, and no game/test process was launched.

### Bounded L12 review - passed and stopped
- User requested L12 only, with at most five attempts, then a stop and review. Attempt 1 passed in 63.14 seconds of wall time from an isolated byte-identical copy of the actual earned L12 arrival checkpoint. The runner reserves/counts every launch, caps at five, limits each process to five minutes and refuses further attempts after success.
- Existing native executable only: no gameplay or controller edits. Actual Exiguus health samples declined 10000 -> 9118 -> 7910 -> 6564 -> 5186 -> 3882 -> 2244 -> 1236 -> defeat. The Priest used the carried iron mace, two Greater Healing doses and three normal Insulate casts. Two Electric Skeleton blockers were defeated before the sustained boss finish and one afterward; this is not proof of an optimal boss-rush controller.
- Verified Orb 955 collection, original chamber portal/level exit and the real 50-gold, zero-XP Undead turn-in. Original L12 arrival hash and all four protected original save hashes remain unchanged. Evidence and the exact bounded runner are archived in ReviewArtifacts/L12-Focused-20261205. This resumed level test is not fresh campaign proof or validation of repeated quest rewards.
- Stopped after success with no further attempts queued and no owned game/build/test processes active. Loop 13 and its broader automation/replay-design work remain open.

### Earlier-quest replay and Store verification in progress
- User authorized the proposed earlier-quest replay, reward/reset checks, Store purchases and independent save reload, followed by bounded L30 work rather than another full campaign run. Production already allows Andrew after Undead and resets only Andrew's map snapshots; the campaign test's prior-result restriction was artificial.
- Added focused observation of the real earned Undead-return Priest replaying Andrew through L25/L20/L60, fresh pickups/enemies, preserved identity/bank/Store tier/unrelated worlds, newly earned necklace and exact repeated 20-gold reward. Added original Store purchase/reload checks in a separate review module. No production progression or combat rules changed.
- Campaign provenance now supports per-run repeated quests and source map order, actual objective ownership and source reward deltas, retaining strict final witness/hash checks. Separate negative regressions cover reordered maps, forged rewards and missing objectives. A global audit of every Town transaction is still separate; the focused Store test will verify its actual purchase cost and ownership.
- A separate staged package preserves the executable used by the successful L12 replay. Current work is compiling the new review tools; no new full campaign attempt has been launched.

### Earlier quest replay, Store and reload passed
- Actual earned Undead-return Priest (XP 300455, wallet 5116, bank 0, Store tier 4) replayed Andrew through L25/L20/L60 after fixing the test controller's pending-travel guard. Fresh L25 restored one consumed pickup and one defeated enemy. Only Andrew's three archives reset; character/belongings, bank, Store tier and unrelated worlds persisted.
- A new necklace was collected and consumed. Replay combat earned 1471 XP; the turn-in itself correctly awarded zero XP and 2000 copper, wallet 5116 -> 7116. The original rendered Store then sold one Healing 800 and one Mana 362 for 150 copper each, wallet 6816. Independent same-executable/Paks reload restored exact purchase ownership, auxiliary data, bags, equipment, quest and archived worlds without an extra reward. Both rendered screenshots were inspected.
- Game and Editor builds passed; all 242 WAD tests passed, including the new repeated-run provenance regression. The final pending-travel correction and bounded L30 diagnostic mode compiled in the Game build after that Editor build; their final Editor compilation remains to be completed with the bounded L30 work. Evidence: ReviewArtifacts/QuestReplay-20261205-02. No production quest/combat rules or original saves were changed, and no full campaign was launched.
- Source-tree dirty state at launch is explicitly recorded with candidate source hashes; the earlier failed launch remains archived. The successful L12 executable was preserved in its prior stage. The full controller's automatic resource policy/global transaction ledger remain open; the observer now admits source-valid repeated runs without exact-visit-count assumptions.

### Focused L30 corner repair
- The actual Fresh20 post-switch checkpoint is available, so the focused test can resume its remaining L30 route without replaying the campaign or supplying stats/items. Added a diagnostic mode that validates the saved identity, active quest, raised gate 129 and floor 176, resumes immediately after the existing checkpoint action, and stops at the original L301 arrival with carried-state checks intact.
- Source geometry confirms the failed diagonal from (67.420,769.031) to (20,816) clips corner (56,784) with only 2.60 units clearance against the 10-unit capsule. Added normal Walk(20,752) before the original target: checked intended-leg clearances 47.96 and 36 units; even recovery from the stopped position clears by 17.95. Floor rises remain within the existing 44-unit step limit. No collision, terrain or enemy changes. This focused branch will use at most five launches and stop on success.

### Focused L30 passed; round complete and stopped
- Attempt 1 of at most five passed in 26.87 seconds of wall time. It loaded the actual Fresh20 post-switch checkpoint at (12.18,504.43,-0.85), HP1437/2200, MP2941/3500, XP774. Normal movement with the checked corner bend reached the real L301 start (3440,2944); exact carried state survived travel, final HP2200/MP3500/XP774. No supplied state, actor repositioning, collision/AI/stat changes or full-campaign continuation. Stopped after success; no further attempts queued.
- Final Game and Editor builds passed. All 242 WAD regressions passed, including repeated-run objective/reward/map-order provenance. All four protected original saves and both focused source checkpoints remain unchanged; the earlier successful L12 executable and separate replay/Store executable were preserved. No owned game/build/test process remains active.
- PLAN.md records the actual earlier-quest replay, original Store purchases/reload and focused L30 successes. It also retains open scope: full campaign proof, automatic resource-preparation policy, global Town transaction ledger and the full observer's normal defeat/revival retry policy. The strict current fresh observer still refuses death; that is not a claim about the intended game's required first-attempt success.

### Bounded preparation-and-retry test in progress
- User authorized connecting harder-quest preparation, earlier-quest rewards, shopping and resumption with one character. The source-backed test uses the actual earned Lost City return (same named Priest, level 7, XP 586473, wallet 7716, bank 0, Store tier 6), consistently within one isolated branch. This is explicitly a different earned baseline from the prior tier-4 shopping branch, not an injected advancement or a fresh campaign.
- Established Destruction route target: nine Invisibility scrolls at 800 and two Electric Attack scrolls at 450 = 8100 copper; healing and melee gear are already owned. Cash is short by 384 while retaining existing supplies. Selling surplus is an alternative, not a requirement to replay. A pure policy caps earlier-quest replays at three and stops for locked stock, missing prerequisites, failed/no-progress loops or invalid arithmetic. The tier-4 character cannot buy Invisibility at all; earning more gold there cannot solve that unlock.
- The actual original Escape abort action is not implemented natively, and L32 has no entrance Town backlink. Therefore this test probes/refuses unaffordable preparation in Town, replays Andrew normally, completes shopping, then starts L32 through the original quest controls and stops. It does not pretend to abort an actual dungeon attempt.
- A separate package will preserve the prior successful executables. No new full campaign run is authorized or queued.

### Bounded preparation diagnostics
- Original Store probe passed: 7650 copper spent normally, wallet 66, and the final 450-copper purchase refused atomically. Preparation-01 stopped during setup without launching a game. Preparation-02 launched Andrew once but its observer attempted a save before normal landing; the observer now waits for grounding as the route controller already does.
- Preparation-03 completed Andrew through L25/L20/L60, paid exactly 2000 copper (66 -> 2066), earned 4900 combat XP and retained all ten preparation scrolls. Its next-process check refused a valid combat-held sword because it assumed an empty mouse hand. Fixing the test to stow through original UI with exact ownership checks; no gameplay/save guard relaxed. Total earlier-quest launches so far: two; any final fresh verification is capped at one additional launch.
- Editor/Game builds passed and all 243 WAD automation tests passed; final targeted preparation-policy regression also passed. These diagnostics do not complete the full campaign.

### Bounded preparation passed; stopped for review
- Final Preparation-20261206-04 passed all four phases with one unchanged executable/content set: original Store partial purchases and atomic refusal, actual Andrew replay L25/L20/L60, final original Store purchase and normal L32 launch, then independent L32 reload. Wallet 7716 -> 66 -> 2066 -> 1616; nine Invisibility and two Electric Attack scrolls carried into Destruction. Andrew's new necklace was consumed for exactly 2000 copper and zero quest XP; actual combat earned 4900 XP.
- Test-driver corrections preserve normal production guards: wait for the initial landing; stow the actual combat-held Steel sword through original Store bag clicks while checking all other placements/metadata/equipment; expect only S32 activity 0's exact authored journal page 603 on arrival. A copied-return diagnostic checked these handoffs without another earlier-quest replay. No injected funds/items/XP, pawn placement, combat-rule or save-guard changes.
- Round launch accounting: setup01 launched no game; 02 launched Andrew but stopped at the premature witness; 03 completed Andrew but exposed the held-sword precondition; final04 completed the whole bounded sequence. Total earlier-quest launches three, within the cap; final04 runner was explicitly limited to one additional launch. Handoff-only checks launched no earlier quest. No further gameplay run queued.
- Final Game and Editor builds succeeded; all 243 WAD automation tests passed, zero failures. Both rendered Store captures inspected. The actual source checkpoint, four protected original saves, candidate source files and prior successful executables were checked unchanged; final phases used frozen executable/Paks hashes. Evidence: ReviewArtifacts/Preparation-20261206-04/Review.json.
- PLAN.md marks only the bounded preparation check complete. Full campaign integration, global Town purchase/sale/bank ledger, other-class checks, normal defeat/revival retry policy and original Escape quest abort remain open. This is Town preflight followed by prepared L32 entry/reload, not an actual dungeon abort or complete Destruction/campaign proof. Owned game/build/test processes have stopped.

### Campaign policy integration in progress
- User authorized automatic destination preparation, global Town transaction auditing, normal bounded defeat/recovery and one fresh bounded campaign attempt. Parallel agents added source-priced missing-only Store/Bank preparation, opt-in per-GameInstance Town ledger, and bounded source-supported Space/recovery policy with targeted tests. Root is integrating the normal controller and independent observer; no campaign attempt has started.
- Preparation targets the selected quest, retains an adequate owned melee weapon, uses real bank withdrawals before a capped earlier Andrew replay, and avoids spending all spare gold on healing. Source-valid replay rewards and carried-state checks remain required. No grants or original-save edits.
- Recovery retains the same changed world and pending objective. A recorded ground path may support returning to actual drops and restoring original equipment; flight/teleport/unsupported paths and repeated no-progress failures stop explicitly. Fresh provenance schema3 adds actual Town transaction and independent defeat/revival evidence. Build integration checks are underway.

### Campaign policy milestone verified
- Destination preparation and the global opt-in Store/Bank ledger are integrated; original-UI earned-save checks passed again on the final executable. Seven platinum coins were deposited and automatically withdrawn, preserving the real 384-copper shortage. The funded Andrew return automatically prepared target quest 6 despite ResultQuest 1, bought only the missing 450-copper scroll and retained 1616 cash. No earlier quest launched for these focused checks.
- Final Game/Editor builds succeeded and all 252 WAD tests passed. New real-actor recovery test uses ordinary Space/E and preserves accessory 407, and its audit survives a same-GameInstance world change. Independent observer/restart keeps actual defeat edges, checks strict Store/Bank money deltas and preserves exact legacy discovery initialization. Source save hashes remain unchanged.
- Initial test diagnostics corrected a self-add fixture assertion, source-supported legacy identification initialization, and the fixture's six automatic Cleric rune owners. No production gameplay rules relaxed. Evidence: ReviewArtifacts/CampaignPolicies-20261206-03. Other-class complete routes, paid Inn recording and unsupported flight/teleport/drop-recovery paths remain explicit followups.
- Next is exactly one fresh packaged campaign attempt, maximum 20 minutes, with no copied saves or automatic fresh retry. The code milestone will be committed/pushed before launch; Loop 13 remains open until actual campaign/reload completion.

### Fresh campaign attempt started
- Exactly one empty-profile packaged attempt, Loop13-Policies-20261206-01, is running from committed fe0c636f with a 20-minute process cap. No copied save or fresh retry is queued. Current actual sequence: 30, 301, 531; 0 quest returns, 4 recorded Town transaction attempts. The prior L30 corner has been passed and L531 reached. Runtime sound remains muted.

### One fresh campaign attempt completed; stopped at L22
- Code milestone fe0c636f was committed and pushed before the sole fresh attempt. Both builds, all 252 regressions and final original-UI Bank/Store checks passed. Loop13-Policies-20261206-01 started empty and reached L30 -> L301 -> L531 -> L31 -> L22, passing the prior L30 corner. It completed zero quest returns and had zero defeats. Four actual original Town actions were recorded: sale of 351 for 166 copper, then three 362 purchases at 150 each (wallet 400 -> 116). No ledger inconsistency was reported.
- The attempt ended alive with 2590 health at L22 point 71, actor (-1632.019, 2405.681, 325.150), target (-1632, 2448), sector 35. Journal count 0, gate 193 closed 280/280 and activity 1 untriggered are expected at this earlier point. The existing no-progress guard stopped the process; no extra fresh attempt or continuation was launched.
- Read-only source/log analysis strongly identifies timed door 101: its slab begins y = 2416 and the radius 10 capsule stops 0.319 units short. Point 70 opened it at 16:52:53, then point 71 restored mana until 16:53:19; the original door hold is only 2 seconds. The final live ceiling/sweep was not captured, so the next bounded namedquestl22 diagnostic should confirm those before changing the controller. Use normal E reopening or rest before opening, preserving original geometry/encounters.
- Archived the exact earned NativeWadNamedL22Review checkpoint plus its canonical character/roster, SHA256 hashes, full filtered trace and blocker summary under ReviewArtifacts/Loop13-Policies-20261206-01. Executable/content and four protected original saves remain unchanged. All owned game/build/test processes stopped; no background run is queued. Loop 13 remains open, including integrated preparation-requested replay/resume proof and final campaign/reload.

- Evidence publication correction: PowerShell extended string metadata inflated the first summary report and GitHub rejected that unpublished evidence commit. Rebuilt the report from plain scalar values, retaining exact errors in Blocker.log and checkpoint hashes. The unpublished evidence commit was amended; the earlier code milestone stayed unchanged.

### L22 timed-door crossing confirmed and repaired
- User authorized the focused follow-up. Added bounded namedquestl22crossing review mode: replay the archived actual L22 entry, declare a normal four-second pause after opening door 101, observe natural mana recovery/closure, and stop/save only when the real capsule sweep is blocked. A second process loads that exact generated closed-door checkpoint; it stops after the physical crossing at point 72. Two focused launches used, no fresh campaign launched.
- Live baseline confirmed ceiling 101 at 296 versus required headroom 354.106, source-level collision BoxComponent_165 at distance 0.308 and the ordinary E ray selecting door 101. This resolves the prior source/log-only diagnosis. The fixed continuation used five normal E attempts around a live Druid interruption, reached (-1632.661,2443.621,309.150), ceiling 384 and no blocking sweep. Actual combat earned XP 30600 -> 32179; health 2590 -> 2056. No stats, items, positions, geometry, enemies, door timers or puzzle rules were supplied or changed.
- The L22 walkthrough now reopens only an authored immediately preceding completed door when both physical level blockage and the normal E query match, with insufficient capsule headroom. Per-walk retries are capped at twelve and use the existing ordinary input handlers; an open inventory is closed first. Negative guard regressions reject creature/scenery hits, unrelated/nonadjacent/missing doors, occluded or out-of-range E queries and already adequate headroom.
- Game and Editor builds succeeded; all 253 WAD tests passed. Both phases used frozen identical executable/Paks; archived input and four protected original saves stayed unchanged. Preserved the actual blocked and crossed checkpoint/character/roster files and hashes under ReviewArtifacts/L22Crossing-20261206-01. Stopped after success; no gameplay run remains queued. PLAN.md marks this crossing complete, with the rest of L22/first-quest return and the current full campaign still open.

### Finishing earned L22 and returning the journal
- User authorized the remaining L22 route and first-quest Town Hall turn-in/reload. New namedquestl22finish mode validates the archived point-72 crossing (XP 32179, class 4, no journal, original unopened passage/exit and four prior archived maps) and changes only controller progress/timing. It keeps normal named combat and puzzle actions, with whole-campaign continuation disabled.
- Independent observer will verify journal 957 acquisition, original switch/once flags and gate/plate state, exact single-journal consumption for 1000 copper and zero quest XP, unchanged gear/auxiliary data/unrelated worlds, then normal result dismissal and a second-process full-save reload. Runtime builds/checks are in progress; no journey launched yet.

- First finish continuation collected the actual Journal and opened passage 15, then stalled at route point 127 before the exit plate. Preserved failed evidence in ReviewArtifacts/L22Finish-20261207-01. All 253 WAD tests passed. Source geometry audit identified a clear alternative walking approach squarely across the 32-unit plate step; trying that automation-only detour, with full collision diagnostics retained if it stalls. No geometry, encounter or puzzle rules changed.

- Second continuation's capsule probe identified NativeWadGuardian_13 / CollisionCylinder blocking the approach (not level geometry). It also exposed a stale incremental Game compile: the route edit made during compilation was absent despite a subsequent up-to-date report. This run is a diagnostic failure, not approach validation. The actual stalled checkpoint is preserved in ReviewArtifacts/L22Finish-20261207-02/Checkpoints. Will rebuild after all edits are finished and confirm route coordinates in the runtime log.

- Source-clear west approach replaces the blocked intermediate waypoints: (-1336,1680), (-1428,1640), (-1428,1552), (-1392,1552), then the original plate action. The three close approach points use two-unit normal walking acceptance. This avoids the observed body's corridor and keeps all authored plate/Journal/exit assertions. Game build forced to regenerate dependencies after final source edits; no concurrent C++ edits allowed during this build.

### L22 earned continuation complete - Journal returned to Town Hall
- Final continuation L22Finish-20261207-03 physically walked the verified west approach, collected the original Journal 957, operated switch/passage 15 and plate/exit gate 193, and returned through the authored exit. The actual Priest finishes level 3 with 39857 XP; the turn-in adds no XP, consumes exactly the Journal and awards 1000 copper (wallet 116 -> 1116). Unrelated inventory, equipment, accessories and four prior saved worlds remain intact.
- A separate rendered process loaded the independent pre-dismissal Town alias, deep-compared the full character and five archived worlds, dismissed the original result with Enter and resaved. Wallet stays 1116 and XP stays 39857; no duplicated reward. Reload.png inspected. Final Game and Editor Development builds succeed; all 253 WAD tests pass with zero failures. Protected original saves and the crossing source archive remain unchanged.
- Evidence/checkpoints: ReviewArtifacts/L22Finish-20261207-03. Earlier failed diagnostics are preserved separately. This round launched three scoped continuations, zero fresh campaigns, and no Andrew/next-quest route. The PLAN checkbox for earned L22 completion is complete; full campaign continuity and other open policy/class checks remain separate.

### Loop 13 resumed - integrated automatic preparation
- User authorized continuing Loop 13. First goal: exact earned Lost City Town5 character, automatic target-6 shortfall detection, ordinary Andrew replay, original reward/purchases, and normal L32 entry in one process, followed by independent reload. Previous focused tests used separate processes and do not satisfy this branch. Scoped mode shares the production campaign review controller and stops before L32 dungeon actions; no resource or position grants. One fresh full campaign attempt will follow a successful committed milestone, preserving any failed checkpoint for diagnosis.

- IntegratedPreparation-20261209-01 completed the native automatic branch: target6 deficit384, actual Andrew reward2000, eleven original Store purchases8100, wallet7716 ->9716 ->1616, ordinary L32 entry. Independent observer rejected the final journal-603 asset comparison, so this is preserved as a failed verifier attempt, not accepted milestone evidence. Checking the map-local imported journal identity against the global HUD catalog before rebuilding/repeating. No fresh campaign launched yet.

### Integrated automatic preparation complete
- IntegratedPreparation-20261209-02 passed both one-process journey and independent reload using the frozen candidate executable/content. Native target 6 preparation requested Andrew for 384 copper, replayed L25/L20/L60, consumed the new necklace for exactly 2000 copper and zero quest XP, then bought eleven missing source supplies for 8100 copper and entered original L32 with wallet 1616, nine Invisibility, two Electric Attack, retained Greater Healing and source journal 603. No grants, mid-journey reloads or dungeon aborts.
- The observer now compares journal 603 with the exact map-local T_NOTE0603 import, matching S32 activity 0 and the established commerce check, rather than the shared interface catalog's separate import. All unrelated archives, ordered ownership, transactions and active-world checkpoint passed independent verification. Six relevant proof saves and hashes archived; all 51 original source saves unchanged. This round used two bounded earned-state journey launches; the first verifier failure remains explicit.

- Final Game and Editor Development builds succeeded; all 253 WAD tests passed, zero failures. Candidate source hashes, frozen Paks and all protected original saves match. Integrated preparation checkbox completed. Committing this milestone before launching one bounded fresh campaign from a new empty profile using this exact executable/content.

### Fresh campaign attempt - Loop13-Fresh-20261209-01
- Integrated preparation milestone committed/pushed as ab443f92. Starting one new empty-profile packaged campaign with the frozen verified executable/content, muted fixed 60 Hz simulation and a 20-minute process cap. No prior save is copied in. Strict schema 3 observer requires all seven distinct quest successes, actual objectives/rewards, transaction and bounded-recovery provenance; separate same-build final reload will run only after explicit campaign success. A failure will be archived and investigated from its earned checkpoint rather than automatically restarting the campaign.

- Fresh attempt live progress: L30 -> L301 -> L531 -> L31 -> L22, zero defeats and no observer errors. First quest return still pending. Timed doors reopen with ordinary E after real recovery/combat interruptions; the full campaign is not yet complete.

### Fresh campaign stopped at a bounded recovery blocker
- Loop13-Fresh-20261209-01 reached L30/L301/L531/L31/L22 with schema 3 provenance, then was defeated at L22 point 71 (13 actual drops). Independent observer confirms normal Space revival in the same world, with no replacement gear. Breadcrumb recovery timed out after its declared 120 seconds at (-2565.174,-10.350,117.150), one capsule radius south of source door 134. Recovery retraces walking points without reopening timed doors; its original route had used E there. No completed quest return, no second fresh campaign launch.
- Archived filtered events, strict state and actual same-attempt L22 arrival/character/roster under ReviewArtifacts/Loop13-Fresh-20261209-01. The post-revival failed world was not checkpointed; the saved entry is explicitly not that final world. Next focused correction adds guarded ordinary E interaction for actually crossed doors during recovery, with negative guards and a real-door test. Campaign completion remains open.

- Focused recovery correction is in progress: record only actual A -> authored door -> different neighbor crossings during the alive ground trail; retain that evidence across normal revival. During retrace, bounded physical/E-ray/headroom probes may request normal E for the same known door, without advancing the breadcrumb or changing gameplay rules. Preserve the existing 120-second recovery cap. Added five-second breadcrumb diagnostics and normal-guard failure checkpointing so future stops retain the actual recovered world when saveable. No second fresh campaign has been launched.

### Focused recovery-door correction verified
- Controller records only actually crossed authored doors and uses bounded breadcrumb lookahead, real capsule contact in that same sector, normal E selection and insufficient headroom before requesting E. It never advances the pending breadcrumb to bypass a blockage. Inventory closes normally; per-door twelve-request/cooldown limits and the original two-minute total recovery cap remain. Non-level blockers, unrelated low level walls, unknown doors, adequate headroom and discontinuous/flying crossing histories do not qualify.
- Five new controlled tests pass. The translated source-door 134 fixture physically walks the original open door to establish history, uses an explicitly controlled closed-door setup, proves the one-unit immediate breadcrumb is clear while bounded recorded lookahead detects the slab, sends the production E binding, advances the native door cycle and walks the real capsule through it. This is a fixture, not claimed earned campaign progress. Native player/enemy/puzzle rules are unchanged.
- Final Game and Editor Development builds succeeded; all 258 WAD tests passed with zero failures. Candidate package is Saved/Builds/Loop13-RecoveryDoor-20261209/Windows; previous integrated-preparation/fresh-attempt package remains unchanged. Evidence: ReviewArtifacts/RecoveryDoor-20261209-01. Four protected original saves unchanged. No second fresh campaign launched; full earned drop recovery, continuous seven-quest completion and final strict reload remain open.
