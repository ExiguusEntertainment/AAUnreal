param([string]$Attempt='02',[string]$Filter='AAOriginal.WAD',[string[]]$ExtraArguments=@())
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$proof="$root/ReviewArtifacts/TenGoals-20261216"
$log="$root/Saved/Logs/TenGoals-20261216-Automation$Attempt.log"
$exe='M:/Games/UE_5.6/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$reviewArguments=@("$root/UnrealAA.uproject",'/Game/Maps/WadTown','-unattended','-nop4','-nosplash','-NoEOS','-nosound','-nullrhi','-FixedSeed','-FORCELOGFLUSH','-ddc=InstalledNoZenLocalFallback',"-UserDir=$root/Saved/HalfBacklogAutomation-TenGoals-20261216-$Attempt","-abslog=$log",'-TestExit=Automation Test Queue Empty',"-ExecCmds=Automation RunTests $Filter")
$reviewArguments+=$ExtraArguments
$reviewArguments+=& "$root/scripts/native_review_network_arguments.ps1"
$quoted=($reviewArguments|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
$run=Start-Process -FilePath $exe -ArgumentList $quoted -WorkingDirectory (Split-Path $exe) -WindowStyle Hidden -PassThru
[ordered]@{pid=$run.Id;startedUtc=[DateTime]::UtcNow.ToString('o');executable=$exe;arguments=$reviewArguments;source=(&git rev-parse HEAD).Trim();moduleSha256=(Get-FileHash "$root/Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll").Hash;log=$log}|ConvertTo-Json -Depth 4|Set-Content "$proof/Automation$Attempt-Invocation.json"
$run.WaitForExit();$code=$run.ExitCode;"Automation process exit: $code";exit $code
