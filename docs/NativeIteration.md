# Native iteration verification

Use `scripts/verify_native_iteration.ps1` after a completed Editor build and its exact source/module snapshot. The snapshot must include **every file** under `Plugins/AmuletsAndArmorPort/Source` and both actual Editor DLLs. The runner refuses filtered snapshots, changed modules, or an unverified build log.

Run the relevant native tests while iterating:

```powershell
./scripts/verify_native_iteration.ps1 -Name Fix123-Target01 `
  -SourceSnapshot ReviewArtifacts/SinglePlayer-20261217/Editor123-SourceInputs.json `
  -TestPath @('AAOriginal.WAD.Campaign.L12RecoveryDeferredNativeMotion',
             'AAOriginal.WAD.Campaign.L12ActualCollapseRejoinAuthoredTurn30Hz')
```

Names are exact unless they end in `*`. For example, `AAOriginal.WAD.Campaign.L12*` explicitly selects that name prefix; `AAOriginal.WAD.Campaign.*` selects that namespace. Multiple selections run as one native Automation union, with duplicate completions refused.

Run the full native milestone explicitly before release/campaign validation:

```powershell
./scripts/verify_native_iteration.ps1 -Name RC28-Full01 `
  -SourceSnapshot ReviewArtifacts/SinglePlayer-20261217/Editor123-SourceInputs.json `
  -FullMilestone -ExpectedTests 449
```

Set the expected count to the actual current suite. Targeted work does not automatically rerun the full suite. A full native milestone does not replace fresh campaigns, reloads, package checks or human review.

`-ValidateOnly` checks selection and actual inputs without launching a native process. `-EditorExecutable` overrides the local engine path. Default timeout is five minutes for targeted tests and twenty for a full milestone; `-TimeoutMinutes` overrides it.

Every attempt requires a new name. Detailed local output goes to ignored `ReviewArtifacts/NativeIteration/<name>` and an isolated `Saved/Loop13-NativeIteration-<name>-ShippingRehearsal` profile. Compiled inputs and execution producers are preserved through the shared evidence store and read back before launch. The runner checks all source/module bytes again afterward, preserves historical ClassMatrix bytes, disables sound/network discovery, and cleans up only its owned process tree on timeout.

`Verification.json` passes only when every discovered, requested native test actually completes with `Success`, queue counts agree, the process exits normally, and input/protection checks pass. Duration is measured wall clock; no simulated duration is inferred. Failed attempts remain available for diagnosis. Do not add generated logs, profiles, DLLs or evidence objects to Git; commit reusable tools and compact milestone summaries as described in [VerificationArtifacts.md](VerificationArtifacts.md).

Parser/input fixtures (no Unreal launch):

```powershell
python -B scripts/verify_native_iteration.py self-test
python -B -m unittest discover -s Tools/tests -p test_verify_native_iteration.py -v
```
