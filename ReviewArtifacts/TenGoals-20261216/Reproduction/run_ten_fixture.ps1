param(
 [Parameter(Mandatory)][string]$Name,
 [string]$Map='L30',
 [Parameter(Mandatory)][string]$Mode,
 [string]$ExtraUrl,
 [string]$ExistingProfile,
 [string]$PackageRoot,
 [switch]$Render,
 [switch]$Realtime,
 [int]$Size=512
)
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$proof="$root/ReviewArtifacts/TenGoals-20261216/$Name"
$profile=if($ExistingProfile){"$root/Saved/$ExistingProfile"}else{"$root/Saved/HalfBacklog-TenGoals-$Name"}
if(Test-Path -LiteralPath $proof){throw 'Review identity already exists'}
if(!$ExistingProfile -and (Test-Path -LiteralPath $profile)){throw 'Fixture profile already exists'}
if($ExistingProfile -and !(Test-Path -LiteralPath $profile)){throw 'Missing exact restart profile'}
$null=New-Item -ItemType Directory -Force -Path $proof,$profile
$log="$root/Saved/Logs/TenGoals-$Name.log"
$url="/Game/Maps/${Map}"
if($ExtraUrl){$url+='?'+$ExtraUrl}
$commands="AA.ExportNativeWadPortReview $Mode $proof/Review.png $Size"
if($Realtime){$commands="t.MaxFPS 60,$commands"}
else{$commands="t.MaxFPS 0,$commands"}
$options=@("$root/UnrealAA.uproject",$url,'-game','-FORCELOGFLUSH','-unattended','-nosound','-NoEOS','-ddc=InstalledNoZenLocalFallback','-WadReviewLogicalTownViewport','-FixedSeed','-ResX=800','-ResY=500',"-UserDir=$profile","-abslog=$log",'-TestExit=Native WAD port review finished',"-ExecCmds=$commands")
if($Render){$options+='-RenderOffscreen'}else{$options+='-nullrhi'}
if(!$Realtime){$options+=@('-benchmark','-UseFixedTimeStep','-FPS=60')}
$options+=& "$root/scripts/native_review_network_arguments.ps1"
$exe='M:/Games/UE_5.6/Engine/Binaries/Win64/UnrealEditor.exe'
$runtime=$null
if($PackageRoot){
 $archive=if([IO.Path]::IsPathRooted($PackageRoot)){$PackageRoot}else{Join-Path $root $PackageRoot}
 $runtime=& "$root/scripts/get_native_review_launch.ps1" -Executable (Join-Path $archive 'UnrealAA/Binaries/Win64/UnrealAA.exe') -LogPath $log
 $exe=$runtime.Executable
 $options=@($options|Select-Object -Skip 1)+$runtime.Arguments
 [ordered]@{executable=$exe;sha256=$runtime.ExecutableSha256;launchRecord=$runtime.RecordPath;package=$archive}|ConvertTo-Json|Set-Content "$proof/PackagedLaunch.json"
}
$quoted=($options|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
$run=Start-Process $exe -ArgumentList $quoted -WorkingDirectory (Split-Path $exe) -WindowStyle Hidden -PassThru
[ordered]@{pid=$run.Id;startedUtc=[DateTime]::UtcNow.ToString('o');profile=$profile;map=$Map;mode=$Mode;rendered=[bool]$Render;realtime=[bool]$Realtime;source=(&git rev-parse HEAD).Trim();moduleSha256=(Get-FileHash "$root/Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll").Hash;arguments=$options;log=$log;scope='Declared isolated fixture, not earned campaign progress.'}|ConvertTo-Json -Depth 5|Set-Content "$proof/Invocation.json"
$run.WaitForExit();$code=$run.ExitCode
[ordered]@{pid=$run.Id;exitedUtc=[DateTime]::UtcNow.ToString('o');observedExitCode=$code}|ConvertTo-Json|Set-Content "$proof/ProcessExit.json"
"Native fixture process exit: $code";exit $code
