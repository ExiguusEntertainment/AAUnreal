$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$output='M:/CodexScratch/UnrealAA/SinglePlayer-20261217-RC18'
$proof="$root/ReviewArtifacts/SinglePlayer-20261217/RC18"
if((Test-Path -LiteralPath $output) -or (Test-Path -LiteralPath $proof)){throw 'Immutable candidate output already exists.'}
foreach($name in @('EarnedPaladinL73Transit01','EarnedPaladinDestruction03')){
 $accepted=Get-Content -LiteralPath "$root/ReviewArtifacts/SinglePlayer-20261217/$name/Acceptance.json" -Raw|ConvertFrom-Json
 if(!$accepted.passed -or !$accepted.complete){throw "Required earned preflight did not pass: $name"}
}
$regression=Get-Content -LiteralPath "$root/ReviewArtifacts/SinglePlayer-20261217/AirborneTransitRegression01/Results.json" -Raw|ConvertFrom-Json
if(!$regression.passed -or !$regression.complete -or $regression.success -ne 429 -or $regression.failure -ne 0 -or $regression.native_crash){throw 'Full native regression failed.'}
$snapshot=Get-Content -LiteralPath "$root/ReviewArtifacts/SinglePlayer-20261217/Editor81-SourceInputs.json" -Raw|ConvertFrom-Json
foreach($entry in $snapshot.files.PSObject.Properties){if((Get-FileHash -LiteralPath (Join-Path $root $entry.Name) -Algorithm SHA256).Hash -ine $entry.Value){throw "Source changed after verified build: $($entry.Name)"}}
python "$root/Saved/AgentWork/check_unreal_build_safety.py"
if($LASTEXITCODE -ne 0){throw 'Unreal process safety preflight failed.'}
$null=New-Item -ItemType Directory -Path $output,$proof
$log="$root/Saved/Logs/Release-v0.04-Build.log"
if(Test-Path -LiteralPath $log){Copy-Item -LiteralPath $log -Destination "$proof/Prior-RC17-Build.log"}
[ordered]@{startedUtc=[DateTime]::UtcNow.ToString('o');sourceCommit=(&git -C $root rev-parse HEAD).Trim();version='0.04';outputRoot=$output;purpose='Frozen v0.04 candidate after all-action L73 shared survival admission, actual earlier Potions-to-Q5 return and paid final-adventure preflights, plus all 429 regressions. Unchanged game rules, flight/landing, owned resources, rune requirements, costs, chances, door/collision and rewards. Both final fresh classes and independent reloads must use this exact payload. Human play/listening/primary-upgrade and publication remain separate.'}|ConvertTo-Json|Set-Content "$proof/BuildInvocation.json"
[IO.File]::AppendAllText("$root/LOG.md","`n2026-12-24 - Started RC18 full Shipping build/cook/package/installer after both earned preflights and all 429 regressions. Prior candidates/profiles retained; final fresh Priest/Paladin pair and fresh-process reloads still required on one payload. No installation or publication claimed.`n",[Text.Encoding]::ASCII)
& "$root/tools/release/BuildWindowsRelease.ps1" -Version 0.04 -OutputRoot $output
Copy-Item -LiteralPath $log -Destination "$proof/Build.log"
$installer=Get-Item "$output/Installer/AmuletsAndArmor-Setup-v0.04.exe"
[ordered]@{passed=$true;finishedUtc=[DateTime]::UtcNow.ToString('o');installer=$installer.FullName;bytes=$installer.Length;sha256=(Get-FileHash -LiteralPath $installer.FullName -Algorithm SHA256).Hash;packageRoot="$output/Package-v0.04/Windows";installed=$false;published=$false}|ConvertTo-Json|Set-Content "$proof/BuildResult.json"
