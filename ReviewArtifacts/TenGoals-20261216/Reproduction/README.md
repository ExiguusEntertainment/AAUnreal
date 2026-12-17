# Ten-goal reproduction harness

This reference snapshot describes the checked-in native review modes and local harness used for the 2026-12-16 round. Commands below are reproduction instructions, not additional reported passes. Existing attempt directories and invocation records are immutable; use a fresh attempt name and profile for another run. Do not relink an Editor module while a native process is using it. Asset mutations require the separate commandlet process and a fresh evidence namespace.

The current local scripts assume repository `F:/lshields/UnrealAA/UnrealAA` and UE 5.6 at `M:/Games/UE_5.6`. Their exact executable, arguments, profile, source/module hashes and log are recorded in each `Invocation.json`. They launch hidden, muted processes. Rendered modes use `-RenderOffscreen`; `-nullrhi` cannot provide GPU evidence. `-Realtime` uses `t.MaxFPS 60`; without it, the fixture harness uses a fixed 60 Hz simulation whose wall-clock duration can differ from gameplay duration.

## Files worth retaining

Copy these exact files from `Saved/AgentWork/` to `ReviewArtifacts/TenGoals-20261216/Reproduction/` as reproduction source snapshots:

- `run_ten_automation.ps1`: explicit automation attempt and filter; native exit alone is insufficient.
- `summarize_ten_automation.py`: validates real queue completion, unique matched test events, success, count and stable log hash.
- `run_ten_fixture.ps1`: isolated editor/Development fixtures, with fresh profile and immutable proof directory.
- `run_ten_parity.ps1`: isolated copies of exact earned save files; retained slot, class and seed hash are recorded.
- `run_ten_shipping.ps1`: Shipping startup modes without relying on startup console commands.
- `run_ten_assets.ps1`: bounded asset commandlet launcher, including rendering when explicitly requested.
- `refresh_ten_audio.py`: native weapon-audio catalog refresh and preservation assertions.
- `refresh_ten_palette.py`: original palette migration driver, useful as provenance for `PaletteMigration/`.
- `repair_ten_palette02.py`: the final bounded all-map repair driver, useful as provenance for `PaletteRepair02/`.
- `snapshot_ten_source.py`: hashes exact source inputs and the two compiled editor modules.
- `install_ten_rehearsal.ps1`: separate installer identity/payload comparison; not an ordinary player install command.

`repair_ten_palette01.py` and the various `.patch` files are optional investigation history, not prerequisites or additional pass evidence. Do not apply old patches to the final source tree.

These snapshots currently contain local absolute paths, and the asset launcher specifically resolves Python scripts under `Saved/AgentWork`. For an unchanged replay, restore the selected snapshots there. Moving the files into `Reproduction/` alone does not make those path assumptions portable. `snapshot_ten_source.py` also derives the root from its original location.

The harness additionally depends on the tracked `scripts/native_review_network_arguments.ps1`, `scripts/get_native_review_launch.ps1`, and `scripts/stage_native_review_runtime.ps1`. The package launcher stages into the stable review executable path and records original package/archive hashes in `ReviewArtifacts/LaunchRecords/`. Verify those hashes rather than assuming a later executable at the same path is the originally tested build.

## Full automation

A fresh full run and its independent result summary use:

```powershell
powershell -NoProfile -File Saved/AgentWork/run_ten_automation.ps1 -Attempt Repro01 -Filter AAOriginal.WAD
python Saved/AgentWork/summarize_ten_automation.py --log Saved/Logs/TenGoals-20261216-AutomationRepro01.log --output ReviewArtifacts/TenGoals-20261216/AutomationRepro01-Results.json --expected-count 385
```

The expected count must match the source/build being tested. Do not reduce it to make an incomplete run pass. The summarizer refuses existing output and rejects a missing queue marker, failed/duplicate/unmatched test events, count mismatch, crash marker or changing log. For this round, `Automation04-Results.json` records 385 successful completions, zero failures, and the actual `Queue Empty 385` marker. Its log SHA-256 is `9d5a9cdd1eeb5c55b3ca612ec200e9339a65368d18f128dadd7b0f5b2570b01f`. That evidence belongs to `Automation04-Invocation.json` and its module hash; it is not a claim that every subsequent build was rerun.

