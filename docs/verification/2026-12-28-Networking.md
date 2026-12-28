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
