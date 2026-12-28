# Listen-server checks on 2026-12-28

## Three players over loopback

Unreal Engine 5.6 Win64 Development Editor. Network12 covers the source and DLLs built on Networking after 6f165f2b. Local records are in `Saved/ClassicVerification/Network12.json` and `Saved/NetworkReview/Trio12/`. Host and both clients were separate hidden processes with independent profiles, NullRHI and muted audio.

```powershell
./scripts/verify_native_coop.ps1 -Name Trio12 -Three -Impaired -Circuit
```

The session and independent cold restart passed in 330 seconds. Both clients had 50 ms of simulated outgoing lag and 2% packet loss. The third player attempted a duplicate login before joining L30 with a different character. All three logged 30 distinct campaign maps, seven successful returns and zero arrival timeouts. The L31 lift reached 188 at 3.000 s and 88 at 9.022 s. All seven Town returns preserved the campaign hour.

| Cold restart | Class | XP | Level | Copper on hand | Bank | Items | Journal pages | Shop tier |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| Host | Priest | 700,000 | 7 | 29,400 | 0 | 24 | 30 | 7 |
| Guest | Paladin | 700,000 | 7 | 29,000 | 400 | 4 | 30 | 7 |
| Scout | Mage | 700,000 | 7 | 29,400 | 0 | 27 | 33 | 7 |

The test also compared each character's inventory ownership stamp and notes with the pre-exit receipt. This circuit supplies the objective to a guest and requests exits directly. It tests travel, party state and reward processing independently of route completion.

## Gameplay and remaining review

Earn11 played the first adventure from fresh profiles through the journal pickup and return. It failed the clock assertion after the hand-in. Restore12 reloaded both saved heroes and matched their receipts. Network12 added the missing travel clock and verified it in the circuit. Separate machines, a rendered session with human players, audio, packaged distribution and installer testing remain outside this result.

## Native regression suite

Network12Full passed 478 of 478 tests with zero failures in about 169 seconds including input verification. The test runner verified the source and module snapshot, all 476 consumed inputs, the class matrix and test results. Local details are in `ReviewArtifacts/NativeIteration/Network12Full/Verification.json`.

## Four players with competing requests

Network15 passed the Win64 Editor and Shipping builds. The four-process `Party15` run passed in approximately 335 seconds including the cold restart. Its input hashes, logs and receipts are under `Saved/NetworkReview/Party15/`. The full native suite above is the earlier Network12 run.

```powershell
./scripts/verify_native_coop.ps1 -Name Party15 -Four -Impaired -Circuit -Port 17779
```

- Two players joined in L30 after the Host and Guest. The server rejected a duplicate name. The two late arrivals sent separate requests for one replicated potion. The server observed both requests, removal of the world object and exactly one extra potion between them.
- The Scout sent two purchase requests before the next owner update. The Store granted one potion for 300 copper. Resale returned 100 copper. The Paladin's 400 copper stayed in the Bank.
- Each of the four players logged 30 maps. Each guest opened and dismissed seven personal results. No arrival timed out. All four characters matched their pre-exit receipts on a new connection to the restarted host.
- Everyone ended at level 7 with 700,000 XP and shop tier 7. The host and Knight each held 29,400 copper. The Paladin held 29,000 plus 400 at the Bank. The Scout held 29,200 after the trades.

The campaign circuit still supplies quest items and requests exits. In the separate input-driven checks, Resume15 and Resume15B validated both earned heroes from Earn11, bought supplies, completed L25 and stopped at L20's closed sector 117. The next task is to investigate the unsuccessful use input.

## Normal gameplay inputs and rendered pair

- Earn15 started with two newly created characters. On L22 the Priest died, followed the previous route, recovered the drops, restored the equipment and finished the original journal objective. Both players received ten gold. The Priest had 32,727 XP, 1,005 copper and level 2. The Paladin had 1,000 copper on hand and 400 in the Bank. The run continued to L20 and stopped at the same door as the earlier restored attempts.
- Resume16 and Resume17 used copies of the first Earn15 Town return and checked both receipts at login. The door trace showed a crossbowman blocking the sight line at L20 sector 117. In Resume17 the controller attacked the actual enemy, used the door normally and verified the required opening. The party finished L60 and received the 20 gold award. The first paid repeat of Andrew also completed. The controller requested one more repeat for the remaining 395 copper supply shortfall.
- The Host controller plays the route, including combat and Store purchases. The Paladin joins each map at the entrance. The tests use actual level and item data. This is a resumed campaign with one active route controller.
- Both Win64 targets built. View17 ran two offscreen clients through L30 and a separate cold restart. Inspected the setup, Town and L30 views. Each role sees its own HUD and the other player's equipped sprite. The local images and process logs are in `Saved/NetworkReview/View17/`. The scripted L30 session supplies the test objective.

