[CmdletBinding()]
param(
 [Parameter(Mandatory)][ValidateSet('Package','Installer')][string]$Phase,
 [Parameter(Mandatory)][string]$OutputRoot,
 [Parameter(Mandatory)][ValidatePattern('^[0-9a-fA-F]{40}$')][string]$ExpectedSourceCommit,
 [string]$ProjectRoot=(Split-Path -Parent $PSScriptRoot),
 [string]$EngineRoot='M:/Games/UE_5.6',
 [ValidatePattern('^\d+\.\d+$')][string]$Version='0.04',
 [ValidateRange(449,100000)][int]$ExpectedTests=449,
 [ValidateRange(1,100000)][int]$ExpectedPayloadFiles=33,
 [string]$SourceSnapshot,
 [string]$RegressionVerification,
 [string[]]$ScopedAcceptance=@(),
 [string]$PackageRoot,
 [string]$FreshCampaignAcceptance,
 [string]$ReloadAcceptance,
 [string]$PostBuildSourceSnapshot,
 [string]$PostBuildRegressionVerification,
 [switch]$ValidateOnly
)
# Two stages; existing BuildWindowsRelease.ps1 and its callers are unchanged.
$ErrorActionPreference='Stop';$global:LASTEXITCODE=0
Set-StrictMode -Version Latest
function Need([bool]$ok,[string]$message){if(!$ok){throw $message}}
function Yes($value){return ($value -is [bool] -and $value)}
function No($value){return ($value -is [bool] -and !$value)}
function Full([string]$path){Need (![string]::IsNullOrWhiteSpace($path)) 'An explicit path is required.';[IO.Path]::GetFullPath($path).TrimEnd('\','/')}
function Same([string]$a,[string]$b){return ((Full $a) -ieq (Full $b))}
function Below([string]$a,[string]$b){return (Full $a).StartsWith((Full $b)+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)}
function Sha([string]$path){(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()}
function Read([string]$path,[string]$purpose){Need (![string]::IsNullOrWhiteSpace($path) -and (Test-Path -LiteralPath $path -PathType Leaf)) "Missing $purpose receipt/file: $path";Get-Content -LiteralPath $path -Raw|ConvertFrom-Json}
function Save($object,[string]$path){$bytes=(New-Object Text.UTF8Encoding($false)).GetBytes(($object|ConvertTo-Json -Depth 50)+"`n");$stream=[IO.File]::Open($path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::Read);try{$stream.Write($bytes,0,$bytes.Length)}finally{$stream.Dispose()}}
function HashesEqual($a,$b){$left=@($a.PSObject.Properties);$right=@($b.PSObject.Properties);if($left.Count -ne $right.Count){return $false};foreach($row in $left){$other=$b.PSObject.Properties[$row.Name];if(!$other -or ([string]$other.Value).ToLowerInvariant() -cne ([string]$row.Value).ToLowerInvariant()){return $false}};return $true}
function NativeGuard {Need (@(Get-Process -ErrorAction SilentlyContinue|Where-Object {$_.ProcessName -like 'UnrealAA*' -or $_.ProcessName -like 'UnrealEditor*' -or $_.ProcessName -like 'UnrealBuildTool*' -or $_.ProcessName -like 'AutomationTool*'}).Count -eq 0) 'Another native game/editor/build is active.'}
$root=Full $ProjectRoot;$output=Full $OutputRoot;$commit=$ExpectedSourceCommit.ToLowerInvariant()
Need ($output -ine [IO.Path]::GetPathRoot($output).TrimEnd('\','/')) 'OutputRoot cannot be a drive root.'
$evidence=Join-Path $output 'Verification';$packageReceipt=Join-Path $evidence 'PackagePreparation.json'
$maps=@(30,301,531,31,22,25,20,60,64,65,34,151,152,153,231,75,10,12,51,52,41,44,74,73,72,32,71,70,61,40)
function CheckSource($snapshot){
 $prefix='Plugins/AmuletsAndArmorPort/Source/'
 $actual=@(Get-ChildItem -LiteralPath (Join-Path $root $prefix) -Recurse -File|ForEach-Object {$_.FullName.Substring($root.Length+1).Replace('\','/')}|Sort-Object)
 $expected=@($snapshot.files.PSObject.Properties|Where-Object {$_.Name.StartsWith($prefix,[StringComparison]::Ordinal)}|ForEach-Object {$_.Name}|Sort-Object)
 Need ($actual.Count -gt 0 -and $actual.Count -eq $expected.Count -and @(Compare-Object $actual $expected).Count -eq 0) 'Source snapshot must enumerate every plugin Source file, including .cc/.inl.'
 foreach($row in $snapshot.files.PSObject.Properties){$path=Full (Join-Path $root $row.Name);Need ((Below $path $root) -and (Sha $path) -ceq ([string]$row.Value).ToLowerInvariant()) "Frozen source changed: $($row.Name)"}
}
function CheckRegression([string]$snapshotPath,[string]$regressionPath){
 $snapshot=Read $snapshotPath 'source snapshot';$regression=Read $regressionPath 'full native regression'
 Need ($snapshot.head -ceq $commit) 'Full native source snapshot HEAD differs from the requested frozen commit.'
 if($regression.PSObject.Properties['fullMilestone'] -or $regression.PSObject.Properties['nativeExitCode'] -or $regression.PSObject.Properties['testsCompleted']){Need ($regression.PSObject.Properties['fullMilestone'] -and (Yes $regression.fullMilestone)) 'NativeIteration packaging acceptance requires an actual full milestone; targeted results cannot promote a package.'}
 Need ((Yes $regression.passed) -and (Yes $regression.complete) -and $regression.native_exit_code -eq 0 -and (No $regression.native_crash) -and $regression.tests_passed -eq $ExpectedTests) 'Actual full native regression/count must pass.'
 Need ($regression.source_snapshot_sha256 -ceq (Sha $snapshotPath) -and (HashesEqual $regression.module_hashes $snapshot.modules) -and $regression.source_files_verified -eq @($snapshot.files.PSObject.Properties).Count) 'Full native regression snapshot/module/source census binding differs.'
 Need ($snapshot.modules.PSObject.Properties['Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll'] -and $snapshot.modules.PSObject.Properties['Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginalTests.dll']) 'Both production/test Editor modules must be bound.'
 CheckSource $snapshot
 foreach($row in $snapshot.modules.PSObject.Properties){Need ((Sha (Join-Path $root $row.Name)) -ceq ([string]$row.Value).ToLowerInvariant()) "Actual loaded module differs: $($row.Name)"}
 return $snapshot
}
function CheckPackage([string]$path){
 $metadata=Read (Join-Path $path 'ReleaseBuild.json') 'package metadata'
 Need ($metadata.sourceCommit -ceq $commit -and $metadata.version -ceq $Version -and $metadata.configuration -ceq 'Shipping' -and $metadata.platform -ceq 'Win64' -and (No $metadata.rehearsal)) 'Package source/version/Shipping identity differs.'
 $manifest=Join-Path $path 'SHA256SUMS.txt';Need (Test-Path -LiteralPath $manifest -PathType Leaf) 'Missing exact package manifest.'
 $hashes=[ordered]@{}
 foreach($line in Get-Content -LiteralPath $manifest){Need ($line -cmatch '^([0-9a-fA-F]{64}) \*(.+)$') 'Invalid package manifest row.';$pin=$Matches[1].ToLowerInvariant();$relative=$Matches[2].Replace('\','/');$file=Full (Join-Path $path $relative);Need ((Below $file $path) -and !$hashes.Contains($relative) -and (Test-Path -LiteralPath $file -PathType Leaf)) 'Unsafe/missing/duplicate manifest file.';Need ((Sha $file) -ceq $pin) "Manifest hash differs: $relative";$hashes[$relative]=$pin}
 $files=@(Get-ChildItem -LiteralPath $path -Recurse -File)
 Need ($hashes.Count -eq $ExpectedPayloadFiles -and $files.Count -eq $hashes.Count+1) 'Package exact file census differs.'
 foreach($file in $files){$relative=$file.FullName.Substring((Full $path).Length+1).Replace('\','/');Need ($relative -ceq 'SHA256SUMS.txt' -or $hashes.Contains($relative)) 'Unexpected unsealed package file.'}
 foreach($relative in @('UnrealAA.exe','UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe','Engine/Extras/Redist/en-us/vc_redist.x64.exe')){Need ($hashes.Contains($relative)) "Missing required staged file: $relative"}
 return [pscustomobject]@{Metadata=$metadata;Hashes=$hashes;ManifestSha256=Sha $manifest;ReleaseBuildSha256=Sha (Join-Path $path 'ReleaseBuild.json');ExecutableSha256=Sha (Join-Path $path 'UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe')}
}
function CheckPayloadIdentity($payload,$checked){
 Need ($payload.sourceCommit -ceq $commit -and $payload.exe -ceq $checked.ExecutableSha256 -and $payload.release_manifest_sha256 -ceq $checked.ReleaseBuildSha256) 'Campaign/reload payload source or executable differs.'
 $paks=@(Get-ChildItem -LiteralPath (Join-Path $PackageRoot 'UnrealAA/Content/Paks') -File)
 Need ($paks.Count -gt 0 -and $paks.Count -eq @($payload.archives.PSObject.Properties).Count) 'Campaign/reload content archive census differs.'
 foreach($pak in $paks){$row=$payload.archives.PSObject.Properties[$pak.Name];Need ($row -and (Sha $pak.FullName) -ceq ([string]$row.Value).ToLowerInvariant()) 'Campaign/reload content archive hash differs.'}
}
function CheckEvidence($rows){Need (@($rows).Count -gt 0) 'Missing independent native evidence rows.';foreach($row in $rows){Need ((Sha $row.path) -ceq $row.sha256) "Accepted native evidence changed: $($row.path)"}}
if($Phase -ceq 'Package'){
 Need (!(Test-Path -LiteralPath $output)) 'Package stage requires an exclusive new OutputRoot.'
 $snapshot=CheckRegression $SourceSnapshot $RegressionVerification
 Need ($ScopedAcceptance.Count -gt 0) 'Current scoped native preflight acceptance receipt(s) are required.'
 foreach($path in $ScopedAcceptance){$accept=Read $path 'scoped native preflight';Need ((Yes $accept.passed) -and (Yes $accept.complete) -and $accept.sourceSnapshotSha256 -ceq (Sha $SourceSnapshot) -and $accept.recordedLoadedModuleSha256 -ceq $snapshot.modules.PSObject.Properties['Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll'].Value -and $accept.fullRegressionVerificationSha256 -ceq (Sha $RegressionVerification) -and $accept.fullRegressionTests -eq $ExpectedTests) 'Scoped preflight must pass against this exact current full regression/source/module.'}
 if($ValidateOnly){'Package preflight passed; no files written or tools launched.';return}
 NativeGuard
 $actualHead=(& git -C $root rev-parse HEAD).Trim();Need ($LASTEXITCODE -eq 0 -and $actualHead -ceq $commit) 'Frozen actual source HEAD differs.'
 $project=Join-Path $root 'UnrealAA.uproject';$uat=Join-Path $EngineRoot 'Engine/Build/BatchFiles/RunUAT.bat';$notes=Join-Path $root "tools/release/ReleaseNotes-v$Version.txt"
 foreach($path in @($project,$uat,$notes)){Need (Test-Path -LiteralPath $path -PathType Leaf) "Missing package input: $path"}
 Need ((Get-Content -LiteralPath (Join-Path $root 'Config/DefaultGame.ini') -Raw) -match ('(?m)^ProjectVersion='+[regex]::Escape($Version)+'\s*$')) 'ProjectVersion differs.'
 $null=New-Item -ItemType Directory -Path $evidence
 Copy-Item -LiteralPath $PSCommandPath -Destination (Join-Path $evidence 'PackageProducer.ps1')
 Copy-Item -LiteralPath $SourceSnapshot -Destination (Join-Path $evidence 'PreBuildSourceSnapshot.json')
 Copy-Item -LiteralPath $RegressionVerification -Destination (Join-Path $evidence 'PreBuildRegression-Verification.json')
 $scoped=@();for($i=0;$i -lt $ScopedAcceptance.Count;$i++){$name=('ScopedAcceptance-{0:d2}.json' -f $i);Copy-Item -LiteralPath $ScopedAcceptance[$i] -Destination (Join-Path $evidence $name);$scoped+=@([ordered]@{path=$ScopedAcceptance[$i];archive=$name;sha256=Sha $ScopedAcceptance[$i]})}
 $archive=Join-Path $output "Package-v$Version";$stage=Join-Path $output "Stage-v$Version";$log=Join-Path $evidence 'Package-Build.log'
 $cookOptions=@('-nosplash','-nosound','-NoEOS','-ddc=InstalledNoZenLocalFallback','-NoZenAutoLaunch')+@(& (Join-Path $root 'scripts/native_review_network_arguments.ps1'))
 $options=@('BuildCookRun',"-project=$project",'-noP4','-platform=Win64','-clientconfig=Shipping','-build','-cook','-stage','-pak','-prereqs','-archive',"-archivedirectory=$archive","-stagingdirectory=$stage",'-ddc=InstalledNoZenLocalFallback','-NoZenAutoLaunch',('-AdditionalCookerOptions='+($cookOptions -join ' ')),'-UbtArgs=-NoUBA -MaxParallelActions=4','-NoUBA','-utf8output')
 $started=[DateTime]::UtcNow
 Save ([ordered]@{startedUtc=$started.ToString('o');sourceCommit=$commit;scope='Build/cook/package only; installer and all later acceptance pending';arguments=$options;expectedTests=$ExpectedTests;producerSha256=Sha $PSCommandPath}) (Join-Path $evidence 'PackageInvocation.json')
 try{
  & $uat @options 2>&1|Tee-Object -FilePath $log
  Need ($LASTEXITCODE -eq 0) 'BuildCookRun failed.'
  CheckSource $snapshot
  Need ((& git -C $root rev-parse HEAD).Trim() -ceq $commit) 'Source HEAD changed during packaging.'
  $PackageRoot=Join-Path $archive 'Windows';Need (Test-Path -LiteralPath $PackageRoot -PathType Container) 'Missing packaged Windows directory.'
  Copy-Item -LiteralPath $notes -Destination (Join-Path $PackageRoot "README-v$Version.txt")
  Save ([ordered]@{version=$Version;sourceCommit=$commit;engine='Unreal Engine 5.6';platform='Win64';configuration='Shipping';rehearsal=$false;builtUtc=[DateTime]::UtcNow.ToString('o')}) (Join-Path $PackageRoot 'ReleaseBuild.json')
  $lines=@(Get-ChildItem -LiteralPath $PackageRoot -Recurse -File|Sort-Object FullName|ForEach-Object {(Sha $_.FullName)+' *'+$_.FullName.Substring((Full $PackageRoot).Length+1)})
  [IO.File]::WriteAllLines((Join-Path $PackageRoot 'SHA256SUMS.txt'),$lines,[Text.Encoding]::ASCII)
  $checked=CheckPackage $PackageRoot
  Save ([ordered]@{schema=1;passed=$true;complete=$true;scope='Build/cook/package and integrity only; no campaign/installer/human acceptance';sourceCommit=$commit;version=$Version;packageRoot=Full $PackageRoot;expectedTests=$ExpectedTests;payloadFiles=$ExpectedPayloadFiles;sourceSnapshotSha256=Sha $SourceSnapshot;regressionVerificationSha256=Sha $RegressionVerification;scopedAcceptances=$scoped;producerSha256=Sha $PSCommandPath;payloadManifestSha256=$checked.ManifestSha256;releaseBuildSha256=$checked.ReleaseBuildSha256;executableSha256=$checked.ExecutableSha256;payloadHashes=$checked.Hashes;startedUtc=$started.ToString('o');finishedUtc=[DateTime]::UtcNow.ToString('o');postBuildRelinkRegressionPending=$true;freshPairAndReloadsPending=$true;installerPending=$true;installed=$false;published=$false}) $packageReceipt
 }catch{Save ([ordered]@{passed=$false;complete=$false;finishedUtc=[DateTime]::UtcNow.ToString('o');sourceCommit=$commit;failure=$_.Exception.Message;installerNotRun=$true;published=$false}) (Join-Path $evidence 'PackageFailure.json');throw}
 'Package frozen. Run post-build full native regression, both fresh campaigns, and both final reloads before Installer phase.';return
}
# Installer validation is intentionally before compiler discovery or any output mutation.
$prepared=Read $packageReceipt 'package preparation'
Need ((Yes $prepared.passed) -and (Yes $prepared.complete) -and $prepared.sourceCommit -ceq $commit -and $prepared.version -ceq $Version -and $prepared.expectedTests -eq $ExpectedTests -and $prepared.payloadFiles -eq $ExpectedPayloadFiles) 'Package preparation/source/count differs.'
Need (![string]::IsNullOrWhiteSpace($PackageRoot) -and (Same $PackageRoot $prepared.packageRoot) -and (Below $PackageRoot $output)) 'Explicit verified PackageRoot differs from frozen preparation.'
$checked=CheckPackage $PackageRoot
Need ($prepared.payloadManifestSha256 -ceq $checked.ManifestSha256 -and $prepared.releaseBuildSha256 -ceq $checked.ReleaseBuildSha256 -and $prepared.executableSha256 -ceq $checked.ExecutableSha256 -and (HashesEqual $prepared.payloadHashes ([pscustomobject]$checked.Hashes))) 'Frozen package bytes changed.'
Need (@($prepared.scopedAcceptances).Count -gt 0) 'Package preparation must retain current scoped preflight receipt(s).'
$pre=Read (Join-Path $evidence 'PreBuildSourceSnapshot.json') 'pre-build source snapshot'
Need ((Sha (Join-Path $evidence 'PreBuildSourceSnapshot.json')) -ceq $prepared.sourceSnapshotSha256 -and (Sha (Join-Path $evidence 'PreBuildRegression-Verification.json')) -ceq $prepared.regressionVerificationSha256 -and (Sha (Join-Path $evidence 'PackageProducer.ps1')) -ceq $prepared.producerSha256) 'Original package/source/regression producer binding changed.'
foreach($row in $prepared.scopedAcceptances){Need ((Sha (Join-Path $evidence $row.archive)) -ceq $row.sha256) 'Frozen scoped acceptance changed.'}
$post=CheckRegression $PostBuildSourceSnapshot $PostBuildRegressionVerification
Need ((HashesEqual $pre.files $post.files) -and $post.head -ceq $commit) 'Post-build full native tests must use identical source and frozen package HEAD.'
$fresh=Read $FreshCampaignAcceptance 'fresh two-class campaign acceptance'
Need ((Yes $fresh.passed) -and $fresh.scope -ceq 'fresh two-class Shipping campaign and coherent package only') 'Fresh two-class campaign acceptance must actually pass.'
$reload=Read $ReloadAcceptance 'final two-class reload acceptance'
Need ((Yes $reload.passed) -and $reload.scope -ceq 'Fresh two-class Shipping campaigns plus actual fresh-process final reloads only' -and $reload.fresh_acceptance.sha256 -ceq (Sha $FreshCampaignAcceptance)) 'Final reload acceptance must pass and bind this actual fresh pair.'
CheckPayloadIdentity $fresh.payload $checked;CheckPayloadIdentity $reload.payload $checked
Need (@($fresh.classes).Count -eq 2 -and @($reload.classes).Count -eq 2) 'Both independent fresh classes and final reloads are required.'
foreach($class in @('Priest','Paladin')){
 $rows=@($fresh.classes|Where-Object {$_.class -ceq $class});$restarts=@($reload.classes|Where-Object {$_.class -ceq $class})
 Need ($rows.Count -eq 1 -and $restarts.Count -eq 1) 'Fresh/reload classes are missing or duplicated.'
 $row=$rows[0];$restart=$restarts[0];$id=if($class -ceq 'Priest'){4}else{8}
 Need ($row.class_id -eq $id -and $row.health -gt 0 -and (($row.maps_unique|Sort-Object -Unique)-join ',') -ceq (($maps|Sort-Object)-join ',')) 'Fresh class must finish alive on all30 actual source maps.'
 Need ((Yes $restart.passed) -and $restart.class_id -eq $id -and (Same $row.profile $restart.profile) -and (Yes $restart.stable_player_options_equal) -and (Yes $restart.original_final_aliases_unchanged) -and (($restart.worlds|Sort-Object)-join ',') -ceq (($maps|ForEach-Object {"/Game/Maps/L$_"}|Sort-Object)-join ',')) 'Same-profile full native final reload differs.'
 foreach($flag in @('final_alias_matches_continuous_witness','all_30_worlds_deep_equal','normal_result_dismissal_no_extra_reward','recorded_town_transactions_validated','recorded_retries_validated')){Need ($restart.native_deep_checks -ccontains $flag) 'Final reload lacks required actual native deep-state check.'}
 CheckEvidence $row.evidence;CheckEvidence $restart.evidence
 foreach($slot in @('NativeWadLoop13ObservedFinal','NativeWadCampaignTown6Review')){$save=$row.final_saves.PSObject.Properties[$slot];Need ($save -and (Sha $save.Value.path) -ceq $save.Value.sha256 -and (Get-Item -LiteralPath $save.Value.path).Length -eq $save.Value.bytes) 'Original accepted final save bytes changed.'}
}
$installerRoot=Join-Path $output 'Installer';$installerReceipt=Join-Path $evidence 'InstallerPreparation.json'
Need (!(Test-Path -LiteralPath $installerRoot) -and !(Test-Path -LiteralPath $installerReceipt)) 'Installer output/receipt must be new; no silent retry.'
if($ValidateOnly){'Installer preflight passed; no files written or tools launched.';return}
NativeGuard
$iscc=@((Join-Path $env:LOCALAPPDATA 'Programs/Inno Setup 6/ISCC.exe'),'C:/Program Files (x86)/Inno Setup 6/ISCC.exe','C:/Program Files/Inno Setup 6/ISCC.exe')|Where-Object {Test-Path -LiteralPath $_ -PathType Leaf}|Select-Object -First 1
Need (![string]::IsNullOrWhiteSpace($iscc)) 'Existing Inno Setup 6 compiler is required.'
$iss=Join-Path $root 'tools/release/AmuletsAndArmor.iss';Need (Test-Path -LiteralPath $iss -PathType Leaf) 'Existing installer .iss is missing.'
$null=New-Item -ItemType Directory -Path $installerRoot
Copy-Item -LiteralPath $PSCommandPath -Destination (Join-Path $evidence 'InstallerProducer.ps1')
$started=[DateTime]::UtcNow;$code=$null;$run=$null
$options=@("/DAppVersion=$Version","/DStageDir=$PackageRoot","/DOutputDir=$installerRoot",$iss)
$line=($options|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
Save ([ordered]@{schema=1;startedUtc=$started.ToString('o');sourceCommit=$commit;packagePreparationSha256=Sha $packageReceipt;installerProducerSha256=Sha $PSCommandPath;freshCampaignAcceptanceSha256=Sha $FreshCampaignAcceptance;reloadAcceptanceSha256=Sha $ReloadAcceptance;postBuildRegressionSha256=Sha $PostBuildRegressionVerification;isccSha256=Sha $iscc;installerScriptSha256=Sha $iss;arguments=$options}) (Join-Path $evidence 'InstallerInvocation.json')
try{
 $run=Start-Process -FilePath $iscc -ArgumentList $line -WindowStyle Hidden -PassThru -RedirectStandardOutput (Join-Path $evidence 'InstallerCompiler.log') -RedirectStandardError (Join-Path $evidence 'InstallerCompiler.stderr')
 $null=$run.Handle;$deadline=[DateTime]::UtcNow.AddMinutes(60)
 while(!$run.WaitForExit(1000)){if([DateTime]::UtcNow -ge $deadline){$run.Kill();$run.WaitForExit();throw 'Own Inno compiler exceeded60 minutes.'}}
 $code=$run.ExitCode;Need ($code -eq 0) 'Installer compiler failed.'
 $again=CheckPackage $PackageRoot;Need ($again.ManifestSha256 -ceq $checked.ManifestSha256) 'Tested package changed during installer compression.'
 $installer=Join-Path $installerRoot "AmuletsAndArmor-Setup-v$Version.exe";Need ((Test-Path -LiteralPath $installer -PathType Leaf) -and (Get-Item -LiteralPath $installer).Length -gt 0) 'Compiler did not produce a nonempty installer.'
 $pin=Sha $installer;[IO.File]::WriteAllText($installer+'.sha256',$pin+' *'+[IO.Path]::GetFileName($installer)+"`r`n",[Text.Encoding]::ASCII)
 Save ([ordered]@{schema=1;passed=$true;complete=$true;scope='Installer compilation/integrity after independently accepted two-class fresh campaigns and final reloads only';sourceCommit=$commit;packageRoot=Full $PackageRoot;packagePreparationSha256=Sha $packageReceipt;installerProducerSha256=Sha $PSCommandPath;freshCampaignAcceptanceSha256=Sha $FreshCampaignAcceptance;reloadAcceptanceSha256=Sha $ReloadAcceptance;postBuildSourceSnapshotSha256=Sha $PostBuildSourceSnapshot;postBuildRegressionSha256=Sha $PostBuildRegressionVerification;payloadManifestSha256=$checked.ManifestSha256;executableSha256=$checked.ExecutableSha256;installer=$installer;installerBytes=(Get-Item -LiteralPath $installer).Length;installerSha256=$pin;compilerExitCode=$code;compilerStartedUtc=$started.ToString('o');compilerFinishedUtc=[DateTime]::UtcNow.ToString('o');compilerSeconds=([DateTime]::UtcNow-$started).TotalSeconds;isolatedInstallSmokeAndUninstallStillRequired=$true;humanReviewPending=$true;installed=$false;published=$false}) $installerReceipt
}catch{Save ([ordered]@{passed=$false;complete=$false;finishedUtc=[DateTime]::UtcNow.ToString('o');sourceCommit=$commit;compilerExitCode=$code;failure=$_.Exception.Message;installed=$false;published=$false}) (Join-Path $evidence 'InstallerFailure.json');throw}finally{if($null -ne $run){$run.Dispose()}}
'Installer compiled from the unchanged tested package. Isolated install/smoke/uninstall and human review remain mandatory.'
