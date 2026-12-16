param([string]$Attempt='02',[switch]$Verify,[string]$Script,[switch]$Rendering,[string[]]$ExtraArguments=@())
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$exe='M:/Games/UE_5.6/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$script=if($Script){$Script}elseif($Verify){'verify_next_assets.py'}else{'refresh_next_assets.py'}
$log="$root/Saved/Logs/HalfBacklog-Asset$Attempt.log"
$argsList=@("$root/UnrealAA.uproject",'-run=pythonscript',"-script=$root/Saved/AgentWork/$script",'-unattended','-nop4','-nosound','-NoEOS','-nullrhi','-ddc=InstalledNoZenLocalFallback',"-UserDir=$root/Saved/HalfBacklogAssets$Attempt","-abslog=$log")
if($Rendering){$argsList=@($argsList|Where-Object {$_ -ne '-nullrhi'})+@('-AllowCommandletRendering','-RenderOffscreen','-ResX=800','-ResY=500')}
$argsList+= $ExtraArguments
$argsList+=& "$root/scripts/native_review_network_arguments.ps1"
$quoted=($argsList|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
$run=Start-Process $exe -ArgumentList $quoted -WorkingDirectory (Split-Path $exe) -WindowStyle Hidden -PassThru
[ordered]@{pid=$run.Id;startedUtc=[DateTime]::UtcNow.ToString('o');executable=$exe;arguments=$argsList;moduleSha256=(Get-FileHash "$root/Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll").Hash;log=$log}|ConvertTo-Json -Depth 4|Set-Content "$root/ReviewArtifacts/HalfBacklog-20261216/Assets$Attempt-Invocation.json"
$run.WaitForExit();$code=$run.ExitCode;"Asset process exit: $code";exit $code
