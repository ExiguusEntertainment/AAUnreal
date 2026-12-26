# Reboot checkpoint

Work stopped at the user's request. No automatic restart is scheduled. All owned Unreal tests, builds, installer compilers and terminal sessions have exited; all subagents are idle.

## Verified work

- Faster verification workflow, shared local evidence store, targeted runner and deferred installer preparation are committed. New generated `ReviewArtifacts/` files are ignored; required game assets remain tracked.
- Background tests and cookers use `-nosplash`; root `AGENTS.md` records this for future runs. Background automation remains hidden and muted.
- Latest tooling checks: 25 native-runner unit tests, 11 package-promotion tests and 14 evidence-store tests pass. Three ordinary-symlink tests require Windows privileges and were skipped; actual Windows junction protection passes.
- The new runner completed a real native smoke test in 24.129 seconds. Subsequent targeted runs reused 445–448 of 451 captured inputs through the shared evidence store.

## Remaining campaign blocker

RC27 was built from `0ef94de8f3555bfd0507a66b6da7d77b004bd88e`. Its 449 pre-build and post-build native tests pass. Fresh Priest19 failed after 18 maps on L12 near sector 56, where position changed from Z 57.869 to 131 and became airborne. Paladin16 has not started. Final pair/reloads, installed verification, human review and publication remain pending.

The new test `AAOriginal.WAD.Campaign.L12MovingFloorMechanics.CoarseCarry` demonstrated a separate concrete defect: a 94-unit floor raise first pushes the character through original gameplay logic, then UE applies the same base translation again. Editor120 reproduced the extra 94 units. Gradual motion and nearby creature stacking must be distinguished; original recursive object stacking is an intentional source rule.

## Uncommitted physics work

Preserved in the working tree and backed up under `Saved/AgentWork/RebootCheckpoint-20261225-01/`:

- `Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/NativeWadCrush.cpp`
- New test `Plugins/AmuletsAndArmorPort/Source/AAOriginalTests/Private/AAOriginal_L12MovingFloorMechanicsTests.cpp`

The current cache update calls `UpdateFloorFromAdjustment()`, `SaveBaseLocation()` and sets `bForceNextFloorCheck` after the complete batch of source-pushed characters. It does not change velocity, original push predicates, resources or guard tolerances. **This is not a completed fix:** Editor122's unchanged targeted test still fails `Actual30Hz source lift retains independent native grounded support` at test line 116, despite removing the large double lift.

Latest local diagnostic: `ReviewArtifacts/NativeIteration/L12MovingFloor122Coarse01/`. Its native process exited normally, but semantic verification failed. Exact 444 source files and two modules are preserved through the CAS receipt. No full 450-test pass is claimed. Existing attempts 120, 121 and 122 must remain unchanged.

## Resume

1. Inspect the first failing gradual-lift frame in the latest native log and the current floor/base cache behavior. Keep the test unchanged while resolving the demonstrated issue; do not widen its tolerance or weaken recovery guards.
2. Compile a new Editor snapshot and use `scripts/verify_native_iteration.ps1` with a fresh attempt name and `-TestPath AAOriginal.WAD.Campaign.L12MovingFloorMechanics.CoarseCarry`. The runner includes `-nosplash`.
3. Verify boundary entry and real guardian-stack behavior before claiming the fresh campaign failure is resolved. The saved recovery checkpoint predates failure-time contact; it does not establish the cause of the recorded launch.
4. Once scoped tests pass, run the complete current suite (currently 450 tests), current earned preflight, fresh Priest/Paladin campaigns and independent cold reloads. Use `scripts/prepare_native_candidate.ps1` to postpone installer compression until both campaigns/reloads pass. Retain installed smoke/uninstall and human review gates.

Do not resume from or overwrite a failed profile, grant resources, or replace fresh campaign proof with an earned chapter. Keep generated diagnostics local and commit only reusable code/tests/docs plus compact results.
