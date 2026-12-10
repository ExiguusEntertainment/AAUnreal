param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$Name='L22Crossing-20261206-01'
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if($Name -notmatch '^L22Crossing-[A-Za-z0-9-]+$'){throw 'Use a unique L22Crossing- name'}
$package=(Resolve-Path -LiteralPath $PackageRoot).Path
$exe=Join-Path $package 'UnrealAA/Binaries/Win64/UnrealAA.exe'
$archive=Join-Path $root 'ReviewArtifacts/Loop13-Policies-20261206-01/Checkpoints'
$evidence=Join-Path $root "ReviewArtifacts/$Name"
$baseline=Join-Path $root "Saved/Loop13-${Name}-BaselineProfile"
$fixed=Join-Path $root "Saved/Loop13-${Name}-FixedProfile"
foreach($path in @($evidence,$baseline,$fixed)){if(Test-Path -LiteralPath $path){throw 'Focused crossing requires unique isolated directories'}}
New-Item -ItemType Directory -Path $evidence,"$baseline/Saved/SaveGames" | Out-Null
Copy-Item -Path "$archive/*" -Destination "$baseline/Saved/SaveGames"
$sources=@(Get-ChildItem -LiteralPath $archive -File | ForEach-Object {@{name=$_.Name;sha256=(Get-FileHash -LiteralPath $_.FullName).Hash}})
$manifest=[ordered]@{sourceCommit=(& git -C $root rev-parse HEAD).Trim();scope='Archived earned L22 continuation and actual closed-door checkpoint; no fresh campaign';maximumLaunches=3;actualLaunches=0;runnerSha256=(Get-FileHash -LiteralPath $PSCommandPath).Hash;executableSha256=(Get-FileHash -LiteralPath $exe).Hash;sourceArchive=$archive;sourceFiles=$sources;archives=@(Get-ChildItem -LiteralPath (Join-Path $package 'UnrealAA/Content/Paks') -File | Get-FileHash | Select-Object Path,Hash)}
$sourcePaths=@((& git -c core.safecrlf=false -C $root diff --name-only -- Plugins/AmuletsAndArmorPort/Source),(& git -C $root ls-files --others --exclude-standard -- Plugins/AmuletsAndArmorPort/Source)) | ForEach-Object {$_} | Where-Object {$_ -match '\.(cpp|h)$'} | Sort-Object -Unique
$manifest['candidateSourceFiles']=@($sourcePaths | ForEach-Object {@{path=$_;sha256=(Get-FileHash -LiteralPath (Join-Path $root $_)).Hash}})
function Frozen {
    if((Get-FileHash -LiteralPath $exe).Hash -ne $manifest.executableSha256){throw 'Executable changed between focused phases'}
    foreach($file in $sources){if((Get-FileHash -LiteralPath (Join-Path $archive $file.name)).Hash -ne $file.sha256){throw 'Original archived source changed'}}
    foreach($file in $manifest.archives){if((Get-FileHash -LiteralPath $file.Path).Hash -ne $file.Hash){throw 'Packaged content changed'}}
}
function Run-Case([string]$Label,[string]$Profile,[string]$Slot,[bool]$Observe) {
    Frozen
    if($manifest.actualLaunches -ge 3){throw 'Three focused launch limit reached'}
    $manifest.actualLaunches++
    $manifest | ConvertTo-Json -Depth 7 | Set-Content "$evidence/Invocation.json" -Encoding UTF8
    $output=Join-Path $evidence "$Label.png";$log=Join-Path $root "Saved/Logs/$Name-$Label.log"
    $options=@("/Game/Maps/L22`?WadLoad=$Slot",'-unattended','-nop4','-nosplash','-NoEOS','-nosound','-nullrhi','-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-stdout','-FullStdOutLogOutput',"-UserDir=$($Profile.Replace('\','/'))","-abslog=$($log.Replace('\','/'))",'-TestExit=Native WAD port review finished',"-ExecCmds=AA.ExportNativeWadPortReview namedquestl22crossing $($output.Replace('\','/')) 512")
    if($Observe){$options+='-WadL22CrossingObserveOnly'}
    $arguments=($options | ForEach-Object {'"'+$_+'"'}) -join ' '
    $reviewRuntime = & (Join-Path $PSScriptRoot 'get_native_review_launch.ps1') -Executable $exe -LogPath $log
    $arguments += ' ' + (($reviewRuntime.Arguments | ForEach-Object { '"' + $_.Replace('"','\"') + '"' }) -join ' ')
    $game = Start-Process -FilePath $reviewRuntime.Executable -ArgumentList $arguments -WorkingDirectory (Split-Path -Parent $reviewRuntime.Executable) -WindowStyle Hidden -PassThru -RedirectStandardOutput ($log+'.stdout') -RedirectStandardError ($log+'.stderr')
    $null=$game.Handle;$deadline=[DateTime]::UtcNow.AddMinutes($(if($Observe){6}else{2}))
    @{processId=$game.Id;profile=$Profile;slot=$Slot;observeOnly=$Observe;startedUtc=[DateTime]::UtcNow.ToString('o')} | ConvertTo-Json | Set-Content "$evidence/$Label-process.json" -Encoding UTF8
    try{while(!$game.WaitForExit(1000)){if([DateTime]::UtcNow -gt $deadline){throw 'Focused crossing phase deadline exceeded'}};$exitCode=$game.ExitCode}
    finally{if(!$game.HasExited){Stop-Process -Id $game.Id -Force}}
    $text=Get-Content -LiteralPath $log -Raw
    Get-Content -LiteralPath $log | Where-Object {$_ -match 'LogTemp:' -and $_.Length -lt 1400} | ForEach-Object {$_.TrimEnd()} | Set-Content "$evidence/$Label-events.log" -Encoding UTF8
    $proof=Get-Content ([IO.Path]::ChangeExtension($output,'json')) -Raw | ConvertFrom-Json
    if($exitCode -ne 0 -or !$proof.passed -or !$proof.complete -or $text -match 'LogTemp: Error:|Fatal error|WAD player defeated at' -or $text -notmatch 'Native WAD port review finished'){throw "$Label did not pass; see $log"}
    if($Observe -and (!$proof.reproduced_closed_door -or $proof.crossed -or $proof.ceiling -ne 296 -or !$proof.level_blocks_capsule -or $proof.viewed_door -ne 101)){throw 'Baseline did not confirm the actual closed source door and both collision/ray tests'}
    if(!$Observe -and (!$proof.crossed -or $proof.point -ne 72 -or $proof.normal_E_reopens -lt 1)){throw 'Fixed crossing did not prove normal E reopening and actual point 72 arrival'}
    Frozen
    Write-Output "Passed focused $Label"
}
Run-Case 'Baseline' $baseline 'NativeWadNamedL22Review' $true
$blocked=Join-Path $baseline 'Saved/SaveGames/NativeWadL22ClosedCrossing.sav'
$blockedHash=(Get-FileHash -LiteralPath $blocked).Hash
New-Item -ItemType Directory -Path "$fixed/Saved/SaveGames" | Out-Null
Copy-Item -Path "$baseline/Saved/SaveGames/*" -Destination "$fixed/Saved/SaveGames"
if((Get-FileHash -LiteralPath "$fixed/Saved/SaveGames/NativeWadL22ClosedCrossing.sav").Hash -ne $blockedHash){throw 'Actual blocked checkpoint was not copied exactly'}
Run-Case 'Fixed' $fixed 'NativeWadL22ClosedCrossing' $false
@{passed=$true;complete=$true;freshCampaignLaunches=0;focusedLaunches=$manifest.actualLaunches;sameExecutableAndContent=$true;actualBlockedCheckpointSha256=$blockedHash;stoppedAtPoint=72;scope='Controlled normal pause confirms timed closure, then the actual blocked save crosses through normal E; no full L22/quest/campaign completion claim'} | ConvertTo-Json | Set-Content "$evidence/Review.json" -Encoding UTF8
