$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$output='M:/CodexScratch/UnrealAA/SinglePlayer-20261217-RC16'
$proof="$root/ReviewArtifacts/SinglePlayer-20261217/RC16"
if((Test-Path -LiteralPath $output) -or (Test-Path -LiteralPath $proof)){throw 'Immutable candidate output already exists.'}
python "$root/Saved/AgentWork/check_unreal_build_safety.py"
if($LASTEXITCODE -ne 0){throw 'Unreal process safety preflight failed.'}
New-Item -ItemType Directory -Path $output,$proof|Out-Null
$log="$root/Saved/Logs/Release-v0.04-Build.log"
if(Test-Path -LiteralPath $log){Copy-Item -LiteralPath $log -Destination "$proof/Prior-RC15-Build.log"}
[ordered]@{startedUtc=[DateTime]::UtcNow.ToString('o');sourceCommit=(&git -C $root rev-parse HEAD).Trim();version='0.04';outputRoot=$output;purpose='Coherent v0.04 candidate from frozen reviewed inputs: source-priced early mana supplies; optional L60 Rune 7 revisit skipped only when actually owned, or deferred after the unchanged sixteen-input spell budget; original physical return anchor and all required puzzle/relic/exit checks retained. Measured L52 source current is countered through ordinary bounded close-steering input, with arrival thresholds and runtime physics unchanged. Measured safe-cover recovery admits both Cleric classes while retaining support, hazard, visible-attacker and exposed-projectile guards. Dedicated optional-detour report and a guarded earned failure-checkpoint navigation diagnostic provide provenance. Full final WAD regressions, source-bound earned L60 returns with missing and already-owned Rune 7, the L52-through-L41 leg, and the separate L44 normal quest return must pass before this build; none replaces fresh campaign acceptance. Earlier verified source rules and paid preparation fixes remain. No grants, actor movement/hiding, price changes, spell probability changes or retry-cap increases. Both final fresh classes must use this same immutable payload.'}|ConvertTo-Json|Set-Content "$proof/BuildInvocation.json"
[IO.File]::AppendAllText("$root/LOG.md","`n2026-12-18 - Started RC16 full Shipping build, cook, package and installer after scoped earned current/optional-detour verification. All prior candidates/profiles retained. Final fresh Priest and Paladin use one payload, sequential isolated profiles, explicit progress reporting and normal earned resources; no installation/publication.`n",[Text.Encoding]::ASCII)
& "$root/tools/release/BuildWindowsRelease.ps1" -Version 0.04 -OutputRoot $output
Copy-Item -LiteralPath $log -Destination "$proof/Build.log"
$installer=Get-Item "$output/Installer/AmuletsAndArmor-Setup-v0.04.exe"
[ordered]@{passed=$true;finishedUtc=[DateTime]::UtcNow.ToString('o');installer=$installer.FullName;bytes=$installer.Length;sha256=(Get-FileHash $installer.FullName -Algorithm SHA256).Hash;packageRoot="$output/Package-v0.04/Windows";installed=$false;published=$false}|ConvertTo-Json|Set-Content "$proof/BuildResult.json"

