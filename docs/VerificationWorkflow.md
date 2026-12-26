# Native verification workflow

Use two packaging stages so a failed campaign does not first pay for installer compression. This changes scheduling, not acceptance requirements. Existing `BuildWindowsRelease.ps1`, current candidates, and their bound helpers remain unchanged.

## Required order

1. Freeze the reviewed source commit. Capture every actual plugin `Source` file, including `.cc` and `.inl`, and both Editor module hashes. Run the complete current native suite and the current scoped preflights; preserve failed attempts.
2. Run the **Package** phase of `scripts/prepare_native_candidate.ps1` into a new explicit output directory. It uses the existing release builder's Shipping build/cook/stage/pak/prerequisite/archive flags, including `-NoUBA -MaxParallelActions=4`. It freezes `ReleaseBuild.json` and the exact manifest. It does **not** discover or run Inno Setup.
3. Capture the actual post-build Editor modules after any UAT relink and run the complete native suite again against the unchanged source. A successful package receipt is not a post-build native-test pass.
4. Run both required fresh Shipping campaigns sequentially against that exact package, with new class-specific profiles. Independently verify their all-30-map results, ownership/economic/retry provenance, and then both actual cold final reloads in the same profiles. A failure stops promotion; preserve it without grants, silent retries, or replacement by an earned replay.
5. Run the **Installer** phase with the explicit verified package, post-build snapshot/regression, independent fresh-pair receipt, and independent reload receipt. Only after all read-only checks pass does it create the installer directory and invoke the existing `tools/release/AmuletsAndArmor.iss` through ISCC, using the release builder's normal compiler arguments. It does not rebuild or rewrite the tested package.
6. Independently verify the resulting installer, compile/run the isolated rehearsal installer, perform installed-payload smoke and its cold restart, independently accept the smoke, and uninstall only that rehearsal instance. Preserve primary installs and protected profiles.
7. Open normal visible gameplay with default audio and a new human profile only after those checks actually finish. Human visual, gameplay, and listening acceptance remain pending until performed. Publishing is separate.

`Verification/PackagePreparation.json` means **build/cook/package integrity only**. It deliberately records installer, post-build native regression, fresh-pair and reload checks as pending. `Verification/InstallerPreparation.json` means installer compilation/integrity after the accepted pair and reloads; it still requires isolated installation/smoke/uninstall and human review. Neither is a universal release-acceptance receipt.

Do not feed a package-only receipt into an old coordinator that requires a full installer/payload receipt. Use the existing campaign runner and independent campaign/reload verifiers for stages 3–4, then promote with the new installer phase. Existing single-stage workflows remain available for callers that explicitly need them.

## Commands

These are future-run templates, not claims that a candidate passed. Set the paths/count to the exact current successful evidence. Use a new output root and freeze source/content throughout the run.

```powershell
$commit = (git rev-parse HEAD).Trim()
$candidate = 'M:/CodexScratch/UnrealAA/SinglePlayer-YYYYMMDD-RCXX'

& scripts/prepare_native_candidate.ps1 -Phase Package `
  -OutputRoot $candidate -ExpectedSourceCommit $commit `
  -SourceSnapshot $preSnapshot -RegressionVerification $preFullRegression `
  -ExpectedTests $actualTestCount -ScopedAcceptance @($currentScopedAcceptance)

$package = "$candidate/Package-v0.04/Windows"
# Run and independently accept current post-build tests, both fresh campaigns,
# and both same-profile cold reloads before the next command.
& scripts/prepare_native_candidate.ps1 -Phase Installer `
  -OutputRoot $candidate -ExpectedSourceCommit $commit -PackageRoot $package `
  -ExpectedTests $actualTestCount -FreshCampaignAcceptance $freshPair `
  -ReloadAcceptance $reloadAcceptance -PostBuildSourceSnapshot $postSnapshot `
  -PostBuildRegressionVerification $postFullRegression
