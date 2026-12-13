# Paladin campaign verification checkpoint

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
