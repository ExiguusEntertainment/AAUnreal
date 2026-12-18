$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$output='M:/CodexScratch/UnrealAA/SinglePlayer-20261217-RC15'
$proof="$root/ReviewArtifacts/SinglePlayer-20261217/RC15"
if((Test-Path -LiteralPath $output) -or (Test-Path -LiteralPath $proof)){throw 'Immutable candidate output already exists.'}
python "$root/Saved/AgentWork/check_unreal_build_safety.py"
if($LASTEXITCODE -ne 0){throw 'Unreal process safety preflight failed.'}
New-Item -ItemType Directory -Path $output,$proof|Out-Null
$log="$root/Saved/Logs/Release-v0.04-Build.log"
if(Test-Path -LiteralPath $log){Copy-Item -LiteralPath $log -Destination "$proof/Prior-RC14-Build.log"}
[ordered]@{startedUtc=[DateTime]::UtcNow.ToString('o');sourceCommit=(&git -C $root rev-parse HEAD).Trim();version='0.04';outputRoot=$output;purpose='Coherent v0.04 candidate from frozen final reviewed inputs: source-priced early Cleric mana reserves, actual owned healing/mana use when Rejuvenate lacks casting mana, normal Q1 reserve recheck before paid funding repeats, and cleared-cover recovery excluded from continuous walk/retrace watchdogs. L60 optional source Knights now use existing ordinary Confuse/pass control while preserving measured body-blocker melee and all source objectives. Existing L60 and prepared Andrew/Elmore earned modes support explicit logical Engine viewport with unchanged source/profile/projection/no-draw guards. All429 final WAD regressions and actual earned L60 return pass; the separate paid1060-copper Andrew attempt passed L20 but failed L60 before the tactic fix, and remains archived as failed. Neither scoped diagnostic replaces the fresh campaigns. Earlier source geometry, spell retry, L22 escape and L153 door-input fixes remain. No prices, spell formulas, stat grants, actor hiding or placement changes. Both final fresh classes must use this same immutable payload.'}|ConvertTo-Json|Set-Content "$proof/BuildInvocation.json"
[IO.File]::AppendAllText("$root/LOG.md","`n2026-12-18 - Started RC15 full Shipping build, cook, package and installer after scoped earned route and shared raw-footprint verification. All prior candidates/profiles retained. Final fresh Priest and Paladin use one payload, sequential isolated profiles, explicit progress reporting and normal earned resources; no installation/publication.`n",[Text.Encoding]::ASCII)
& "$root/tools/release/BuildWindowsRelease.ps1" -Version 0.04 -OutputRoot $output
Copy-Item -LiteralPath $log -Destination "$proof/Build.log"
$installer=Get-Item "$output/Installer/AmuletsAndArmor-Setup-v0.04.exe"
[ordered]@{passed=$true;finishedUtc=[DateTime]::UtcNow.ToString('o');installer=$installer.FullName;bytes=$installer.Length;sha256=(Get-FileHash $installer.FullName -Algorithm SHA256).Hash;packageRoot="$output/Package-v0.04/Windows";installed=$false;published=$false}|ConvertTo-Json|Set-Content "$proof/BuildResult.json"