```

`-ValidateOnly` performs the applicable read-only preflight and returns before tool discovery, output creation, Git/build invocation, or installer compression. It is not native-test or packaging acceptance. The current default minimum is 449 native tests and the expected package census defaults to 33 files; the caller passes the actual count and intentionally updates the expected census if package structure changes.

The installer phase rejects missing, failed, wrong-source, wrong-executable, changed-content, incomplete-map, changed-evidence/save, or mismatched-profile/reload receipts before output mutation. It checks the same pre/post source dictionaries, complete source census, current post-build module hashes, exact manifest/file set, release identity and referenced independent evidence. New output/receipt names are exclusive. Partial attempts are preserved rather than overwritten.

## Measured timing and safe priorities

The following local measurements come from actual recorded timestamps/logs on 2026-12-26 UTC. Native lifecycle intervals use invocation/process-completion timestamps. They are wall-clock intervals, not in-game simulation time.

| Recorded work | Measured wall time | Interpretation |
| --- | ---: | --- |
| RC26 build wrapper | 457.97 s | Build invocation to completed build receipt |
| RC26 BuildCookRun | 148.05 s | UAT's reported elapsed time: build 36.41 s, cook 101.83 s, stage 8.13 s, archive 0.57 s |
| RC26 package metadata to completed build receipt | 308.57 s | Includes ISCC compression plus hashing/final gates; **not** an isolated compression timer |
| RC26 fresh Priest18 | 380.74 s | Actual failed native lifecycle; not successful full-campaign coverage |
| Targeted 116 / 117 / 118 fixture runs | 24.44 / 24.11 / 23.92 s | Test start-to-result windows were 2.17 / 2.05 / 1.93 s; most elapsed time was outside the single test action |
| Full Journal118Regression02, all 449 tests | 177.38 s | Complete native lifecycle |
| Earned L12 Recovery04 | 170.11 s | Cold earned chapter lifecycle, not a fresh pair or proof that an unobserved recovery occurred |

RC26 session overhead from session start to Priest18's native start was 22.22 s, including full payload verification, byte archives, launcher preparation, staging and launch. Journal118Regression02 native exit to verifier timestamp was 29.23 s, followed by 6.77 s to its byte-preservation receipt. Earned Recovery04 exit to its acceptance file's modification time was 65.08 s; its 627 gzip files' modification timestamps span 19.73 s. Those gaps include orchestration and verification; file timestamps do not isolate exclusive CPU compression time.

The interrupted Journal118Regression01 has only 21 completed tests and no process-exit receipt. Its last recorded native log timestamp was about 34.79 s after invocation. The long interruption/resume gap before Regression02 is not charged as native test runtime or treated as a completed suite. Fixed 60 Hz simulation, uncapped benchmark execution, and per-world clocks are not interchangeable with wall time.

The source receipts are under local `ReviewArtifacts/SinglePlayer-20261217/RC26`, `ReviewArtifacts/Loop13-Shipping-Priest-20261217-18`, `ReviewArtifacts/SinglePlayer-20261225/L12Deferred{116Baseline,117Baseline,118Fix}01`, `ReviewArtifacts/SinglePlayer-20261225/Journal118Regression02`, and `ReviewArtifacts/SinglePlayer-20261217/EarnedPriestL12Recovery04`. A running RC27 phase has no final elapsed/result until its completion receipt exists.

The three safe priorities are:

1. **Defer installer compression until the exact package passes both fresh campaigns and reloads.** This is the change implemented here. Failed candidates stop before Inno work; successful candidates still receive every installer/install/smoke/uninstall check. The 308.57-second RC26 post-package interval identifies the avoidable early critical-path work, not a promised exact saving on another machine/run.
2. **Chain authorized native completion → independent verification → immutable capture → next eligible run automatically.** Keep one native game/test process at a time, stop on actual semantic failures, and preserve every attempt. Use the shared content-addressed evidence store to reuse identical source/module bytes, not cached test passes. Only background compression of already frozen immutable inputs may overlap another run; never overlap source/module capture with a compiler or modify shared proof/profile inputs.
3. **Batch compatible targeted fixtures within one frozen-module invocation where cold-process isolation is not part of the test.** Preserve separate old-baseline and fixed-module runs and retain the full pre/post suites. The measured single-test action was about two seconds inside a roughly 24-second lifecycle. Do not batch across different binaries or omit a required cold restart.

The existing installer recipe uses `lzma2/ultra64` and solid compression. Keeping PDBs as separate symbol artifacts or selecting lighter rehearsal compression are possible follow-up experiments, not implemented or assumed equivalent here. Measure them and explicitly approve any distribution-content change before adoption.

## Tests and artifact policy

Run the synthetic gate tests with:

```powershell
python -m unittest discover -s scripts/tests -p test_prepare_native_candidate.py -v
```

These use temporary non-executable fixture files and receipts. They exercise positive read-only validation and rejection before mutation; they do not launch Unreal, Git, ISCC, an installer, or a game, and do not certify native results.

Follow [Verification artifacts and Git](VerificationArtifacts.md). Commit reusable scripts/tests/docs and compact milestone summaries under `docs/verification/`; keep generated logs, profiles, snapshots and installers local or in the external artifact store. Do not stage whole raw review runs, rewrite historical evidence, remove game assets, or use hashes as a substitute for executing changed-code tests.
