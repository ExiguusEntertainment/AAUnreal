param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$Name='QuestReplay-20261205-01',
    [ValidateSet('Journey','Shop','Reload')][string]$Phase='Journey',
    [string]$SourceProfile='Saved/Loop13L12Focused-20261205-1',
    [switch]$Render
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if($Name -notmatch '^QuestReplay-[A-Za-z0-9-]+$'){throw 'Use a QuestReplay- name'}
$package=(Resolve-Path -LiteralPath $PackageRoot).Path
$exe=Join-Path $package 'UnrealAA/Binaries/Win64/UnrealAA.exe'
$profile=Join-Path $root "Saved/Loop13-${Name}Profile"
$evidence=Join-Path $root "ReviewArtifacts/$Name"
$manifestPath=Join-Path $evidence 'Invocation.json'
if($Phase -eq 'Journey'){
    if(Test-Path -LiteralPath $profile){throw 'Journey requires a new isolated profile'}
    $source=(Resolve-Path -LiteralPath (Join-Path $SourceProfile 'Saved/SaveGames')).Path
    $sourceSave=Join-Path $source 'NativeWadCampaignTown3Review.sav'
    if(!(Test-Path -LiteralPath $sourceSave)){throw 'Missing actual earned Undead Town return'}
    New-Item -ItemType Directory -Path "$profile/Saved/SaveGames",$evidence | Out-Null
    Copy-Item -Path "$source/*" -Destination "$profile/Saved/SaveGames"
    $manifest=[ordered]@{name=$Name;scope='One actual earlier Andrew quest replay plus Store and independent reload; not a fresh campaign';sourceCommit=(& git -C $root rev-parse HEAD).Trim();sourceCheckpoint=$sourceSave;sourceCheckpointSha256=(Get-FileHash -LiteralPath $sourceSave).Hash;profile=$profile;executableSha256=(Get-FileHash -LiteralPath $exe).Hash;archives=@(Get-ChildItem -LiteralPath (Join-Path $package 'UnrealAA/Content/Paks') -File | Get-FileHash | Select-Object Path,Hash);startedUtc=[DateTime]::UtcNow.ToString('o')}
    if((Get-FileHash "$profile/Saved/SaveGames/NativeWadCampaignTown3Review.sav").Hash -ne $manifest.sourceCheckpointSha256){throw 'Earned checkpoint copy mismatch'}
    $manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifestPath -Encoding UTF8
}else{
    $manifest=Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    if($Phase -eq 'Shop'){$prior='QuestReplay-journey.json'}else{$prior='QuestReplay-shop.json'}
    $result=Get-Content -LiteralPath (Join-Path $evidence $prior) -Raw | ConvertFrom-Json
    if(!$result.passed -or !$result.complete){throw 'Previous phase did not pass'}
}
if((Get-FileHash -LiteralPath $exe).Hash -ne $manifest.executableSha256){throw 'Executable changed between phases'}
$current=@(Get-ChildItem -LiteralPath (Join-Path $package 'UnrealAA/Content/Paks') -File)
if($current.Count -ne $manifest.archives.Count){throw 'Archive filename set changed'}
foreach($file in $current){$expected=@($manifest.archives | Where-Object {[IO.Path]::GetFileName($_.Path) -eq $file.Name});if($expected.Count -ne 1 -or (Get-FileHash -LiteralPath $file.FullName).Hash -ne $expected[0].Hash){throw 'Archive changed between phases'}}
if((Get-FileHash -LiteralPath $manifest.sourceCheckpoint).Hash -ne $manifest.sourceCheckpointSha256){throw 'Original earned checkpoint changed'}
$suffix=$Phase.ToLowerInvariant()
$mode=if($Phase -eq 'Journey'){'questreplayjourney'}elseif($Phase -eq 'Shop'){'questreplayshop'}else{'questreplayreload'}
$slot=if($Phase -eq 'Journey'){'NativeWadCampaignTown3Review'}elseif($Phase -eq 'Shop'){'NativeWadCampaignTown1Review'}else{'NativeWadQuestReplayShopping'}
$log=Join-Path $root "Saved/Logs/$Name-$Phase.log"
$output=Join-Path $evidence "QuestReplay-$suffix.png"
$renderer=if($Render){'-RenderOffscreen'}else{'-nullrhi'}
if($Phase -eq 'Shop' -and !$Render){throw 'Shop requires -Render for the real Store viewport'}
$options=@("/Game/Maps/WadTown?WadLoad=$slot",'-unattended','-nop4','-nosplash','-NoEOS','-nosound',$renderer,'-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400','-stdout','-FullStdOutLogOutput',"-UserDir=$($profile.Replace('\','/'))","-abslog=$($log.Replace('\','/'))",'-TestExit=Native WAD port review finished',"-ExecCmds=AA.ExportNativeWadPortReview $mode $($output.Replace('\','/')) 512")
if($Phase -eq 'Journey'){$options+='-WadReviewNamedTactics'}
$native=($options | ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
$reviewRuntime = & (Join-Path $PSScriptRoot 'get_native_review_launch.ps1') -Executable $exe -LogPath $log
$native += ' ' + (($reviewRuntime.Arguments | ForEach-Object { '"' + $_.Replace('"','\"') + '"' }) -join ' ')
$game = Start-Process -FilePath $reviewRuntime.Executable -ArgumentList $native -WorkingDirectory (Split-Path -Parent $reviewRuntime.Executable) -WindowStyle Hidden -PassThru -RedirectStandardOutput ($log+'.stdout') -RedirectStandardError ($log+'.stderr')
$null=$game.Handle
@{phase=$Phase;processId=$game.Id;startedUtc=[DateTime]::UtcNow.ToString('o');renderer=$renderer} | ConvertTo-Json | Set-Content (Join-Path $evidence "$Phase-process.json") -Encoding UTF8
$deadline=[DateTime]::UtcNow.AddMinutes(12)
try{while(!$game.WaitForExit(1000)){if([DateTime]::UtcNow -gt $deadline){throw 'Bounded phase deadline exceeded'}};$code=$game.ExitCode}
finally{if(!$game.HasExited){Stop-Process -Id $game.Id -Force}}
$text=Get-Content -LiteralPath $log -Raw
$result=Get-Content -LiteralPath (Join-Path $evidence "QuestReplay-$suffix.json") -Raw | ConvertFrom-Json
if($code -ne 0 -or $text -match 'LogTemp: Error:|Fatal error|WAD player defeated at' -or !$result.passed -or !$result.complete -or $text -notmatch 'Native WAD port review finished'){throw "$Phase did not pass; inspect $log"}
if((Get-FileHash -LiteralPath $manifest.sourceCheckpoint).Hash -ne $manifest.sourceCheckpointSha256){throw 'Original checkpoint changed during test'}
Select-String -LiteralPath $log -Pattern 'Quest replay|Verified campaign quest|replay commerce' | Select-Object -Last 12 | ForEach-Object Line
"Passed $Phase; evidence $evidence"