The independent gameplay-RNG reload test uses `-WadRngWitnessReload` with the retained witness directory; see the exact arguments in `AutomationRngReplay01-Invocation.json` and `RngResume-Acceptance.json`. Do not replace its saved witness with newly granted state.

## Isolated rendered fixtures

The actual registered console entry point is:

```text
AA.ExportNativeWadPortReview <mode> <output.png> [size]
```

The following commands use the real wrapper and registered modes, with prospective fresh names:

```powershell
powershell -NoProfile -File Saved/AgentWork/run_ten_fixture.ps1 -Name Repro-Impacts01 -Map L30 -Mode wandimpacts -Render -Realtime
powershell -NoProfile -File Saved/AgentWork/run_ten_fixture.ps1 -Name Repro-PaletteSprite01 -Map L30 -Mode reservedpalette -ExtraUrl WadReservedPaletteFixture -Render -Realtime
powershell -NoProfile -File Saved/AgentWork/run_ten_fixture.ps1 -Name Repro-PaletteSurface01 -Map L30 -Mode reservedpalette -ExtraUrl 'WadReservedPaletteFixture?WadReservedPaletteSurface' -Render -Realtime
powershell -NoProfile -File Saved/AgentWork/run_ten_fixture.ps1 -Name Repro-SliceFixture01 -Map L30 -Mode slice -ExtraUrl 'WadClass=8?WadXP=1280?WadItems=312,313?WadCreated=1?WadRuneRules=1?WadSliceFixture' -Render -Realtime
```

`PaletteSprite04` and `PaletteSurface02` contain recorded invocations using those palette modes. Their JSON and captures must be assessed directly, including foreground occlusion/private-view witnesses where present. `slice` is a declared controlled Paladin gameplay fixture; it does not establish completion of an independently earned campaign. Its route progress and eventual result must come from that attempt's native report, not from a launch or an intermediate screenshot.

The native implementation of `wandimpacts` is `NativeWadImpactReview.cpp`. It creates real colliding native projectiles against a declared physical wall far above the level, uses the actual saved effect definitions/materials, rejects fallback shaders, and produces first/next-frame captures for six explosion families. Fire additionally creates the three native flame actors. The tightened review checks survival immediately before each actual animation lifetime, the original final explosion frame, and removal immediately after the boundary; flames use the original 80-tick lifetime. The fixture does not mutate map assets or replace catalog art.

### Goal 7 evidence boundary

`Automation04` passes `SavedImpactArtAndPCM`, `AllProjectileImpactCollisions`, `ProjectileImpactSource`, `ProjectileImpactAnimation`, and `FireImpactShrapnel`. Together these cover:

- All seven saved EFXA/B/D/E/F/N/O families, exact INF-to-FL frame/view ordering and mirroring, original dimensions, WorldStandard sprite provenance, and original CPC hashes.
- Original samples 9100 through 9113, compared with decoded shipped PCM.
- Actual wall collisions for projectile types 4000 through 4020, with source mapping, one queued death sound, original Z correction, saved first-frame binding, and fire-only three-flame count.

`WandImpacts01` supplies the six-family GPU first/next-frame captures and tightened final-frame/lifetime witnesses. Its native `Review.json`, expected image files, invocation/build identity, process result and success marker agree. A process exit of zero alone is insufficient. The relevant successful native marker is `Native projectile impact collision, GPU, animation and lifetime checks passed.`

This evidence does not establish an earned campaign wand journey, persistent save/reload of transient impact actors, exact original fixed-point shrapnel trajectories, exact destination-indexed translucency, or per-pixel equality with the indexed renderer. Source NO_SHADING EFX parents retain bright raw emission; an unsupported-material warning during initial sprite setup is not itself proof of a brightness mismatch.

## Earned-save continuation and Shipping

