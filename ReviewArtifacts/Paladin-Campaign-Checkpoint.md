# Paladin campaign verification checkpoint

The completed Priest baseline is preserved in `ReviewArtifacts/Loop13-Fresh-20261211-18/`. Its invocation records source commit `05408eb6c7d42bc53b5d18830dc164e5fda617f3` and the packaged executable used for that campaign. Paladin experiments use new `Saved/Loop13-Paladin*/` profiles and separate logs. The two classes share a review controller. The packaged campaign script defaults to Priest and selects Paladin explicitly with `-CharacterClass Paladin`. Its reload phase checks that the class matches the original invocation.

On December 14, Speed17 cleared L301 using the actually owned Wolf Speed spell. The first cast fizzled and the second succeeded with source mana costs. The same character entered L531 and passed its arrival-state comparison. It arrived with 601 health, then died early in the ravine. The next investigation covers held movement during the entrance recovery. This advances the Paladin checkpoint to L531.

The current campaign runner can create and verify a named Paladin from an empty profile. The tested runs used Unreal Editor's standalone Development executable, muted, with fixed 60 Hz simulation and no renderer. All combat, travel, Store, inventory, and recovery rules were active.

The Paladin starts with four Cleric runes and an Iron Long Sword. It bought three basic healing potions with its starter purse and the proceeds of selling its original Identify All scroll. It used real potions for L30 recovery and cleared its Guardian and Druids. Successful L301 arrivals preserved level 2, 7,714 XP, 2,930 health, 2,890 mana, and the equipped longsword. That proved the first map and handoff.

| Review | Outcome |
| --- | --- |
| Editor04 | Entered L301 from L30. Correctly equipped the longsword, but a second legacy river fixture still expected a dagger and stopped the run. |
| Editor05 | Passed the L301 spawn checks and began the river route. Thing 300 killed the Paladin after it exhausted healing in L30. The death at that position failed the grounded recovery guard. |
| Editor06 | The attempted supply detour reached a one-sided wall. The three Greater Healing pickups are on the other side in sector 96 at Z144. This route was discarded. |
| Editor07 | A route that deferred farther archers reached the river approach, where the Paladin died. The subsequent gear-recovery run was also defeated. This combat-controller change was discarded. |

The remaining blocker is a survivable L301 route with the Paladin's available gear and supplies. L20 Thing 113 is an original source for Cleric Rune 5. Its pickup route has yet to be tested with the Paladin. The existing Priest campaign and its archive are the completed continuous campaign proof.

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