```powershell
./scripts/verify_native_coop.ps1 -Name View17 -Rendered -Port 17779
./scripts/verify_native_coop.ps1 -Name Resume17 -RestoreFrom Earn15 -AfterQuest 1 -EarnThrough 7 -Port 17778
```

## Paid replays and shared experience

Resume17 completed the second Andrew repeat and the party reached the first L153 switch. Resume18 and Resume19 loaded the last earned Andrew receipt in `Resume17/Return-2`, including 6,105 copper for the host and 7,000 on hand plus 400 in the Bank for the Paladin. The controller now fights an actual creature blocking a switch and can use the existing combat time allowance while inflicting damage.

Resume19 completed the six-map third quest, including the timed L34 crusher and the L153 switches. The Orb hand-in raised the Priest's XP from 56,462 to 206,462 and the Paladin's from zero to 150,000. The returning Priest was level 5 and the Paladin level 4. Both unlocked shop tier 3. The saved receipts precede the next purchases.

```powershell
./scripts/verify_native_coop.ps1 -Name Resume19 -RestoreFrom Resume17 -AfterQuest 2 -EarnThrough 7 -Port 17778
```

## Defeating Exiguus and returning from quest four

Resume19 stalled with Exiguus at 602 HP when summons interrupted the Priest's attacks. The review player now presses closer during the end of the fight and still checks movement against the terrain and live return pad. A long recovery has a two-minute limit on stalled progress and a six-minute total limit. Gameplay rules are unchanged.

Resume20 restored both quest-three receipts and defeated Exiguus. Both characters received 50 gold and unlocked tier 4. Return-0 recorded the Priest at 235,339 XP and 6,005 copper, the Paladin at 150,000 XP, 12,000 copper on hand and 400 in the Bank. The next supply list required 595 more copper so the party started another Andrew replay.

```powershell
./scripts/verify_native_coop.ps1 -Name Resume20 -RestoreFrom Resume19 -AfterQuest 3 -EarnThrough 7 -Port 17778
```

## Interactions behind a teammate and restarting inside a dungeon

The Andrew replay in Resume20 returned both players with shop tier 4 and 7,405 copper for the host. On L51 the guest stood between the host and the first switch. Sector 138 stayed at 288. Resume21 used the last paid return (Return-1), logged the player in front of the switch and invoked authored activity 9 with the ordinary Use key. The party passed the check for floor 96 and reached L52. Party pawns no longer obscure the interaction ray for a door, wall switch or item. Enemy and wall checks remain.

Dungeon21 saved on L30 and restarted both processes. Both peers independently observed door 147 at 72.25 and sector 14 light 173 without recreating the changes. The host verified the guest's restored position (1789.470, 464.000, 29.150) within three units. The active quest, inventories, notes, balances and character receipts matched.

```powershell
./scripts/verify_native_coop.ps1 -Name Dungeon21 -Dungeon -Port 17779
./scripts/verify_native_coop.ps1 -Name Resume21 -RestoreFrom Resume20 -AfterQuest 4 -EarnThrough 7 -Port 17778
```

## Completing an earned campaign in stages

Resume21 continued from the fourth quest and its paid Andrew replay. The party completed L51, L52, L41 and L44, defeating Elymas and earning 35 gold and 200,000 XP apiece. They continued to L74, L73 and L72 for 75 gold each. Replaying Andrew again covered a 1,745 copper shortfall. The Priest had 10,505 copper before final supplies. The first L32 entry failed because restoring a character erased the briefing granted by the level's startup script.

The fix retains world-granted journal entries even if the level starts before the player joins. Personal journal grants remain separate. Resume22 restored both receipts from Resume21/Return-2. Both processes verified page 603 against the original map-local texture on L32. They travelled to L71, L70, L61 and L40 and earned 100 gold and 350,000 XP each at the final Town hand-in. Both processes exited, restarted and compared the saved characters with the pre-exit receipts. Both kept 31 journal pages and reached shop tier 7.

