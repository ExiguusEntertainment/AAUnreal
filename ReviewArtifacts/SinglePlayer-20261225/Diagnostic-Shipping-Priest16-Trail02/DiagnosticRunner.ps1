param(
 [Parameter(Mandatory)][ValidatePattern('^Diagnostic-Shipping-Priest16-[A-Za-z0-9-]+$')][string]$Name,
 [Parameter(Mandatory)][string]$DiagnosticExecutable,
 [Parameter(Mandatory)][string]$DiagnosticBuildLog,
 [Parameter(Mandatory)][string]$SourceSnapshot,
 [ValidateRange(1,180)][int]$TimeoutMinutes=66
)
# Preparation only. A HYBRID DIAGNOSTIC, never a candidate/release/fresh acceptance runner.
$ErrorActionPreference='Stop'
$global:LASTEXITCODE=0 # Existing runtime stager preserves this caller status under StrictMode.
Set-StrictMode -Version Latest
$root='F:/lshields/UnrealAA/UnrealAA'
$base='M:/CodexScratch/UnrealAA/SinglePlayer-20261217-RC24/Package-v0.04/Windows'
$baseProof="$root/ReviewArtifacts/SinglePlayer-20261217/RC24"
$sourceFailure="$root/ReviewArtifacts/Loop13-Shipping-Priest-20261217-16"
$work="M:/CodexScratch/UnrealAA/$Name"
$clone="$work/HybridSource/Windows"
$proof="$root/ReviewArtifacts/SinglePlayer-20261225/$Name"
$profile="$root/Saved/Loop13-$Name-ShippingRehearsalProfile"
$nativeRelative='UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe'
$moduleRelative='Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll'
function Need([bool]$condition,[string]$message){if(!$condition){throw $message}}
function Sha([string]$path){(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()}
function ReadJson([string]$path){Get-Content -LiteralPath $path -Raw|ConvertFrom-Json}
function Full([string]$path){[IO.Path]::GetFullPath($path).TrimEnd('\','/')}
function SaveExclusive($object,[string]$path){
 $bytes=(New-Object Text.UTF8Encoding($false)).GetBytes(($object|ConvertTo-Json -Depth 35)+"`n")
 $stream=[IO.File]::Open($path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::Read)
 try{$stream.Write($bytes,0,$bytes.Length)}finally{$stream.Dispose()}
}
$busy=@(Get-Process -ErrorAction SilentlyContinue|Where-Object {$_.ProcessName -like 'UnrealAA*' -or $_.ProcessName -like 'UnrealEditor*' -or $_.ProcessName -like 'AutomationTool*' -or $_.ProcessName -like 'UnrealBuildTool*'})
Need ($busy.Count -eq 0) 'Another native review/editor/build is active; root must schedule this diagnostic separately.'
foreach($path in @($work,$proof,$profile)){Need (!(Test-Path -LiteralPath $path)) "Diagnostic output/profile must be exclusive and new: $path"}
$diagnosticExe=(Resolve-Path -LiteralPath $DiagnosticExecutable).Path
$buildLog=(Resolve-Path -LiteralPath $DiagnosticBuildLog).Path
$snapshotPath=(Resolve-Path -LiteralPath $SourceSnapshot).Path
Need ([IO.Path]::GetFileName($diagnosticExe) -ceq 'UnrealAA-Win64-Shipping.exe') 'Supply the actual newly compiled Shipping native executable.'
Need (!(Full $diagnosticExe).StartsWith((Full $base)+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)) 'New diagnostic executable must be separate from the sealed RC24 base.'
$baseMetadata=ReadJson "$base/ReleaseBuild.json"
$verified=ReadJson "$baseProof/PayloadVerification.json"
Need ($verified.passed -is [bool] -and $verified.passed -and $verified.packageOnly -is [bool] -and !$verified.packageOnly -and $verified.payloadFilesChecked -eq 33) 'Require full passed sealed RC24 payload evidence.'
Need ($verified.releaseBuild.sourceCommit -ceq $baseMetadata.sourceCommit -and (Full $verified.packageRoot) -ieq (Full $base)) 'RC24 base source/package proof binding differs.'
$snapshot=ReadJson $snapshotPath
Need ($snapshot.modules.PSObject.Properties[$moduleRelative] -ne $null) 'Supplied snapshot must identify its actual production Editor DLL.'
$productionSourcePins=[ordered]@{}
foreach($row in $snapshot.files.PSObject.Properties){if($row.Name -notlike '*/AAOriginalTests/*'){Need ((Sha (Join-Path $root $row.Name)) -ceq ([string]$row.Value).ToLowerInvariant()) "Actual production source differs from supplied diagnostic snapshot: $($row.Name)";$productionSourcePins[$row.Name]=([string]$row.Value).ToLowerInvariant()}}
$exePin=Sha $diagnosticExe;$logPin=Sha $buildLog;$snapshotPin=Sha $snapshotPath
$snapshotProductionPin=([string]$snapshot.modules.PSObject.Properties[$moduleRelative].Value).ToLowerInvariant()
$observedProductionPin=Sha (Join-Path $root $moduleRelative)
$failureInvocation=ReadJson "$sourceFailure/Invocation.json"
$failureProcess=ReadJson "$sourceFailure/Campaign-process.json"
Need ($failureInvocation.characterClass -ceq 'Priest' -and $failureInvocation.configuration -ceq 'Shipping') 'Require actual failed Priest16 Shipping launch evidence.'
$options=@($failureProcess.launchArguments|ForEach-Object {[string]$_})
Need ($options[0] -ceq '/Game/Maps/WadTown?WadCampaignVerification' -and @($options|Where-Object {$_ -ceq '-WadShippingRehearsal=campaign'}).Count -eq 1) 'Failed Priest16 campaign bridge/mode differs.'
foreach($flag in @('-unattended','-nosound','-nullrhi','-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-WadReviewFireWand','-WadReviewLogicalTownViewport','-WadReviewLogicalCampaignViewport','-WadReviewProgress')){Need ($options -ccontains $flag) "Source Priest16 launch is missing exact flag $flag"}
Need (@($options|Where-Object {$_ -match '(?i)^-(ExecCmds|TestExit)=' -or $_ -ceq '-WadReviewPaladin' -or $_ -match '(?i)Wad(?:Items|XP|Health|Mana|Attributes|Load)='}).Count -eq 0) 'Source flags contain startup commands/advancement/load or a different class.'
$network=@(& "$root/scripts/native_review_network_arguments.ps1")
foreach($flag in $network){Need ($options -ccontains $flag) "Original Priest16 network-disabling flag missing: $flag"}
$basePins=[ordered]@{}
foreach($row in $verified.payloadHashes.PSObject.Properties){
 $path=Full (Join-Path $base $row.Name)
 Need ($path.StartsWith((Full $base)+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)) 'Unsafe sealed RC24 payload path.'
 Need ((Sha $path) -ceq ([string]$row.Value).ToLowerInvariant()) "Sealed RC24 base changed: $($row.Name)"
 $basePins[$row.Name]=([string]$row.Value).ToLowerInvariant()
}
Need ($basePins.Count -eq 33 -and @(Get-ChildItem -LiteralPath $base -Recurse -File).Count -eq 34) 'Exact RC24 base census differs.'
$manifestPin=Sha "$base/SHA256SUMS.txt"
$receiptPin=Sha "$baseProof/PayloadVerification.json"
$sourcePins=[ordered]@{diagnosticExecutable=$exePin;diagnosticBuildLog=$logPin;sourceSnapshot=$snapshotPin;sourceFailureInvocation=Sha "$sourceFailure/Invocation.json";sourceFailureProcess=Sha "$sourceFailure/Campaign-process.json";runner=Sha $PSCommandPath;runtimeStager=Sha "$root/scripts/stage_native_review_runtime.ps1";launchHelper=Sha "$root/scripts/get_native_review_launch.ps1";networkArguments=Sha "$root/scripts/native_review_network_arguments.ps1"}
$null=New-Item -ItemType Directory -Path $clone,$proof,"$profile/Saved"
# Only ordinary copies. Never write to, link into, or alter the sealed candidate.
# Replace release metadata/manifest with explicit diagnostic-only documents so stable /E staging cannot retain stale release identity.
foreach($row in $basePins.GetEnumerator()){
 if(([string]$row.Key).Replace('\','/') -in @('ReleaseBuild.json',$nativeRelative)){continue}
 $target=Join-Path $clone $row.Key;$null=New-Item -ItemType Directory -Path (Split-Path $target) -Force
 Copy-Item -LiteralPath (Join-Path $base $row.Key) -Destination $target
 Need ((Sha $target) -ceq $row.Value) "Hybrid copied base bytes differ: $($row.Key)"
}
$null=New-Item -ItemType Directory -Path (Split-Path (Join-Path $clone $nativeRelative)) -Force
Copy-Item -LiteralPath $diagnosticExe -Destination (Join-Path $clone $nativeRelative)
Need ((Sha (Join-Path $clone $nativeRelative)) -ceq $exePin) 'Hybrid native executable copy differs.'
$hybrid=[ordered]@{schema=1;diagnosticOnly=$true;hybrid=$true;releaseCandidate=$false;releaseAcceptanceClaimed=$false;freshCampaignAcceptanceClaimed=$false;createdUtc=[DateTime]::UtcNow.ToString('o');name=$Name;basePackage=$base;baseReleaseBuild=$baseMetadata;baseReleaseMetadataAppliesToDiagnosticExecutable=$false;basePayloadVerificationSha256=$receiptPin;baseManifestSha256=$manifestPin;base33FileHashes=$basePins;omittedBaseFiles=@();replacedBaseFiles=@($nativeRelative,'ReleaseBuild.json','SHA256SUMS.txt');actualDiagnosticExecutable=$diagnosticExe;actualDiagnosticExecutableSha256=$exePin;diagnosticBuildLog=$buildLog;diagnosticBuildLogSha256=$logPin;diagnosticSourceSnapshot=$snapshotPath;diagnosticSourceSnapshotSha256=$snapshotPin;diagnosticSnapshotRecordedHead=$snapshot.head;wholeSuppliedSnapshotArchivedIndependently=$true;comparedProductionSourceHashes=$productionSourcePins;testSourceHashesComparedToLiveWorkspace=$false;editorModuleIsShippingExecutable=$false;snapshotProductionModuleSha256=$snapshotProductionPin;observedProductionModuleSha256=$observedProductionPin;productionModuleEqualsSuppliedSnapshot=($observedProductionPin -ceq $snapshotProductionPin);binaryReproducibilityOrBuildLogSuccessInferred=$false;scope='Hybrid Shipping telemetry: exact RC24 cooked base content plus separately supplied newly compiled diagnostic Shipping executable. Original RC24 ReleaseBuild source identity applies only to base bytes, never to the diagnostic executable.'}
SaveExclusive $hybrid "$clone/HybridDiagnostic.json"
SaveExclusive $hybrid "$clone/ReleaseBuild.json"
[IO.File]::WriteAllText("$clone/SHA256SUMS.txt", "HYBRID DIAGNOSTIC ONLY - NOT A RELEASE MANIFEST. See HybridDiagnostic.json for independent RC24 base hashes and actual diagnostic executable binding.`r`n",[Text.Encoding]::ASCII)
foreach($pair in @(@($PSCommandPath,'DiagnosticRunner.ps1'),@($buildLog,'DiagnosticBuild.log'),@($snapshotPath,'DiagnosticSourceSnapshot.json'),@("$base/ReleaseBuild.json",'BaseRC24-ReleaseBuild.json'),@("$base/SHA256SUMS.txt",'BaseRC24-SHA256SUMS.txt'),@("$baseProof/PayloadVerification.json",'BaseRC24-PayloadVerification.json'),@("$sourceFailure/Invocation.json",'SourcePriest16-Invocation.json'),@("$sourceFailure/Campaign-process.json",'SourcePriest16-Campaign-process.json'),@("$clone/HybridDiagnostic.json",'HybridDiagnostic.json'))){Copy-Item -LiteralPath $pair[0] -Destination (Join-Path $proof $pair[1])}
$log="$proof/Native.log"
Need (@($options|Where-Object {$_ -like '-UserDir=*'}).Count -eq 1 -and @($options|Where-Object {$_ -like '-abslog=*'}).Count -eq 1) 'Source launch must have one UserDir and one log.'
$options=@($options|ForEach-Object {if($_ -like '-UserDir=*'){"-UserDir=$profile"}elseif($_ -like '-abslog=*'){"-abslog=$log"}else{$_}})
$runtime=& "$root/scripts/get_native_review_launch.ps1" -Executable (Join-Path $clone $nativeRelative) -LogPath $log -Configuration Shipping
Need ($runtime.ExecutableSha256 -ieq $exePin) 'Stable runtime diagnostic executable differs.'
Copy-Item -LiteralPath $runtime.RecordPath -Destination "$proof/LaunchRecord.json"
$runtimeRoot=(ReadJson $runtime.RecordPath).runtimePackageRoot
Need ((Sha "$runtimeRoot/ReleaseBuild.json") -ceq (Sha "$clone/ReleaseBuild.json") -and (Sha "$runtimeRoot/SHA256SUMS.txt") -ceq (Sha "$clone/SHA256SUMS.txt")) 'Stable runtime retained stale release metadata instead of diagnostic-only documents.'
$line=($options|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
$run=$null;$pidValue=$null;$code=$null;$timedOut=$false;$forcedStop=$false;$started=[DateTime]::UtcNow;$progressStamp=$null;$partialProgressReads=0
try {
 $run=Start-Process -FilePath $runtime.Executable -ArgumentList $line -WorkingDirectory (Split-Path $runtime.Executable) -WindowStyle Hidden -PassThru -RedirectStandardOutput "$proof/Native.stdout.log" -RedirectStandardError "$proof/Native.stderr.log"
 $null=$run.Handle;$pidValue=$run.Id
 SaveExclusive ([ordered]@{schema=1;diagnosticOnly=$true;hybrid=$true;releaseCandidate=$false;freshCampaignAcceptanceClaimed=$false;pid=$pidValue;startedUtc=$started.ToString('o');profile=$profile;initiallyEmpty=$true;sourcePriest16Process="$sourceFailure/Campaign-process.json";actualExe=$runtime.Executable;actualExeSha256=$exePin;arguments=$options;sourcePins=$sourcePins;hybridMetadataSha256=Sha "$clone/HybridDiagnostic.json";scope=$hybrid.scope}) "$proof/DiagnosticInvocation.json"
 $deadline=$started.AddMinutes($TimeoutMinutes)
 while(!$run.WaitForExit(1000)){
  $progress="$profile/Saved/ShippingRehearsal/ReviewProgress.json"
  if(Test-Path -LiteralPath $progress){
   try{$item=Get-Item -LiteralPath $progress;$stamp="$($item.Length):$($item.LastWriteTimeUtc.Ticks)";if($stamp -ne $progressStamp){$raw=Get-Content -LiteralPath $progress -Raw;$null=$raw|ConvertFrom-Json;[IO.File]::AppendAllText("$proof/NativeProgress.jsonl",($raw|ConvertFrom-Json|ConvertTo-Json -Depth 30 -Compress)+"`n",(New-Object Text.UTF8Encoding($false)));$progressStamp=$stamp}}catch{$partialProgressReads++}
  }
  if([DateTime]::UtcNow -ge $deadline){$timedOut=$true;break}
 }
} finally {
 if($null -ne $run){if(!$run.HasExited){$forcedStop=$true;$run.Kill();$null=$run.WaitForExit(10000)};if($run.HasExited){$code=$run.ExitCode};$run.Dispose()}
 SaveExclusive ([ordered]@{schema=1;diagnosticOnly=$true;pid=$pidValue;observedExitCode=$code;timedOut=$timedOut;forcedStop=$forcedStop;finishedUtc=[DateTime]::UtcNow.ToString('o');partialProgressReads=$partialProgressReads;releaseAcceptanceClaimed=$false;freshCampaignAcceptanceClaimed=$false}) "$proof/DiagnosticProcessExit.json"
 foreach($file in @(Get-ChildItem -LiteralPath "$profile/Saved" -Recurse -File|Where-Object {$_.Extension -in @('.json','.jsonl')})){$relative=$file.FullName.Substring((Full $profile).Length+1).Replace('\','/');Copy-Item -LiteralPath $file.FullName -Destination (Join-Path $proof ('Profile-'+$relative.Replace('/','__')))}
 $baseUnchanged=$true
 foreach($row in $basePins.GetEnumerator()){if((Sha (Join-Path $base $row.Key)) -cne $row.Value){$baseUnchanged=$false}}
 $baseUnchanged=$baseUnchanged -and (Sha "$base/SHA256SUMS.txt") -ceq $manifestPin -and (Sha "$baseProof/PayloadVerification.json") -ceq $receiptPin -and @(Get-ChildItem -LiteralPath $base -Recurse -File).Count -eq 34
 $inputsUnchanged=(Sha $diagnosticExe) -ceq $exePin -and (Sha $buildLog) -ceq $logPin -and (Sha $snapshotPath) -ceq $snapshotPin
 foreach($row in $productionSourcePins.GetEnumerator()){if((Sha (Join-Path $root $row.Key)) -cne $row.Value){$inputsUnchanged=$false}}
 $nativeReport=$null;$nativeReportParseError=$null;if(Test-Path "$profile/Saved/ShippingRehearsal.json"){try{$nativeReport=ReadJson "$profile/Saved/ShippingRehearsal.json"}catch{$nativeReportParseError=$_.Exception.Message}}
 SaveExclusive ([ordered]@{schema=1;diagnosticOnly=$true;hybrid=$true;releaseCandidate=$false;freshCampaignAcceptanceClaimed=$false;fullNativeRegressionAcceptanceClaimed=$false;releaseAcceptanceClaimed=$false;finishedUtc=[DateTime]::UtcNow.ToString('o');pid=$pidValue;normalNativeExit=($null -ne $code -and $code -eq 0 -and !$timedOut -and !$forcedStop);sealedRC24Base33HashesUnchanged=$baseUnchanged;diagnosticInputBytesUnchanged=$inputsUnchanged;nativeReport=$nativeReport;nativeReportParseError=$nativeReportParseError;profile=$profile;hybridSource=$clone;scope=$hybrid.scope;installerLaunched=$false;published=$false}) "$proof/DiagnosticSummary.json"
 Need ($baseUnchanged -and $inputsUnchanged) 'Sealed base or diagnostic input binding changed; diagnostic is not accepted.'
}
if($timedOut -or $forcedStop -or $null -eq $code -or $code -ne 0){throw 'Diagnostic native process failed/timed out; preserve telemetry. No release/fresh acceptance is implied.'}
Write-Output "Hybrid Shipping diagnostic exited. Inspect $proof/DiagnosticSummary.json; this is not candidate or fresh acceptance."
