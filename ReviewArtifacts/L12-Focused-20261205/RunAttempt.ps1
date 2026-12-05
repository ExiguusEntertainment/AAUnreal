param([ValidateRange(1,5)][int]$Attempt=1)
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$evidence="$root/ReviewArtifacts/L12-Focused-20261205"
$source="$root/Saved/Loop13GroundingProgressionDiagnostic-01/Saved/SaveGames"
$slot='NativeWadCampaignL12Review'
$exe="$root/Saved/Builds/Loop13-Current-Win64/Windows/UnrealAA/Binaries/Win64/UnrealAA.exe"
$ledgerPath="$evidence/Review.json"
$profile="$root/Saved/Loop13L12Focused-20261205-$Attempt"
New-Item -ItemType Directory -Path $evidence -Force | Out-Null
$seedHash=(Get-FileHash -LiteralPath "$source/$slot.sav").Hash
if(Test-Path -LiteralPath $ledgerPath){
    $ledger=Get-Content -LiteralPath $ledgerPath -Raw | ConvertFrom-Json
    if($ledger.attempts.Count -ge 5 -or @($ledger.attempts | Where-Object passed).Count -gt 0){throw 'Review has reached its stop condition; no further launch allowed'}
    if($Attempt -ne $ledger.attempts.Count+1 -or $seedHash -ne $ledger.sourceCheckpointSha256){throw 'Attempt sequence or original checkpoint changed'}
}else{
    if($Attempt -ne 1){throw 'First launch must be attempt 1'}
    $ledger=[pscustomobject]@{scope='L12 only, resumed actual earned Priest arrival; not fresh campaign proof';maximumAttempts=5;sourceCheckpoint="$source/$slot.sav";sourceCheckpointSha256=$seedHash;attempts=@()}
}
if(Test-Path -LiteralPath $profile){throw 'Attempt profile already exists; refusing to reuse it'}
New-Item -ItemType Directory -Path "$profile/Saved/SaveGames" | Out-Null
Copy-Item -Path "$source/*" -Destination "$profile/Saved/SaveGames"
if((Get-FileHash -LiteralPath "$profile/Saved/SaveGames/$slot.sav").Hash -ne $seedHash){throw 'Checkpoint copy mismatch'}
$log="$root/Saved/Logs/L12-Focused-20261205-$Attempt.log"
$record=[pscustomobject]@{attempt=$Attempt;startedUtc=[DateTime]::UtcNow.ToString('o');profile=$profile;log=$log;executableSha256=(Get-FileHash -LiteralPath $exe).Hash;sourceCppSha256=(Get-FileHash -LiteralPath "$root/Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/NativeWadGameplayReview.cpp").Hash;processId=0;passed=$false;outcome='Reserved launch';elapsedSeconds=0;originalCheckpointUnchanged=$true}
$ledger.attempts=@($ledger.attempts)+$record
$ledger | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ledgerPath -Encoding UTF8
$options=@("/Game/Maps/L12?WadLoad=$slot",'-WadReviewNamedTactics','-unattended','-nop4','-nosplash','-NoEOS','-nosound','-nullrhi','-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-stdout','-FullStdOutLogOutput',"-UserDir=$profile","-abslog=$log",'-TestExit=Native WAD port review finished',"-ExecCmds=AA.ExportNativeWadPortReview CampaignL12Chain $evidence/Attempt-$Attempt.png 512")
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
    $record.passed=$game.ExitCode -eq 0 -and $contents -notmatch 'LogTemp: Error:|WAD player defeated at|Fatal error' -and $contents -match 'Verified Exiguus drops the authored quest item 955 on defeat' -and $contents -match "Verified L12's chamber portal returns to the entrance tunnels" -and $contents -match 'Verified campaign quest 3 turn-in: 50 gold, 0 experience' -and $contents -match 'Native WAD port review finished'
    $record.outcome=if($record.passed){'L12 completed: actual Exiguus defeat, Orb pickup, original portal/exit and 50-gold quest turn-in'}else{'Review did not pass; inspect attempt log before deciding whether to retry'}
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
