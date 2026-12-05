param([ValidateRange(1,5)][int]$Attempt=1)
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$evidence="$root/ReviewArtifacts/L30-Focused-20261205"
$source="$root/Saved/Loop13-Fresh-20261205-20Profile/Saved/SaveGames"
$slot='NativeWadCheckpointReview'
$exe="$root/Saved/Builds/L30Focused-20261205/Windows/UnrealAA/Binaries/Win64/UnrealAA.exe"
$ledgerPath="$evidence/Review.json"
$profile="$root/Saved/Loop13L30Focused-20261205-$Attempt"
New-Item -ItemType Directory -Path $evidence -Force | Out-Null
$seedHash=(Get-FileHash -LiteralPath "$source/$slot.sav").Hash
if(Test-Path -LiteralPath $ledgerPath){
    $ledger=Get-Content -LiteralPath $ledgerPath -Raw | ConvertFrom-Json
    if($ledger.attempts.Count -ge 5 -or @($ledger.attempts | Where-Object passed).Count -gt 0){throw 'Review has reached its stop condition; no further launch allowed'}
    if($Attempt -ne $ledger.attempts.Count+1 -or $seedHash -ne $ledger.sourceCheckpointSha256){throw 'Attempt sequence or original checkpoint changed'}
}else{
    if($Attempt -ne 1){throw 'First launch must be attempt 1'}
    $ledger=[pscustomobject]@{scope='Remaining L30 route only, resumed actual earned post-switch checkpoint; not a full level from spawn or a campaign proof';maximumAttempts=5;sourceCheckpoint="$source/$slot.sav";sourceCheckpointSha256=$seedHash;attempts=@()}
}
if(Test-Path -LiteralPath $profile){throw 'Attempt profile already exists; refusing to reuse it'}
New-Item -ItemType Directory -Path "$profile/Saved/SaveGames" | Out-Null
Copy-Item -Path "$source/*" -Destination "$profile/Saved/SaveGames"
if((Get-FileHash -LiteralPath "$profile/Saved/SaveGames/$slot.sav").Hash -ne $seedHash){throw 'Checkpoint copy mismatch'}
$log="$root/Saved/Logs/L30-Focused-20261205-$Attempt.log"
$record=[pscustomobject]@{attempt=$Attempt;startedUtc=[DateTime]::UtcNow.ToString('o');profile=$profile;log=$log;executableSha256=(Get-FileHash -LiteralPath $exe).Hash;sourceCppSha256=(Get-FileHash -LiteralPath "$root/Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/NativeWadGameplayReview.cpp").Hash;processId=0;passed=$false;outcome='Reserved launch';elapsedSeconds=0;originalCheckpointUnchanged=$true}
$ledger.attempts=@($ledger.attempts)+$record
$ledger | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ledgerPath -Encoding UTF8
$options=@("/Game/Maps/L30?WadLoad=$slot",'-unattended','-nop4','-nosplash','-NoEOS','-nosound','-nullrhi','-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-stdout','-FullStdOutLogOutput',"-UserDir=$profile","-abslog=$log",'-TestExit=Native WAD port review finished',"-ExecCmds=AA.ExportNativeWadPortReview namedl30checkpoint $evidence/Attempt-$Attempt.png 512")
$native=($options | ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
$timer=[Diagnostics.Stopwatch]::StartNew()
$game=$null
try{
    $game=Start-Process -FilePath $exe -ArgumentList $native -WorkingDirectory (Split-Path -Parent $exe) -WindowStyle Hidden -PassThru -RedirectStandardOutput ($log+'.stdout') -RedirectStandardError ($log+'.stderr')
    $null=$game.Handle
    $record.processId=$game.Id
    $record.outcome='Running'
    $ledger | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ledgerPath -Encoding UTF8
    while(!$game.WaitForExit(1000)){if($timer.Elapsed.TotalMinutes -ge 5){throw 'Five-minute attempt limit exceeded'}}
    $contents=Get-Content -LiteralPath $log -Raw
    $record.passed=$game.ExitCode -eq 0 -and $contents -notmatch 'LogTemp: Error:|WAD player defeated at|Fatal error' -and $contents -match 'Completed bounded earned L30 continuation' -and $contents -match 'Entered native L301 at source player start' -and $contents -match 'Native WAD port review finished'
    $record.outcome=if($record.passed){'Actual earned L30 checkpoint continuation reached original L301 arrival with carried state preserved'}else{'Review did not pass; inspect attempt log before deciding whether to retry'}
}catch{$record.outcome=$_.Exception.Message}
finally{
    if($game -and !$game.HasExited){Stop-Process -Id $game.Id -Force;$game.WaitForExit()}
    $record.elapsedSeconds=[Math]::Round($timer.Elapsed.TotalSeconds,2)
    $record.originalCheckpointUnchanged=(Get-FileHash -LiteralPath "$source/$slot.sav").Hash -eq $seedHash
    if(!$record.originalCheckpointUnchanged){$record.passed=$false;$record.outcome='Original checkpoint changed unexpectedly'}
    if(Test-Path -LiteralPath $log){Get-Content -LiteralPath $log | Where-Object {$_ -match 'LogTemp:' -and $_.Length -lt 1400} | Set-Content -LiteralPath "$evidence/Attempt-$Attempt-events.log" -Encoding UTF8}
    $ledger | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ledgerPath -Encoding UTF8
}
$record | ConvertTo-Json -Depth 4
