param(
 [Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9][A-Za-z0-9-]{2,80}$')][string]$Name,
 [Parameter(Mandatory)][string]$SourceSnapshot,
 [string[]]$TestPath=@(),
 [switch]$FullMilestone,
 [ValidateRange(0,100000)][int]$ExpectedTests=0,
 [ValidateRange(0,60)][int]$TimeoutMinutes=0,
 [string]$EditorExecutable='M:/Games/UE_5.6/Engine/Binaries/Win64/UnrealEditor-Cmd.exe',
 [switch]$ValidateOnly
)
# Examples (run after the matching Editor build):
# ./scripts/verify_native_iteration.ps1 -Name Fix123-Target01 -SourceSnapshot <snapshot> -TestPath AAOriginal.WAD.Campaign.One,AAOriginal.WAD.Campaign.Two
# ./scripts/verify_native_iteration.ps1 -Name RC28-Full01 -SourceSnapshot <snapshot> -FullMilestone -ExpectedTests 449
# Exact names and explicit trailing * prefixes are supported; targeted runs never silently select the full suite.
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..')).TrimEnd('\','/')
$proof=Join-Path $root "ReviewArtifacts/NativeIteration/$Name"
$profile=Join-Path $root "Saved/Loop13-NativeIteration-$Name-ShippingRehearsal"
$python=Join-Path $PSScriptRoot 'verify_native_iteration.py'
$network=Join-Path $PSScriptRoot 'native_review_network_arguments.ps1'
$store=Join-Path $PSScriptRoot 'review_evidence_store.py'
$snapshot=(Resolve-Path -LiteralPath $SourceSnapshot).Path
$matrix=Join-Path $root 'ReviewArtifacts/SinglePlayer-20261217/ClassMatrix/NativeEvidence.json'
$lockPath=Join-Path $root 'Saved/NativeIteration.lock'
function Need([bool]$ok,[string]$message){if(!$ok){throw $message}}
function Sha([string]$path){(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()}
function Save($value,[string]$path){
 $bytes=(New-Object Text.UTF8Encoding($false)).GetBytes(($value|ConvertTo-Json -Depth 35)+"`n")
 $file=[IO.File]::Open($path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::Read)
 try{$file.Write($bytes,0,$bytes.Length)}finally{$file.Dispose()}
}
function NoReparse([string]$path){
 $next=[IO.Path]::GetFullPath($path)
 while($next){if(Test-Path -LiteralPath $next){Need (!((Get-Item -LiteralPath $next -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) "Reparse path refused: $next"};$parent=[IO.Path]::GetDirectoryName($next);if(!$parent -or $parent -eq $next){break};$next=$parent}
}
function InvokeCheck([string[]]$CheckArguments){& python -B $python @CheckArguments;if($LASTEXITCODE -ne 0){throw "Native iteration check failed: $($CheckArguments[0])"}}
foreach($path in @($root,$proof,$profile,$matrix,$lockPath,(Join-Path $root 'Plugins/AmuletsAndArmorPort/Source'))){NoReparse $path}
Need (!(Test-Path -LiteralPath $proof) -and !(Test-Path -LiteralPath $profile)) 'A fresh proof name and isolated profile are required; failed attempts are never reused.'
if($TimeoutMinutes -eq 0){$TimeoutMinutes=if($FullMilestone){20}else{5}}
$null=New-Item -ItemType Directory -Path $proof
Copy-Item -LiteralPath $PSCommandPath -Destination (Join-Path $proof 'Producer.ps1')
Copy-Item -LiteralPath $python -Destination (Join-Path $proof 'Verifier.py')
Copy-Item -LiteralPath $snapshot -Destination (Join-Path $proof 'SourceSnapshot.json')
$selectionPath=Join-Path $proof 'Selection.json'
$selectArgs=@('selection','--expected',[string]$ExpectedTests,'--output',$selectionPath)
if($FullMilestone){$selectArgs+='--full'}else{foreach($test in $TestPath){$selectArgs+=@('--test-path',$test)}}
InvokeCheck $selectArgs
$selected=Get-Content -LiteralPath $selectionPath -Raw|ConvertFrom-Json
$before=Join-Path $proof 'InputsBefore.json';$after=Join-Path $proof 'InputsAfter.json';$manifest=Join-Path $proof 'ConsumedPaths.json'
InvokeCheck @('inputs','--root',$root,'--snapshot',$snapshot,'--output',$before,'--manifest',$manifest)
$pins=Get-Content -LiteralPath $before -Raw|ConvertFrom-Json
$snapshotPin=Sha $snapshot;$producerPin=Sha $PSCommandPath;$verifierPin=Sha $python;$networkPin=Sha $network
if($ValidateOnly){
 Save ([ordered]@{schema=1;prepared=$true;nativeLaunched=$false;semanticVerificationPassed=$false;name=$Name;selection=$selected;sourceSnapshotSha256=$snapshotPin;sourceFilesChecked=$pins.sourceFiles;modulesChecked=$pins.modulesChecked;scope='Preflight only; no native test result or full milestone acceptance.'}) (Join-Path $proof 'PreparedOnly.json')
 Write-Output "Prepared native iteration selection/input checks only: $proof";return
}
Need (Test-Path -LiteralPath $EditorExecutable -PathType Leaf) 'Configured UnrealEditor-Cmd executable is unavailable.'
Need (Test-Path -LiteralPath $store -PathType Leaf) 'The persistent evidence-store utility is required before native execution.'
$storePin=Sha $store
$busy=@(Get-Process -ErrorAction SilentlyContinue|Where-Object {$_.ProcessName -like 'UnrealAA*' -or $_.ProcessName -like 'UnrealEditor*' -or $_.ProcessName -like 'AutomationTool*' -or $_.ProcessName -like 'UnrealBuildTool*'})
Need ($busy.Count -eq 0) 'Another native game/editor/cooker/build is active; no tests launched.'
$dotnetBuild=@(Get-CimInstance Win32_Process -Filter "Name='dotnet.exe'"|Where-Object {$_.CommandLine -match 'UnrealBuildTool|AutomationTool'})
Need ($dotnetBuild.Count -eq 0) 'A dotnet Unreal build/cooker is active; no tests launched.'
Need (!(Test-Path -LiteralPath $lockPath)) 'Another iteration owns NativeIteration.lock; inspect that exact attempt rather than reusing it.'
$lockOwned=$false;$lockPin=$null;$run=$null;$pidValue=$null;$exitCode=$null;$nativeExited=$false;$timedOut=$false;$forcedStop=$false
$consumedReceipt=$null;$consumedReceiptPin=$null
$matrixExisted=Test-Path -LiteralPath $matrix -PathType Leaf;$matrixBytes=if($matrixExisted){[IO.File]::ReadAllBytes($matrix)}else{$null}
$matrixBeforePin=if($matrixExisted){Sha $matrix}else{$null};$matrixRestored=$false;$errors=@()
$watch=[Diagnostics.Stopwatch]::StartNew();$started=[DateTime]::UtcNow;$exePin=Sha $EditorExecutable
try {
 Save ([ordered]@{ownerPid=$PID;name=$Name;proof=$proof;startedUtc=$started.ToString('o')}) $lockPath;$lockOwned=$true;$lockPin=Sha $lockPath
 $manifestValue=Get-Content -LiteralPath $manifest -Raw|ConvertFrom-Json
 $manifestValue.paths+=@($PSCommandPath,$python,$network,$store)
 $manifestValue|ConvertTo-Json -Depth 8|Set-Content -LiteralPath $manifest -Encoding UTF8
 & python -B $store --store-root (Join-Path $root 'ReviewArtifacts/EvidenceObjects/sha256') --receipt (Join-Path $proof 'ConsumedInputs.json') --input-manifest $manifest --root $root --provenance "NativeIteration:$Name"
 Need ($LASTEXITCODE -eq 0) 'Exact compiled inputs could not be preserved; no native process launched.'
 $consumedReceipt=Join-Path $proof 'ConsumedInputs.json';$consumedReceiptPin=Sha $consumedReceipt
 & python -B $store --store-root (Join-Path $root 'ReviewArtifacts/EvidenceObjects/sha256') --verify-receipt $consumedReceipt --receipt-sha256 $consumedReceiptPin --root $root
 Need ($LASTEXITCODE -eq 0) 'Consumed-input object readback failed; no native process launched.'
 InvokeCheck @('inputs','--root',$root,'--snapshot',$snapshot,'--output',(Join-Path $proof 'InputsAtLaunch.json'))
 foreach($pin in @(@($snapshot,$snapshotPin),@($PSCommandPath,$producerPin),@($python,$verifierPin),@($network,$networkPin),@($store,$storePin))){Need ((Sha $pin[0]) -ceq $pin[1]) "Execution input changed before launch: $($pin[0])"}
 $null=New-Item -ItemType Directory -Path $profile
 if($matrixExisted){[IO.File]::WriteAllBytes((Join-Path $proof 'ClassMatrix-Before.json'),$matrixBytes)}
 $log=Join-Path $proof 'Native.log'
 $options=@((Join-Path $root 'UnrealAA.uproject'),'/Game/Maps/WadTown','-unattended','-nosplash','-NoEOS','-nosound','-nullrhi','-NoZenAutoLaunch','-ddc=InstalledNoZenLocalFallback','-FixedSeed','-FORCELOGFLUSH',"-UserDir=$profile","-abslog=$log",'-TestExit=Automation Test Queue Empty',"-ExecCmds=Automation RunTests $($selected.nativeFilter)")
 $networkOptions=@(& $network)
 $expectedNetwork=@('-UDPMESSAGING_TRANSPORT_ENABLE=0','-ini:Engine:[/Script/UdpMessaging.UdpMessagingSettings]:EnableTransport=False','-ini:Engine:[/Script/UdpMessaging.UdpMessagingSettings]:EnabledByDefault=False','-ini:Engine:[/Script/TcpMessaging.TcpMessagingSettings]:EnableTransport=False')
 Need ($networkOptions.Count -eq 4 -and @($networkOptions|Where-Object {$_ -cnotin $expectedNetwork}).Count -eq 0 -and @($expectedNetwork|Where-Object {$_ -cnotin $networkOptions}).Count -eq 0) 'Unexpected network-helper output; no native tests launched.'
 $options+=$networkOptions
 Save ([ordered]@{schema=1;name=$Name;startedUtc=$started.ToString('o');profile=$profile;initiallyEmpty=$true;requestedTests=$selected.requested;nativeFilter=$selected.nativeFilter;fullMilestone=[bool]$FullMilestone;expectedTests=$ExpectedTests;timeoutMinutes=$TimeoutMinutes;sourceSnapshotSha256=$snapshotPin;sourceFilesChecked=$pins.sourceFiles;moduleHashes=$pins.modules;consumedInputReceipt=$consumedReceipt;consumedInputReceiptSha256=$consumedReceiptPin;executable=$EditorExecutable;executableSha256=$exePin;arguments=$options;runnerSha256=$producerPin;verifierSha256=$verifierPin;networkHelperSha256=$networkPin;scope=$selected.scope;simulatedSeconds=$null;historicalClassMatrixExisted=$matrixExisted;historicalClassMatrixBeforeSha256=$matrixBeforePin}) (Join-Path $proof 'Invocation.json')
 $line=($options|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
 $watch.Restart()
 $run=Start-Process -FilePath $EditorExecutable -ArgumentList $line -WorkingDirectory (Split-Path $EditorExecutable) -WindowStyle Hidden -PassThru
 $null=$run.Handle;$pidValue=$run.Id
 Save ([ordered]@{pid=$pidValue;startedUtc=[DateTime]::UtcNow.ToString('o')}) (Join-Path $proof 'NativeProcess.json')
 while(!$run.WaitForExit(1000)){if($watch.Elapsed.TotalMinutes -ge $TimeoutMinutes){$timedOut=$true;break}}
} catch {$errors+=@($_.Exception.Message)}
finally {
 if($null -ne $run){
  if(!$run.HasExited){
   $forcedStop=$true
   & (Join-Path $env:SystemRoot 'System32/taskkill.exe') /PID $run.Id /T /F 2>&1|Out-Null
   $null=$run.WaitForExit(10000)
  }
  $nativeExited=$run.HasExited;if($nativeExited){$exitCode=$run.ExitCode}else{$errors+=@('Owned native process did not exit after bounded tree cleanup.')};$run.Dispose()
 }
 $watch.Stop()
 try {
  if($null -ne $pidValue -and !$nativeExited){throw 'Native process still active; ClassMatrix restoration deferred to its recorded attempt.'}
  if(Test-Path -LiteralPath $matrix -PathType Leaf){Copy-Item -LiteralPath $matrix -Destination (Join-Path $proof 'ClassMatrix-Actual.json')}
  if($matrixExisted){[IO.File]::WriteAllBytes($matrix,$matrixBytes);$matrixRestored=(Sha $matrix) -ceq $matrixBeforePin}
  elseif(Test-Path -LiteralPath $matrix -PathType Leaf){
   Need ((Sha $matrix) -ceq (Sha (Join-Path $proof 'ClassMatrix-Actual.json'))) 'ClassMatrix changed concurrently; no removal attempted.'
   Remove-Item -LiteralPath $matrix;$matrixRestored=!(Test-Path -LiteralPath $matrix)
  }else{$matrixRestored=$true}
 }catch{$errors+=@($_.Exception.Message)}
 try{InvokeCheck @('inputs','--root',$root,'--snapshot',$snapshot,'--output',$after)}catch{$errors+=@($_.Exception.Message);if(!(Test-Path -LiteralPath $after)){Save ([ordered]@{passed=$false;errors=@($_.Exception.Message)}) $after}}
 foreach($pin in @(@($snapshot,$snapshotPin),@($PSCommandPath,$producerPin),@($python,$verifierPin),@($network,$networkPin),@($store,$storePin),@($EditorExecutable,$exePin))){try{Need ((Sha $pin[0]) -ceq $pin[1]) "Execution input changed: $($pin[0])"}catch{$errors+=@($_.Exception.Message)}}
 if($null -ne $consumedReceiptPin){try{Need ((Sha $consumedReceipt) -ceq $consumedReceiptPin) 'Consumed-input receipt metadata changed.'}catch{$errors+=@($_.Exception.Message)}}
 if($lockOwned){try{Need ((Sha $lockPath) -ceq $lockPin) 'Owned iteration lock changed; not removed.';Remove-Item -LiteralPath $lockPath}catch{$errors+=@($_.Exception.Message)}}
 Save ([ordered]@{schema=1;nativePid=$pidValue;nativeLaunched=($null -ne $pidValue);nativeExitCode=$exitCode;nativeExited=$nativeExited;timedOut=$timedOut;forcedStop=$forcedStop;finishedUtc=[DateTime]::UtcNow.ToString('o');wallClockSeconds=if($null -ne $pidValue){$watch.Elapsed.TotalSeconds}else{$null};simulatedSeconds=$null;historicalClassMatrixRestored=$matrixRestored;errors=$errors}) (Join-Path $proof 'ProcessExit.json')
}
InvokeCheck @('results','--log',(Join-Path $proof 'Native.log'),'--selection',$selectionPath,'--process',(Join-Path $proof 'ProcessExit.json'),'--before',$before,'--after',$after,'--output',(Join-Path $proof 'Verification.json'))
Write-Output "Native iteration semantic verification passed: $proof"
