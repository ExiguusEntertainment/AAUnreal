param(
    [ValidateSet('All','HistoryItems','ScriptAreaAudio','Ambient','MusicTravel','Link','Walk','ColorFlash','NightVision')]
    [string]$Case = 'All',
    [string]$ProfileRoot = '',
    [string]$Editor = 'M:/Games/UE_5.6/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
)
$ErrorActionPreference = 'Stop'
$reviewRoot = Split-Path -Parent $PSScriptRoot
$project = Join-Path $reviewRoot 'UnrealAA.uproject'
if (-not $ProfileRoot) { $ProfileRoot = Join-Path $reviewRoot ('Saved/Loop11Profile-' + [DateTime]::Now.ToString('yyyyMMdd-HHmmss')) }
if (Test-Path -LiteralPath $ProfileRoot) { throw 'Choose a fresh isolated profile directory.' }
[Environment]::SetEnvironmentVariable('UE-LocalDataCachePath', (Join-Path $reviewRoot 'Saved/ReviewFileDDC'), 'Process')
$cases = @(
    @{Name='HistoryItems';Mode='Loop11Presentation';Map='/Game/Maps/L30?WadPresentationReview?WadCreated=1?WadClass=4?WadItems=800,362?WadReady=0?WadHealth=1000?WadMaxHealth=2000?WadMana=1000?WadMaxMana=3000';GPU=$true;Audio=$false;Pass='Verified Loop11 CONTROLLED'},
    @{Name='ScriptAreaAudio';Mode='ScriptAreaAudio';Map='/Game/Maps/L30?WadScriptAudioReview';GPU=$false;Audio=$true;Pass='Verified actual muted AreaSound'},
    @{Name='Ambient';Mode='Ambient';Map='/Game/Maps/L301';GPU=$false;Audio=$true;Pass='Verified '},
    @{Name='MusicTravel';Mode='MusicTravel';Map='/Game/Maps/L30';GPU=$false;Audio=$true;Pass='Verified music switched'},
    @{Name='Link';Mode='Link';Map='/Game/Maps/L30';GPU=$true;Audio=$true;Pass='Entered native L301'},
    @{Name='Walk';Mode='Route';Map='/Game/Maps/L30';GPU=$true;Audio=$true;Pass='Walked L30 from (1608,432)'},
    @{Name='ColorFlash';Mode='ColorFlash';Map='/Game/Maps/L41';GPU=$true;Audio=$false;Pass='Verified CONTROLLED L41'},
    @{Name='NightVision';Mode='NightVision';Map='/Game/Maps/L30';GPU=$true;Audio=$false;Pass='Verified '}
)
foreach ($review in $cases) {
    if ($Case -ne 'All' -and $Case -ne $review.Name) { continue }
    $log = Join-Path $reviewRoot ('Saved/Logs/Loop11-' + $review.Name + '.log')
    $output = Join-Path $reviewRoot ('Saved/ReviewArtifacts/Loop11-' + $review.Name + '.png')
    $user = Join-Path $ProfileRoot $review.Name
    $render = if ($review.GPU) { '-RenderOffscreen' } else { '-nullrhi' }
    # DeterministicAudio selects UE's NonRealtime mixer: actual playback without a speaker device.
    $audio = if ($review.Audio) { '-DeterministicAudio' } else { '-nosound' }
    & $Editor $project $review.Map -game -FixedSeed -UseFixedTimeStep -FPS=60 -unattended -nop4 -nosplash -NoEOS $render $audio `
        -ddc=InstalledNoZenLocalFallback '-NoZenAutoLaunch=127.0.0.1:8558' "-UserDir=$user" -ResX=640 -ResY=400 `
        '-TestExit=Native WAD port review finished' "-abslog=$log" "-ExecCmds=AA.ExportNativeWadPortReview $($review.Mode) $output 512" *> ($log + '.stdout')
    $code = $LASTEXITCODE
    $text = Get-Content -LiteralPath $log -Raw
    if ($code -ne 0 -or $text -match '(?i)review failed|Fatal error:' -or $text -notmatch [regex]::Escape($review.Pass) `
        -or $text -notmatch 'Native WAD port review finished') { throw "Loop11 $($review.Name) failed; see $log" }
    if ($review.Audio -and $text -notmatch "platform API: 'NonRealtime'") { throw "Loop11 $($review.Name) did not prove the non-speaker mixer backend" }
    Write-Output "Passed Loop11 $($review.Name): $log"
}