| Hero | Level | XP | Copper on hand | Bank | Inventory entries |
|---|---:|---:|---:|---:|---:|
| Host Priest | 8 | 879,494 | 10,255 | 0 | 44 |
| Guest Paladin | 7 | 700,000 | 37,000 | 400 | 18 |

This is a chain of earned returns from Earn15 through Resume17, Resume19, Resume20, Resume21 and Resume22. Each restored run checked both heroes before spending the next supplies. The guest joined each map and stayed at the entrance. The host played the fights and puzzles. The earlier tests stopped on the issues described above. Only Resume22 ran the final reward and two-process reload.

Party21 repeated the four-player circuit with 50 ms simulated outbound lag and 2% loss and matched all four restart receipts. Dungeon22 added real guest rune entry and casting to the in-dungeon restart test under the same impairment. The guest spent 50 mana on two runes and 200 on Pull. The server saw the guest cast, the guest observed mana fall from 2,500 to 2,250, and the host's rune buffer stayed empty. The initial Shipping21 compile identified an Editor-only diagnostic. Both Win64 Development Editor and Shipping22 built successfully after guarding it.

```powershell
./scripts/verify_native_coop.ps1 -Name Party21 -Four -Circuit -Impaired -Port 17779
./scripts/verify_native_coop.ps1 -Name Dungeon22 -Dungeon -Impaired -Port 17779
./scripts/verify_native_coop.ps1 -Name Resume22 -RestoreFrom Resume21 -AfterQuest 6 -EarnThrough 7 -Port 17778
```

## Final build checks and the L22 stair

Network22Full passed all 478 native tests and verified 476 inputs. Party22 repeated the four-player circuit and cold restart with packet impairment. All four characters received the L32 briefing. A separate check compared the host and guest orders and the receipts carried between the earned runs above. Both visited the same 42 maps in order, counting 30 distinct maps and four paid replays.

FullCampaign22, a fresh start, exposed a problem in the automated return route. After a defeat on L22 the player oscillated just underneath recorded stair point 5,887. The controller now retries from at most four nearby points on a straight, supported approach. Progress still requires the original three-dimensional crossing. Recovery door checks use the same six-minute hard limit as the enclosing walk with two minutes allowed without forward progress. Added tests for the step, deep drops, corners and the retry bound.

Both Win64 targets built again. FullCampaign23 reproduced the defeat and 13 drops at L22 point 70. It walked back from points 5,883, 5,882 and 5,881, completed the climb, retrieved the actual drops, restored the original equipment and completed the journal hand-in without a reload. The controller then completed Andrew and began earning the next supply list.

## Priority change and optional fresh run

The optional FullCampaign23 run reached L12 on visit 24. The Priest and Paladin had completed the first three quests including two additional Andrew hand-ins. The Priest fell at point 103 in the Exiguus encounter. The run was explicitly stopped during recovery so the native suite could use the machine. The guest exit and launcher error are expected for this cancellation. This run has no uninterrupted completion receipt. The earlier successful L12 return and verified gameplay segments stand. Further automated combat tuning was set aside for human multiplayer feedback.

### Performance observations for the next playtest

Party22 ran on loopback with four hidden Editor game processes, a separate two-player test and forced log flushing. The host's engine-reported LoadMap duration across the 29 four-player dungeon entries had a median of 0.732 seconds and a maximum of 1.368 seconds on L12. L30 had only two members at initial entry and is excluded. These durations exclude some transition and synchronization work. The 29 arrival checks passed without timeout.

Do not estimate the player's wait from log-line timestamps. For example, L64 logged 728 messages about waiting for static meshes. The timestamp gap between the start and end of LoadMap was 9.915 seconds while the engine's own timer measured 1.247 seconds. The reported review age advanced five seconds between lines stamped approximately a second apart. Measure the actual interval from requesting an exit to regaining input on both PCs with monotonic timers before drawing performance conclusions.

## Final native regression

Network23Full passed all 478 native tests on f8d58b3d. This includes the new assertions in AAOriginal.WAD.Campaign.RecoveryTrailReachedProgress. The iteration verifier checked all 476 consumed inputs and the Editor module hashes. The receipt remains local at `ReviewArtifacts/NativeIteration/Network23Full/Verification.json`. Both local and LAN launchers were exercised with `-Check`, including 12 IPv4 filtering cases for the LAN helper. Human sessions on separate PCs, real sound, Internet traversal and a multiplayer installer remain unverified.
