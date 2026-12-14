# Paladin campaign verification checkpoint

Latest packaged attempt 05 completed Journal, Andrew, Elmore and Undead continuously, with two earned Andrew funding returns. Temple reached its original Elymas defeat, notes and Key 3, then exposed a timed return-gate crossing failure before its Town Hall turn-in. Corrected L44 replays 93 and 94 now both complete Temple for 35 gold and 200,000 XP, including reopening gate 68 after observed natural closure. They also verify controlled flight steering from earlier anchors after combat displacement. [L44 evidence](Paladin-L44-Return-Regression/README.md) preserves the earlier failed flight probes and both successful returns. All 294 tests and the updated Development Windows package build passed. The actual earned Town 4 result is continuing through Lost City and Destruction in a separate profile; a new empty-profile packaged run and its final reload remain required.

Earlier fresh-campaign status (December 14): the parent verification remains open. Packaged attempt 03 completed Journal, Andrew and Elmore, including two paid Andrew funding returns, then defeated Exiguus and collected his Orb before the L12 pickup return timed out. A focused replay from that actual owned-Orb failure now passes the original return and Town Hall reward through a checked stepping corridor. Packaged attempt 04 passed L31 again but exposed an overly strict healing reserve before Jugurtha: its last earned Greater Healing potion was held while the Paladin died. The corrected combat/detour selection used that potion and defeated Jugurtha in replay 89; a later twelve-fizzle Wolf Speed failure remains recorded. Replay 90 continued its actual Journal save and completed the ten-gold Town Hall return. All 294 WAD tests and the Development package build pass. These focused fixes are awaiting a new complete empty-profile run and same-build final reload; none of the failed attempts is counted as complete.

Focused evidence: [L31 return blocker](Paladin-L31-Return-Regression/README.md), [L12 stepping return](Paladin-L12-Step-Return-Regression/README.md), [Jugurtha emergency healing](Paladin-L22-Emergency-Regression/README.md). Original failed packaged attempts [02](Loop13-Paladin-Full-20261214-02/README.md), [03](Loop13-Paladin-Full-20261214-03/README.md), and [04](Loop13-Paladin-Full-20261214-04/README.md) retain their invocation and failure records.

Staged quest result (December 14): Journal, Andrew and Elmore have passed with earned Paladin checkpoints. The corrected L12 run Exiguus66 also defeated Exiguus with actual summoned enemies, collected the Orb of the Undead and returned it to Town Hall. A separate copy of the Priest's earned L12 save passed the same regression in PoolRegression02; the original Priest archive remains unchanged. All 293 WAD automation tests pass on the summon-lifecycle fix. Temple also passed: Temple70 supplied and traversed L51/L52; TempleReserve71 continued its actual L41 entrance checkpoint, passed the restored wizard waves and defeated Elymas for the original 35-gold / 200,000-XP Town Hall return. LostCityDoor73 completed Lost City for the original 75-gold return and carried the same character through L32, L71, L70 and L61 into L40. Destruction also passed: the funded character used its paid lava potions, retained both L40 concealment doses, collected the Orb and returned for the original 100 gold and 350,000 XP in Finale83. All seven quests now have earned-checkpoint verification. The final continuous empty-profile campaign and independent packaged reload remain open. These staged successes are not a full continuous campaign proof.

The successful lower return collected original Cure Poison 807 and Healing 800 from the southern L22 cache through E, recovered naturally there, and defeated two physical Ulfilas blockers with the owned longsword. It activated the original exit plate, reopened door 16, and completed the original Journal reward. No enemy stats or player resources were granted or changed. The earlier failed experiments below remain diagnostic history.

The completed Priest baseline is preserved in `ReviewArtifacts/Loop13-Fresh-20261211-18/`. Its invocation records source commit `05408eb6c7d42bc53b5d18830dc164e5fda617f3` and the packaged executable used for that campaign. Paladin experiments use new `Saved/Loop13-Paladin*/` profiles and separate logs. The two classes share a review controller. The packaged campaign script defaults to Priest and selects Paladin explicitly with `-CharacterClass Paladin`. Its reload phase checks that the class matches the original invocation.

On December 14, fresh Full22 crossed L30, L301, L531 and L31 and saved a fully recovered L22 entrance checkpoint. It exposed an unavailable-spell loop at L22's first door; the corrected ownership checks are now being tested from that actual earned checkpoint. The full campaign remains open.

The key combat fix was to stop treating an unavailable Rejuvenate attempt as a completed combat action. Previously a low-health Paladin with mana but without Rune 5 kept skipping its melee attacks. With the ownership check, the character defeated both L531 wolves and recovered in cleared cover. The input-release change alone did not fix that failure. Waiting at the initial L531 spawn was also unsafe and that experiment was removed.

