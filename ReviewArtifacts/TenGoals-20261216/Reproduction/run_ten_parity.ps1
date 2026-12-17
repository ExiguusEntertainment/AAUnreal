param(
 [Parameter(Mandatory)][string]$Name,
 [ValidateSet('Priest','Paladin')][string]$CharacterClass,
 [Parameter(Mandatory)][string]$CopyFrom,
 [Parameter(Mandatory)][string]$Map,
 [Parameter(Mandatory)][string]$Slot,
 [Parameter(Mandatory)][string]$Mode,
 [switch]$Render,
 [switch]$Realtime,
 [string]$Witness,
 [string]$PackageRoot,
 [string]$ExistingProfile,
 [string]$ExtraUrl,
 [switch]$ObserveExit,
 [switch]$SourceLighting
)
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
if ($ExistingProfile) {$CopyFrom=$ExistingProfile}
$seed=Join-Path $root "Saved/$CopyFrom/Saved/SaveGames/$Slot.sav"
if (!(Test-Path -LiteralPath $seed)) {throw 'Exact earned seed is missing'}
$profile=if ($ExistingProfile) {Join-Path $root "Saved/$ExistingProfile"} else {Join-Path $root "Saved/Loop13-HalfBacklog-TenGoals-$Name"}
$proof=Join-Path $root "ReviewArtifacts/TenGoals-20261216/$Name"
if ((!$ExistingProfile -and (Test-Path -LiteralPath $profile)) -or (Test-Path -LiteralPath $proof)) {throw 'Review identity already exists'}
$null=New-Item -ItemType Directory -Force -Path "$profile/Saved/SaveGames",$proof
if (!$ExistingProfile) {Copy-Item -Path "$root/Saved/$CopyFrom/Saved/SaveGames/*.sav" -Destination "$profile/Saved/SaveGames"}
if ($Witness) {Copy-Item -LiteralPath $Witness -Destination "$proof/Loop13-campaign-state.json"}
$log="$root/Saved/Logs/TenGoals-$Name.log"
$commands=if ($Realtime) {"t.MaxFPS 60,AA.ExportNativeWadPortReview $Mode $proof/Review.png 512"} else {"AA.ExportNativeWadPortReview $Mode $proof/Review.png 512"}
$levelUrl="/Game/Maps/$Map`?WadLoad=$Slot"
if ($Mode -eq 'loop13reload') {$levelUrl+='?WadCampaignVerification'}
if ($ExtraUrl) {$levelUrl+="?"+$ExtraUrl}
$options=@("$root/UnrealAA.uproject",$levelUrl,'-game','-FORCELOGFLUSH','-unattended','-nosound','-NoEOS','-ddc=InstalledNoZenLocalFallback','-WadReviewLogicalTownViewport','-WadReviewFireWand','-WadReviewNamedTactics','-FixedSeed','-ResX=800','-ResY=500',"-UserDir=$profile","-abslog=$log",'-TestExit=Native WAD port review finished',"-ExecCmds=$commands")
if ($SourceLighting) {$options+='-WadReviewSourceLighting'}
if ($CharacterClass -eq 'Paladin') {$options+='-WadReviewPaladin'}
if ($Render) {$options+='-RenderOffscreen'} else {$options+='-nullrhi'}
if (!$Realtime) {$options+=@('-benchmark','-UseFixedTimeStep','-FPS=60')}
$options+=& "$root/scripts/native_review_network_arguments.ps1"
$executable='M:/Games/UE_5.6/Engine/Binaries/Win64/UnrealEditor.exe'
$runtime=$null
if ($PackageRoot) {
 $archiveExe=Join-Path (Join-Path $root $PackageRoot) 'UnrealAA/Binaries/Win64/UnrealAA.exe'
 $runtime=& "$root/scripts/get_native_review_launch.ps1" -Executable $archiveExe -LogPath $log
 $executable=$runtime.Executable
 $options=@($options | Select-Object -Skip 1)+$runtime.Arguments
}
$arguments=($options | ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
$game=Start-Process $executable -ArgumentList $arguments -WorkingDirectory (Split-Path -Parent $executable) -WindowStyle Hidden -PassThru
[ordered]@{name=$Name;pid=$game.Id;startedUtc=[DateTime]::UtcNow.ToString('o');profile=$profile;copyFrom=$CopyFrom;map=$Map;slot=$Slot;mode=$Mode;class=$CharacterClass;rendered=[bool]$Render;realtime=[bool]$Realtime;fixedStep=(!$Realtime);source=(& git rev-parse HEAD).Trim();sourceDiff=(& git diff --name-only -- Plugins/AmuletsAndArmorPort/Source);moduleSha256=(Get-FileHash "$root/Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll").Hash;seedSha256=(Get-FileHash $seed).Hash;log=$log;arguments=$options;scope='Isolated earned-save continuation or explicitly identified older-save compatibility reload; not a new empty-profile campaign.'}|ConvertTo-Json -Depth 5|Set-Content "$proof/Invocation.json"
"Started $($game.Id): $log"
if ($runtime) { [ordered]@{executable=$executable;sha256=$runtime.ExecutableSha256;launchRecord=$runtime.RecordPath;package=$PackageRoot}|ConvertTo-Json|Set-Content "$proof/PackagedLaunch.json" }

if($ObserveExit){
 $game.WaitForExit();$code=$game.ExitCode
 [ordered]@{pid=$game.Id;exitedUtc=[DateTime]::UtcNow.ToString('o');observedExitCode=$code}|ConvertTo-Json|Set-Content "$proof/ProcessExit.json"
 "Native process exit: $code";exit $code
}