`run_ten_parity.ps1` requires `-CopyFrom`, `-Map`, `-Slot` and `-Mode`, and copies actual existing saves into a new isolated profile. Use the exact original slot and source profile from the retained invocation/witness. Do not invent a seed, grant resources, or describe an older-save reload as a new campaign completion. `-ObserveExit` retains the native exit record; semantic acceptance still requires the review JSON and its ownership checks.

`run_ten_shipping.ps1` supports `characterpath`, `characterreload`, `loop13reload`, `reservedpalette`, `wandimpacts` and `sourcepicking`. It routes via `-WadShippingRehearsal=<mode>` and requires native Shipping acceptance, not startup console execution. A prospective packaged impact review is:

```powershell
powershell -NoProfile -File Saved/AgentWork/run_ten_shipping.ps1 -Name Repro-ShippingImpacts01 -PackageRoot 'M:/CodexScratch/UnrealAA/TenGoals-Shipping-20261216/Package-v0.03/Windows' -Mode wandimpacts
```

Use that package path only if its actual manifest/hash is the intended build. Earlier `ShippingPriestPreflight02` and `ShippingPaladinPreflight01` records refer to `TenGoals-ShippingProbe02/Windows`; they cannot prove a later package or installer. Character/reload, renderer, package and installer acceptance are separate records.

`install_ten_rehearsal.ps1` has a fixed separate rehearsal AppId and destination and refuses an existing identity. It verifies the primary installation identity remains unchanged and compares installed payload hashes. Do not blindly rerun it over an existing rehearsal or interpret a package build as installer verification.

## Asset refreshes and preservation

Asset refreshes are mutations, unlike the runtime fixtures. The saved audio/palette drivers call bounded native refresh APIs, check preservation fields, and write explicit reports. For example, the actual commandlet wrapper syntax is:

```powershell
powershell -NoProfile -File Saved/AgentWork/run_ten_assets.ps1 -Attempt ReproAudio01 -Script refresh_ten_audio.py
```

The copied historical drivers write fixed report locations such as `WeaponAudio.json`, `PaletteMigration/`, and `PaletteRepair02/`. Before using them for a new round, assign a fresh report namespace in a reviewable copy; otherwise they would overwrite prior evidence. Retain the existing `ProtectedContent-Acceptance.json`, `Idempotence-Acceptance.json`, and before manifests as the original round's evidence, not as automatically renewed proofs.

## Final acceptance and cleanup

`Automation05-Results.json` is the final full 385-test run, bound to Editor16. Editor18 changes only capture isolation; the production source hashes are unchanged. Final cooked/installed evidence is in the eight `Shipping*Final*` case directories and `FinalShipping-Acceptance.json`. The successful Priest case is `ShippingPriestFinal02`; the prelaunch failure under Final01 is retained explicitly.

The additional snapshots `verify_ten_shipping_final.py`, `uninstall_ten_rehearsal.ps1` and `verify_ten_rehearsal_cleanup.ps1` verify this specific committed build/case set. The verifier reads UTF-8 or BOM-tagged UTF-16 build logs, checks source-scaled PNG sizes against the independent art census, and hashes native executables, archives, actual build/installer logs and all eight cases. It must run while the verified installation exists. It is not a generic acceptance command for an unrelated future release.

The actual final verification command was:

```powershell
python Saved/AgentWork/verify_ten_shipping_final.py --build-record ReviewArtifacts/TenGoals-20261216/Installer/BuildRecord.json
```

After that successful verification, the separate rehearsal instance was uninstalled. The parent exit observation and final native helper/log closure are retained separately; `Installer/Uninstall-Acceptance.json` proves the final removed directory/registration and preserved normal installation. Re-running the final verifier now requires a deliberately fresh installation/review identity; removed installed paths are expected. Do not overwrite old evidence or reinstall over the primary game.

The ordinary staging script now verifies generation hashes and reuses identical executable bytes; changed bytes are copied with bounded transient-file-lock retries. Native process handles are disposed after exit. These test-launch changes do not change the packaged game or its source-build commit.
