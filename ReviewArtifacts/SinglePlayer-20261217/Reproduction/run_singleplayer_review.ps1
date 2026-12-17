param(
 [Parameter(Mandatory)][string]$Name,
 [ValidateSet('Assets','Automation','Fixture')][string]$Kind='Automation',
 [string]$Script,[string]$Filter='AAOriginal.WAD',[string]$Mode,[string]$Map='L30',[string]$ExtraUrl,
 [int]$Width=800,[int]$Height=500,[switch]$Render,[switch]$Realtime,[switch]$SilentMixer,[string[]]$NativeArgs=@()
)
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$proof="$root/ReviewArtifacts/SinglePlayer-20261217/$Name"
$profile=if($Kind -eq 'Automation'){"$root/Saved/HalfBacklogAutomation-SinglePlayer-20261217-$Name"}else{"$root/Saved/Loop13-SinglePlayer-$Name"}
if((Test-Path -LiteralPath $proof) -or (Test-Path -LiteralPath $profile)){throw 'Immutable attempt/profile identity already exists.'}
$null=New-Item -ItemType Directory -Path $proof,$profile
$log="$root/Saved/Logs/SinglePlayer-20261217-$Name.log"
$exe=if($Kind -eq 'Fixture'){'M:/Games/UE_5.6/Engine/Binaries/Win64/UnrealEditor.exe'}else{'M:/Games/UE_5.6/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'}
$options=@("$root/UnrealAA.uproject",'-unattended','-NoEOS','-nosound','-ddc=InstalledNoZenLocalFallback','-FixedSeed','-FORCELOGFLUSH',"-UserDir=$profile","-abslog=$log")
if($Kind -eq 'Assets'){
 if(!$Script){throw 'Asset script required.'}
 $options+=@('-run=pythonscript',"-script=$root/Saved/AgentWork/$Script")
 if($Render){$options+='-AllowCommandletRendering'}
}elseif($Kind -eq 'Automation'){
 $options+=@('/Game/Maps/WadTown','-TestExit=Automation Test Queue Empty',"-ExecCmds=Automation RunTests $Filter")
}else{
 if(!$Mode){throw 'Native fixture mode required.'}
 $url="/Game/Maps/$Map";if($ExtraUrl){$url+='?'+$ExtraUrl}
 $cap=if($Realtime){60}else{0}
 $options+=@($url,'-game','-WadReviewLogicalTownViewport',"-ResX=$Width","-ResY=$Height",'-TestExit=Native WAD port review finished',"-ExecCmds=t.MaxFPS $cap,AA.ExportNativeWadPortReview $Mode $proof/Review.png 512")
 if(!$Realtime){$options+=@('-benchmark','-UseFixedTimeStep','-FPS=60')}
}
$options+=if($Render){'-RenderOffscreen'}else{'-nullrhi'}
if($SilentMixer){$options=@($options|Where-Object {$_ -ne '-nosound'});$options+='-DeterministicAudio'}
$options+=$NativeArgs
$options+=& "$root/scripts/native_review_network_arguments.ps1"
$quoted=($options|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
$run=Start-Process -FilePath $exe -ArgumentList $quoted -WorkingDirectory (Split-Path $exe) -WindowStyle Hidden -PassThru
$pidValue=$run.Id
[ordered]@{pid=$pidValue;startedUtc=[DateTime]::UtcNow.ToString('o');kind=$Kind;profile=$profile;executable=$exe;arguments=$options;sourceCommit=(&git rev-parse HEAD).Trim();moduleSha256=(Get-FileHash "$root/Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll").Hash;log=$log;scope='Explicit isolated native automation, asset commandlet or controlled fixture; not an earned campaign unless separately specified.'}|ConvertTo-Json -Depth 6|Set-Content "$proof/Invocation.json"
$run.WaitForExit();$code=$run.ExitCode;$run.Dispose()
[ordered]@{pid=$pidValue;observedExitCode=$code;exitedUtc=[DateTime]::UtcNow.ToString('o')}|ConvertTo-Json|Set-Content "$proof/ProcessExit.json"
"Native $Kind exit: $code. Semantic report/test assertions remain required."
exit $code