L22's door preparation and poison recovery also tried unavailable Blood Shield/Rejuvenate. Those paths now check owned runes. All 287 WAD automation tests passed after those fixes and the selected-class Town identity checks. Later route additions have passed the Editor Development build and focused gameplay checks.

L31AllCures31 verified an authentic supply detour: E opened original door 50, the character defeated the room's original Druids, and E collected Greater Healing 801 at (2848,160) plus all three Reduce Poison 806 potions at (2888,152), (3042,-241), and (3004,-240). It uses natural recovery behind the closed door. That run reached level 3 and collected the Journal, then died at return waypoint 94 with poison 251. The controller had wasted all three weaker cures on mild L31 poison; the new recovery policy projects remaining source poison injury before consuming one. A regression test covers that waste and dangerous poisoning.

JournalCure32 collected original full cure 807 at (-1604,2064) before the Journal, but Jugurtha killed the character with melee afterward. The Paladin without Rune 5 now fights that poison group instead of inheriting the Priest's control-and-pass tactic. Jugurtha33 is testing that change. Town return and the remaining six quests remain unverified. Earlier Push experiments were discarded because they did not provide sufficient separation.

Speed17 first cleared L301 using the actually owned Wolf Speed spell. Its first cast fizzled and the second succeeded with source mana costs. The same character entered L531 and passed its arrival-state comparison. This earlier checkpoint arrived with 601 health and died early in the ravine. RavineCombat21 later crossed L531 after the combat fix but died from carried poison at L31; Full22 survived that poison and continued into L22. The source audit identifies L531's Banshee as a poison threat; its ordinary Druids are not poison attackers.

The current campaign runner can create and verify a named Paladin from an empty profile. The tested runs used Unreal Editor's standalone Development executable, muted, with fixed 60 Hz simulation and no renderer. All combat, travel, Store, inventory, and recovery rules were active.

The Paladin starts with four Cleric runes and an Iron Long Sword. It bought three basic healing potions with its starter purse and the proceeds of selling its original Identify All scroll. It used real potions for L30 recovery and cleared its Guardian and Druids. Successful L301 arrivals preserved level 2, 7,714 XP, 2,930 health, 2,890 mana, and the equipped longsword. That proved the first map and handoff.

| Review | Outcome |
| --- | --- |
| Editor04 | Entered L301 from L30. Correctly equipped the longsword, but a second legacy river fixture still expected a dagger and stopped the run. |
| Editor05 | Passed the L301 spawn checks and began the river route. Thing 300 killed the Paladin after it exhausted healing in L30. The death at that position failed the grounded recovery guard. |
| Editor06 | The attempted supply detour reached a one-sided wall. The three Greater Healing pickups are on the other side in sector 96 at Z144. This route was discarded. |
| Editor07 | A route that deferred farther archers reached the river approach, where the Paladin died. The subsequent gear-recovery run was also defeated. This combat-controller change was discarded. |

At the earlier Editor07 checkpoint, a survivable L301 route was still open; Full22 has since passed it. L20 Thing 113 is an original source for Cleric Rune 5. Its new conditional pickup route has yet to be tested with the Paladin. The existing Priest campaign and its archive remain the completed continuous campaign proof.

The Editor Development checkpoint builds and passes all 287 WAD automation tests.

Further river checks used new empty profiles with the same Paladin starting equipment and paid potion basket.

| Review | Outcome |
| --- | --- |
| Rest08 | Safe regeneration was refused where acquired shooters still had sightlines. The original Thing 300 defeat repeated. |
| Direct09 | Engaging only enemies within melee reach still ended in defeat. This tactic was removed. |
| Smite10 | Normal rune input cast Earth Smite, dealing with early river enemies before continuing to route waypoint 6 at (643, 512). A missile killed the character there. |
| Smite11 | Reserving Earth Smite for archers reached the raised exit bank. The character died at (9, -565) on the final approach. |
| Conserve12 | Natural regeneration behind L30's closed Guardian door preserved the potion previously spent on a roughly 273-point demonstration hit. The character reached the exit bank and died at (66, -430). |
| West13 | Turning west earlier after the jump also ended in missile defeat at (-196, -446). This waypoint change was removed. |

The retained controller changes conserve early healing and cast the owned Earth Smite spell against archers through normal input. The repeated failures identify incoming missiles on the final bank approach as the remaining L301 blocker. The current checkpoint does not complete the second-class campaign.

On December 13, three more isolated runs tested short lateral dodges, wider dodges, and a jump on the final bank. They ended in missile defeat at (-99, -773), (-144, -847), and (-72, -723), respectively. Those movement experiments were removed. The retained controller source is identical to checkpoint `36ca3c88`. The original Priest executable is present and its SHA-256 still matches its campaign invocation. The Priest campaign archive has no working-tree changes.
