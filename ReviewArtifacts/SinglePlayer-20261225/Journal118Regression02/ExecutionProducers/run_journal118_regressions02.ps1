param(
 [Parameter(Mandatory)][string]$SourceSnapshot,
 [Parameter(Mandatory)][ValidateRange(449,1000)][int]$ExpectedTests,
 [ValidateRange(1,60)][int]$TimeoutMinutes=20
)
# Pre-package current-source full suite. The coordinator owns the one-native-process schedule.
$ErrorActionPreference='Stop'
$root=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..')).TrimEnd('\','/')
$name='Journal118Regression02'
$proof=Join-Path $root "ReviewArtifacts/SinglePlayer-20261225/$name"
$profile=Join-Path $root 'Saved/Loop13-Journal118Regression02-ShippingRehearsal'
$log=Join-Path $proof 'Native.log'
$matrix=Join-Path $root 'ReviewArtifacts/SinglePlayer-20261217/ClassMatrix/NativeEvidence.json'
$exe='M:/Games/UE_5.6/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
function Sha([string]$p){(Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash.ToLowerInvariant()}
function Save($o,[string]$p){if(Test-Path -LiteralPath $p){throw "Immutable evidence exists: $p"};$o|ConvertTo-Json -Depth 30|Set-Content -LiteralPath $p -Encoding UTF8}
if((Test-Path -LiteralPath $proof) -or (Test-Path -LiteralPath $profile)){throw 'Fresh regression evidence and isolated unit-fixture profile are required.'}
$snapshotPath=(Resolve-Path -LiteralPath $SourceSnapshot).Path
if([IO.Path]::GetFileName($snapshotPath) -cne 'Editor118-SourceInputs.json'){throw 'Pass the actual Editor118 path-keyed source snapshot.'}
$snapshot=Get-Content -LiteralPath $snapshotPath -Raw|ConvertFrom-Json
foreach($key in @('Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll','Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginalTests.dll')){
 if(!$snapshot.modules.PSObject.Properties[$key]){throw "Path-keyed Editor118 module is missing: $key"}
}
function AssertSource {
 $sourcePrefix='Plugins/AmuletsAndArmorPort/Source/'
 $actualSourceNames=@(Get-ChildItem -LiteralPath (Join-Path $root $sourcePrefix) -Recurse -File|ForEach-Object {$_.FullName.Substring($root.Length+1).Replace('\','/')}|Sort-Object)
 $snapshotSourceNames=@($snapshot.files.PSObject.Properties|Where-Object {$_.Name.StartsWith($sourcePrefix,[StringComparison]::Ordinal)}|ForEach-Object {$_.Name}|Sort-Object)
 if($actualSourceNames.Count -ne $snapshotSourceNames.Count -or @(Compare-Object -ReferenceObject $actualSourceNames -DifferenceObject $snapshotSourceNames).Count){throw 'Editor118 snapshot must enumerate every actual plugin Source file, including .cc and .inl; no omitted-source snapshot is accepted.'}
 foreach($group in @($snapshot.files,$snapshot.modules)){
  foreach($entry in $group.PSObject.Properties){
   $path=Join-Path $root $entry.Name
   if(!(Test-Path -LiteralPath $path -PathType Leaf) -or (Sha $path) -cne ([string]$entry.Value).ToLowerInvariant()){throw "Editor118 source/module changed: $($entry.Name)"}
  }
 }
 if((Sha $snapshotPath) -cne $snapshotHash){throw 'Editor118 snapshot bytes changed.'}
}
$snapshotHash=Sha $snapshotPath;AssertSource
python (Join-Path $PSScriptRoot 'check_unreal_build_safety.py')
if($LASTEXITCODE -ne 0){throw 'Another native game, test, cooker or build is active. No regression launched.'}
$null=New-Item -ItemType Directory -Path $proof,"$proof/LoadedSource","$proof/ExecutionProducers","$profile/Saved"
Copy-Item -LiteralPath $snapshotPath -Destination "$proof/Editor118-SourceInputs.json"
foreach($file in @('NativeWadReviewProgress.h','NativeWadReviewProgress.cpp','NativeWadPlayer.cpp')){
 Copy-Item -LiteralPath (Join-Path $root "Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/$file") -Destination "$proof/LoadedSource/$file"
}
Copy-Item -LiteralPath $PSCommandPath -Destination "$proof/ExecutionProducers/run_journal118_regressions02.ps1"
$verifier=Join-Path $PSScriptRoot 'verify_journal118_regressions02.py'
Copy-Item -LiteralPath $verifier -Destination "$proof/ExecutionProducers/verify_journal118_regressions02.py"
$matrixExisted=[bool](Test-Path -LiteralPath $matrix -PathType Leaf)
$matrixBefore=if($matrixExisted){[IO.File]::ReadAllBytes($matrix)}else{$null}
$matrixBeforeHash=if($matrixExisted){Sha $matrix}else{$null}
if($matrixExisted){[IO.File]::WriteAllBytes("$proof/ClassMatrix-Before.json",$matrixBefore)}
$options=@((Join-Path $root 'UnrealAA.uproject'),'-unattended','-NoEOS','-nosound','-ddc=InstalledNoZenLocalFallback',
 '-FixedSeed','-FORCELOGFLUSH',"-UserDir=$profile","-abslog=$log",'/Game/Maps/WadTown',
 '-TestExit=Automation Test Queue Empty','-ExecCmds=Automation RunTests AAOriginal.WAD',
 '-nullrhi','-NoZenAutoLaunch','-WadReviewProgress')
$options+=& (Join-Path $root 'scripts/native_review_network_arguments.ps1')
$quoted=($options|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
$run=$null;$pidValue=$null;$code=$null;$timedOut=$false;$forcedStop=$false;$started=[DateTime]::UtcNow
$sourceUnchanged=$false;$matrixRestored=$false;$errors=@();$journal=Join-Path $profile 'Saved/ReviewDamage.jsonl'
try {
 $run=Start-Process -FilePath $exe -ArgumentList $quoted -WorkingDirectory (Split-Path $exe) -WindowStyle Hidden -PassThru
 $pidValue=$run.Id;$null=$run.Handle
 Save ([ordered]@{schema=1;name=$name;pid=$pidValue;startedUtc=$started.ToString('o');profile=$profile;initiallyEmpty=$true;
  scope='Full native AAOriginal.WAD unit/fixture regressions with opt-in immediate journal; no campaign progress or fresh campaign acceptance.';
  declaredEditorBuild='Editor118';sourceSnapshot=$snapshotPath;sourceSnapshotSha256=$snapshotHash;snapshotHead=$snapshot.head;
  moduleHashes=$snapshot.modules;executable=$exe;executableSha256=Sha $exe;arguments=$options;log=$log;timeoutMinutes=$TimeoutMinutes;
  expectedTests=$ExpectedTests;matrixPath=$matrix;matrixExisted=$matrixExisted;matrixBeforeSha256=$matrixBeforeHash;
  runnerSha256=Sha $PSCommandPath;verifierSha256=Sha $verifier;damageJournal=$journal}) "$proof/Invocation.json"
 $deadline=$started.AddMinutes($TimeoutMinutes)
 while(!$run.WaitForExit(1000)){
  if([DateTime]::UtcNow -ge $deadline){$timedOut=$true;break}
 }
} finally {
 if($null -ne $run){
  if(!$run.HasExited){$forcedStop=$true;$run.Kill();$null=$run.WaitForExit(10000)}
  if($run.HasExited){$code=$run.ExitCode}
  $run.Dispose()
 }
 $finished=[DateTime]::UtcNow
 try {if(Test-Path -LiteralPath $journal -PathType Leaf){Copy-Item -LiteralPath $journal -Destination "$proof/ReviewDamage.jsonl"}}
 catch {$errors+=@($_.Exception.Message)}
 try {if(Test-Path -LiteralPath $matrix -PathType Leaf){Copy-Item -LiteralPath $matrix -Destination "$proof/ClassMatrix-NativeEvidence.json"}}
 catch {$errors+=@($_.Exception.Message)}
 try {
  if($matrixExisted){[IO.File]::WriteAllBytes($matrix,$matrixBefore);$matrixRestored=(Sha $matrix) -ceq $matrixBeforeHash}
  elseif(Test-Path -LiteralPath $matrix -PathType Leaf){
   if((Sha $matrix) -cne (Sha "$proof/ClassMatrix-NativeEvidence.json")){throw 'ClassMatrix changed concurrently; no removal attempted.'}
   Remove-Item -LiteralPath $matrix;$matrixRestored=!(Test-Path -LiteralPath $matrix)
  }else{$matrixRestored=$true}
 } catch {$errors+=@($_.Exception.Message)}
 try {AssertSource;$sourceUnchanged=$true} catch {$errors+=@($_.Exception.Message)}
 Save ([ordered]@{pid=$pidValue;observedExitCode=$code;nativeLaunched=($null -ne $pidValue);timedOut=$timedOut;forcedStop=$forcedStop;
  finishedUtc=$finished.ToString('o');sourceAndModulesUnchanged=$sourceUnchanged;historicalClassMatrixRestored=$matrixRestored;
  damageJournalArchived=[bool](Test-Path -LiteralPath "$proof/ReviewDamage.jsonl");errors=$errors;semanticAcceptancePending=$true}) "$proof/ProcessExit.json"
}
if($timedOut -or $forcedStop -or $code -ne 0 -or !$sourceUnchanged -or !$matrixRestored -or $errors.Count){throw 'Regression lifecycle/source protection failed; inspect immutable ProcessExit.json.'}
"Native regression process exited normally. Run the independent regression/journal verifier: $proof"
