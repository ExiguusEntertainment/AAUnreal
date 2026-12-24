$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$output='M:/CodexScratch/UnrealAA/SinglePlayer-20261217-RC17'
$proof="$root/ReviewArtifacts/SinglePlayer-20261217/RC17"
if((Test-Path -LiteralPath $output) -or (Test-Path -LiteralPath $proof)){throw 'Immutable candidate output already exists.'}
python "$root/Saved/AgentWork/check_unreal_build_safety.py"
if($LASTEXITCODE -ne 0){throw 'Unreal process safety preflight failed.'}
New-Item -ItemType Directory -Path $output,$proof|Out-Null
$log="$root/Saved/Logs/Release-v0.04-Build.log"
if(Test-Path -LiteralPath $log){Copy-Item -LiteralPath $log -Destination "$proof/Prior-RC16-Build.log"}
[ordered]@{startedUtc=[DateTime]::UtcNow.ToString('o');sourceCommit=(&git -C $root rev-parse HEAD).Trim();version='0.04';outputRoot=$output;purpose='Frozen v0.04 candidate after source-bound L73 flight-expiry survival and actual recovery-door creature-clearance verification. Ordinary owned healing and Spirit Shield are permitted during the L73 expiry wait; actual capsule/melee-ray blockers at door18 are handled through normal combat without changing arrival, geometry, door requirements or the bounded action timer. Existing preparation, current steering and Cleric cover fixes remain. Full WAD regressions and earned quest returns must pass before packaging. Both new fresh classes and their independent final reloads must use this exact payload. Human gameplay/audio/primary-upgrade review remains separate. No grants, actor hiding, spell probabilities or source prices change.'}|ConvertTo-Json|Set-Content "$proof/BuildInvocation.json"
[IO.File]::AppendAllText("$root/LOG.md","`n2026-12-24 - Started RC17 full Shipping build, cook, package and installer after scoped earned flight-expiry and recovery-door verification. All prior candidates/profiles retained. Final fresh Priest and Paladin use one payload, sequential isolated profiles, explicit progress reporting and normal earned resources; no installation/publication.`n",[Text.Encoding]::ASCII)
& "$root/tools/release/BuildWindowsRelease.ps1" -Version 0.04 -OutputRoot $output
Copy-Item -LiteralPath $log -Destination "$proof/Build.log"
$installer=Get-Item "$output/Installer/AmuletsAndArmor-Setup-v0.04.exe"
[ordered]@{passed=$true;finishedUtc=[DateTime]::UtcNow.ToString('o');installer=$installer.FullName;bytes=$installer.Length;sha256=(Get-FileHash $installer.FullName -Algorithm SHA256).Hash;packageRoot="$output/Package-v0.04/Windows";installed=$false;published=$false}|ConvertTo-Json|Set-Content "$proof/BuildResult.json"
