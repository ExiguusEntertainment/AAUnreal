param(
 [Parameter(Mandatory)][ValidatePattern('^Editor[1-9][0-9]*$')][string]$FinalEditorSnapshotLabel,
 [Parameter(Mandatory)][string]$FinalFullRegressionVerification,
 [Parameter(Mandatory)][ValidateRange(448,100000)][int]$ExpectedCount,
 [Parameter(Mandatory)][string]$RecoveryTrailVerification
)
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$output='M:/CodexScratch/UnrealAA/SinglePlayer-20261217-RC26'
$proof="$root/ReviewArtifacts/SinglePlayer-20261217/RC26"
if((Test-Path -LiteralPath $output) -or (Test-Path -LiteralPath $proof)){throw 'Immutable RC26 candidate output or proof already exists.'}
$gate="$root/Saved/AgentWork/verify_rc26_inputs.py"
$gateArgs=@('--editor-label',$FinalEditorSnapshotLabel,'--full-regression-verification',$FinalFullRegressionVerification,'--expected-tests',"$ExpectedCount",'--recovery-trail-verification',$RecoveryTrailVerification)
python $gate @gateArgs
if($LASTEXITCODE -ne 0){throw 'Actual final regression/source/earned input gate failed.'}
python "$root/Saved/AgentWork/check_unreal_build_safety.py"
if($LASTEXITCODE -ne 0){throw 'Unreal process safety preflight failed.'}
$sourceCommit=(&git -C $root rev-parse HEAD).Trim()
if($LASTEXITCODE -ne 0 -or $sourceCommit -notmatch '^[0-9a-fA-F]{40}$'){throw 'Cannot identify actual frozen release source HEAD.'}
$null=New-Item -ItemType Directory -Path $output,$proof
python $gate @gateArgs --output "$proof/BuildInputs.json"
if($LASTEXITCODE -ne 0){throw 'Exclusive actual final inputs could not be frozen.'}
function Sha([string]$Path){(Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()}
function SaveExclusive([string]$Path,$Value){
 $bytes=(New-Object Text.UTF8Encoding($false)).GetBytes(($Value|ConvertTo-Json -Depth 12)+"`n")
 $file=[IO.File]::Open($Path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
 try{$file.Write($bytes,0,$bytes.Length)}finally{$file.Dispose()}
}
$builder="$root/tools/release/BuildWindowsRelease.ps1"
$log="$root/Saved/Logs/Release-v0.04-Build.log"
if(Test-Path -LiteralPath $log){Copy-Item -LiteralPath $log -Destination "$proof/Prior-Build.log"}
Copy-Item -LiteralPath $PSCommandPath -Destination "$proof/BuildProducer.ps1"
Copy-Item -LiteralPath $gate -Destination "$proof/InputGateProducer.py"
Copy-Item -LiteralPath $builder -Destination "$proof/Consumed-BuildWindowsRelease.ps1"
SaveExclusive "$proof/BuildInvocation.json" ([ordered]@{startedUtc=[DateTime]::UtcNow.ToString('o');sourceCommit=$sourceCommit;version='0.04';outputRoot=$output;editorLabel=$FinalEditorSnapshotLabel;requiredRecoveryTrailVerification=$RecoveryTrailVerification;historicalSource101ProofsOnly=$true;finalFullRegressionVerification=$FinalFullRegressionVerification;expectedRegressionCount=$ExpectedCount;historicalSource88ProofsOnly=$true;freshPaladin16AndPriest18All30AndReloadsStillRequired=$true;buildInputsSha256=Sha "$proof/BuildInputs.json";builderSha256=Sha $builder;producerSha256=Sha $PSCommandPath;inputGateSha256=Sha $gate;NoUBAAndMaxParallelActions4Verified=$true;purpose='RC26: current full448+ native tests including both actual successful L12 scripted collapse/rejoin and authored-turn30Hz source-support fixtures, and actual current v03 cold earned Priest16 L12 chapter through normal Town3, are mandatory. Death/recovery/collapse/Push events are observational only; any observed collapse must prove explicit retired old span without fake visits, native fall/health observations and grounded physical reach of unchanged anchor under existing20s bound. Anchors may belong to different actual source floors only with fresh physical source-floor support and unchanged original3D reach; no fixed anchor height, drop-volume weakening, grant, teleport or economic waiver is claimed. Source105 body-only proof and prior chapters are historical only with no current-module coverage. Build/cook/installer only; actual post-build snapshot/full tests still required. Fresh Priest18 FIRST then Paladin16 must each complete all30 maps and final reloads on RC26, then isolated installer smoke/uninstall and human review. No install or publication here.'})
$success=$false;$failure=$null
try {
 & $builder -Version 0.04 -OutputRoot $output
 if($LASTEXITCODE -ne 0){throw "Release builder process failed with exit $LASTEXITCODE."}
 python $gate @gateArgs --source-only
 if($LASTEXITCODE -ne 0){throw 'Frozen prebuild source-file hashes changed during release build.'}
 if((&git -C $root rev-parse HEAD).Trim() -cne $sourceCommit){throw 'Source HEAD changed during release build.'}
 $release=Get-Content -LiteralPath "$output/Package-v0.04/Windows/ReleaseBuild.json" -Raw|ConvertFrom-Json
 if($release.sourceCommit -cne $sourceCommit){throw 'Packaged source commit differs from frozen build invocation.'}
 $installer=Get-Item -LiteralPath "$output/Installer/AmuletsAndArmor-Setup-v0.04.exe"
 $success=$true
} catch {$failure=$_.Exception.Message} finally {
 if(Test-Path -LiteralPath $log){Copy-Item -LiteralPath $log -Destination "$proof/Build.log"}
 $result=[ordered]@{passed=$success;finishedUtc=[DateTime]::UtcNow.ToString('o');sourceCommit=$sourceCommit;failure=$failure;packageRoot="$output/Package-v0.04/Windows";installed=$false;published=$false;payloadVerificationPending=$true;buildCookInstallerOnly=$true;postBuildEditorRelinkVerificationPending=$true;unchangedPrebuildSourceHashesVerified=$success}
 if($success){$result.installer=$installer.FullName;$result.bytes=$installer.Length;$result.sha256=Sha $installer.FullName}
 SaveExclusive "$proof/BuildResult.json" $result
}
if(!$success){throw "RC26 build failed: $failure"}
Write-Output 'RC26 full build/cook/package/installer completed. Post-build Editor snapshot/full native regression, independent payload verification and fresh candidate campaigns remain required.'
