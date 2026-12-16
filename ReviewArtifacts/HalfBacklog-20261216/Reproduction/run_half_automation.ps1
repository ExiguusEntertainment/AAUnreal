param([string]$Attempt='02',[string]$Filter='AAOriginal.WAD')
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$proof="$root/ReviewArtifacts/HalfBacklog-20261216"
$log="$root/Saved/Logs/HalfBacklog-20261216-Automation$Attempt.log"
$exe='M:/Games/UE_5.6/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$reviewArguments=@("$root/UnrealAA.uproject",'/Game/Maps/WadTown','-unattended','-nop4','-nosplash','-NoEOS','-nosound','-nullrhi','-FORCELOGFLUSH','-ddc=InstalledNoZenLocalFallback',"-UserDir=$root/Saved/HalfBacklogAutomation-20261216-$Attempt","-abslog=$log",'-TestExit=Automation Test Queue Empty',"-ExecCmds=Automation RunTests $Filter")
$reviewArguments+=& "$root/scripts/native_review_network_arguments.ps1"
$quoted=($reviewArguments|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
$run=Start-Process -FilePath $exe -ArgumentList $quoted -WorkingDirectory (Split-Path $exe) -WindowStyle Hidden -PassThru
[ordered]@{pid=$run.Id;startedUtc=[DateTime]::UtcNow.ToString('o');executable=$exe;arguments=$reviewArguments;source=(&git rev-parse HEAD).Trim();moduleSha256=(Get-FileHash "$root/Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll").Hash;log=$log}|ConvertTo-Json -Depth 4|Set-Content "$proof/Automation$Attempt-Invocation.json"
$run.WaitForExit();$code=$run.ExitCode;"Automation process exit: $code";exit $code
