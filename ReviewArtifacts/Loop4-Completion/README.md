# Loop 4 verification

The final checks ran on the Editor Development build at source checkpoint `abf3c0ec`. The comparison used muted, GPU-rendered processes and isolated profile data. The L25 and L73 map files were untouched. The Windows v0.03 release already includes the earlier collision changes.

## L25 church steps

The checked area is the first Andrew map. All six approaches to the center and two side staircases climbed three 16-unit rises using normal movement input in Play in Editor (PIE) and standalone. The probe started the pawn at each corner of the approach and then walked it up. The close views put the player 11 to 13 units from the first riser, looking 66 degrees down and 28 degrees toward the side wall. The risers and corner surfaces appear solid in the captures, and the player reached the top from each of those positions as well. The reported visibility and stuck symptoms did not recur in these checks.

- [PIE views](../Loop4-L25PlayerCorners/l25-pie)
- [Standalone views](../Loop4-L25PlayerCorners/l25-walk)
- [Close oblique views](../Loop4-L25PlayerCorners/l25-tight-final)

The standing camera is centered horizontally and 22 units above the center of a capsule with radius 10 and half-height 27. It sits in the rounded cap, with 5 units of clearance in the shortest direction (straight up) and 8.66 units horizontally. The player's own `CalcCamera` supplies a perspective near clip of 1 unit. At the captured 90-degree FOV and 720 by 450 aspect, even the outer corner of that near plane fits inside the 5-unit clearance for any camera rotation. This calculation uses the standing camera without an additive quake offset. The existing `AAOriginal.WAD.Gameplay.CameraNearPlane` test also passed in the earlier 287-test run.

## L73 Editor surface edits

The earlier quiet, rendered actor selection took 45.53 ms on the first selection and 11.36 ms median on repeats. The edit probe uses the inspector's per-component transaction to assign a different material, confirms the assignment, and restores the original in memory. One wall and one floor were each edited six times.

| Edit | First transaction | Repeat median | First to next Slate tick | Repeat to next tick |
| --- | ---: | ---: | ---: | ---: |
| Wall material | 112.66 ms | 1.47 ms | 407.08 ms | 12.19 ms |
| Floor material | 13.92 ms | 1.33 ms | 21.70 ms | 9.19 ms |

The next-tick timing measures Editor responsiveness. It does not measure when GPU rendering completes.

## L30 movement and prior collision checks

The same movement-input route completed on every run. Times are wall-clock intervals between Editor ticks sampled during pawn movement. First and repeat runs used separate processes with the ordinary warmed system and Unreal caches left in place.

| Mode | Moving frames | Peak interval | Intervals over 100 ms |
| --- | ---: | ---: | ---: |
| PIE, first | 3,393 | 498.7 ms | 2 |
| Standalone, first | 4,880 | 43.7 ms | 0 |
| PIE, repeat | 3,512 | 255.7 ms | 1 |
| Standalone, repeat | 5,075 | 63.7 ms | 0 |

The peak PIE intervals occurred at the same early route position, with the camera near (1651.45, 487.41, 51.00). The first pair reached route completion before a harness exit-pattern error prevented clean shutdown. The repeat pair exited at the expected marker. Earlier L30 fixed-60 Hz door runs passed reversal, crossing, and reclose with lighting restored. The earlier variable-time door probe timed out. The earned L34 run passed the crusher and returned Elmore's Orb for 150,000 XP. [Earlier collision checks and tests](../Loop4-20261211)

The [probe script](../../scripts/profile_loop4_editor.py) has L73 `edit`, L30 `pie` and `standalone`, and L25 `l25-pie`, `l25-walk`, and `l25-tight` modes. Set the mode in `UNREALAA_LOOP4_PROFILE` and launch the target map with the script using the Unreal Editor Python console. For standalone modes, launch the Editor executable with `-game -ForceEnablePython`. The L25 modes also take an existing screenshot directory in `UNREALAA_L25_PROBE_OUTPUT`. [Timing and movement log excerpts](Events.txt)

Local Unreal Insights captures under `Saved/` include `Loop4Check-edit.utrace`, `Loop4Finish-pie-1.utrace`, `Loop4Finish-standalone-1.utrace`, `Loop4Followup-pie.utrace`, and `Loop4Followup-standalone.utrace`. The startup hitch has a repeatable route and time window for further profiling.
