param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$Name='CampaignPolicies-20261206-01',
    [string]$BankSourceProfile='Saved/Loop13GroundingProgressionDiagnostic-01',
    [string]$BuySourceProfile='Saved/Loop13-Preparation-20261206-04Profile'
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if($Name -notmatch '^CampaignPolicies-[A-Za-z0-9-]+$'){throw 'Use a unique CampaignPolicies- name'}
$package=(Resolve-Path -LiteralPath $PackageRoot).Path
$exe=Join-Path $package 'UnrealAA/Binaries/Win64/UnrealAA.exe'
$evidence=Join-Path $root "ReviewArtifacts/$Name"
if(Test-Path -LiteralPath $evidence){throw 'Focused verification requires a new evidence directory'}
New-Item -ItemType Directory -Path $evidence | Out-Null
$manifest=[ordered]@{sourceCommit=(& git -C $root rev-parse HEAD).Trim();runnerSha256=(Get-FileHash -LiteralPath $PSCommandPath).Hash;executableSha256=(Get-FileHash -LiteralPath $exe).Hash;earlierQuestLaunches=0;cases=@()}
foreach($case in @('Bank','Buy')){
    $sourceProfile=if($case -eq 'Bank'){$BankSourceProfile}else{$BuySourceProfile}
    $slot=if($case -eq 'Bank'){'NativeWadCampaignTown5Review'}else{'NativeWadCampaignTown1Review'}
    $source=(Resolve-Path -LiteralPath (Join-Path $sourceProfile 'Saved/SaveGames')).Path
    $sourceCheckpoint=Join-Path $source ($slot+'.sav');$sourceHash=(Get-FileHash -LiteralPath $sourceCheckpoint).Hash
    $profile=Join-Path $root "Saved/Loop13-$Name-${case}Profile"
    if(Test-Path -LiteralPath $profile){throw 'Focused verification requires new isolated profiles'}
    New-Item -ItemType Directory -Path "$profile/Saved/SaveGames" | Out-Null
    Copy-Item -Path "$source/*" -Destination "$profile/Saved/SaveGames"
    $manifest.cases+=@{case=$case;profile=$profile;sourceCheckpoint=$sourceCheckpoint;sourceSha256=$sourceHash}
    $manifest | ConvertTo-Json -Depth 6 | Set-Content "$evidence/Invocation.json" -Encoding UTF8
    $output=Join-Path $evidence "$case.png";$log=Join-Path $root "Saved/Logs/$Name-$case.log"
    $mode=if($case -eq 'Bank'){'campaignpolicybank'}else{'campaignpolicybuy'}
    $options=@("/Game/Maps/WadTown`?WadLoad=$slot",'-unattended','-nop4','-nosplash','-NoEOS','-nosound','-nullrhi','-WadReviewLogicalTownViewport','-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-stdout','-FullStdOutLogOutput',"-UserDir=$($profile.Replace('\','/'))","-abslog=$($log.Replace('\','/'))",'-TestExit=Native WAD port review finished',"-ExecCmds=AA.ExportNativeWadPortReview $mode $($output.Replace('\','/')) 512")
    $arguments=($options | ForEach-Object {'"'+$_+'"'}) -join ' '
    $reviewRuntime = & (Join-Path $PSScriptRoot 'get_native_review_launch.ps1') -Executable $exe -LogPath $log
    $arguments += ' ' + (($reviewRuntime.Arguments | ForEach-Object { '"' + $_.Replace('"','\"') + '"' }) -join ' ')
    $game = Start-Process -FilePath $reviewRuntime.Executable -ArgumentList $arguments -WorkingDirectory (Split-Path -Parent $reviewRuntime.Executable) -WindowStyle Hidden -PassThru -RedirectStandardOutput ($log+'.stdout') -RedirectStandardError ($log+'.stderr')
    $null=$game.Handle;$deadline=[DateTime]::UtcNow.AddMinutes(3)
    try{while(!$game.WaitForExit(1000)){if([DateTime]::UtcNow -gt $deadline){throw 'Focused policy process deadline exceeded'}};$exitCode=$game.ExitCode}
    finally{if(!$game.HasExited){Stop-Process -Id $game.Id -Force}}
    $proof=Get-Content ([IO.Path]::ChangeExtension($output,'json')) -Raw | ConvertFrom-Json
    $text=Get-Content -LiteralPath $log -Raw
    Get-Content -LiteralPath $log | Where-Object {$_ -match 'LogTemp:' -and $_.Length -lt 1400} | ForEach-Object {$_.TrimEnd()} | Set-Content "$evidence/$case-events.log" -Encoding UTF8
    if($exitCode -ne 0 -or !$proof.passed -or !$proof.complete -or $text -match 'LogTemp: Error:|Fatal error' -or $text -notmatch 'Native WAD port review finished'){throw "$case policy verification failed; see $log"}
    if((Get-FileHash -LiteralPath $sourceCheckpoint).Hash -ne $sourceHash){throw 'Original earned checkpoint changed'}
    if((Get-FileHash -LiteralPath $exe).Hash -ne $manifest.executableSha256){throw 'Executable changed during verification'}
    Write-Output "Passed original UI $case policy with unchanged earned source."
}
@{passed=$true;complete=$true;earlierQuestLaunches=0;cases=@('Bank','Buy')} | ConvertTo-Json | Set-Content "$evidence/Review.json" -Encoding UTF8
