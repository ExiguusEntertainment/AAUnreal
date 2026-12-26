param([Parameter(Mandatory)][string]$Name,[Parameter(Mandatory)][string]$TestPath,[Parameter(Mandatory)][string]$Snapshot)
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$proof="$root/ReviewArtifacts/SinglePlayer-20261225/$Name"
$profile="$root/Saved/Loop13-$Name-ShippingRehearsal"
if((Test-Path $proof) -or (Test-Path $profile)){throw 'Exclusive targeted fixture identity already exists.'}
$snapshotPath=(Resolve-Path -LiteralPath $Snapshot).Path
$inputs=Get-Content -LiteralPath $snapshotPath -Raw|ConvertFrom-Json
function Sha([string]$p){(Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash.ToLowerInvariant()}
function CheckInputs {
 foreach($group in @($inputs.files,$inputs.modules)){foreach($row in $group.PSObject.Properties){if((Sha "$root/$($row.Name)") -cne $row.Value){throw "Source/module changed: $($row.Name)"}}}
}
CheckInputs
python "$root/Saved/AgentWork/check_unreal_build_safety.py"
if($LASTEXITCODE -ne 0){throw 'Native/build process already active.'}
$null=New-Item -ItemType Directory -Path $proof,$profile
$exe='M:/Games/UE_5.6/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$log="$proof/Native.log"
$options=@("$root/UnrealAA.uproject",'/Game/Maps/WadTown','-unattended','-NoEOS','-nosound','-nullrhi','-NoZenAutoLaunch','-ddc=InstalledNoZenLocalFallback','-FixedSeed','-FORCELOGFLUSH',"-UserDir=$profile","-abslog=$log",'-TestExit=Automation Test Queue Empty',"-ExecCmds=Automation RunTests $TestPath")
$options+=& "$root/scripts/native_review_network_arguments.ps1"
$line=($options|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
Copy-Item -LiteralPath $snapshotPath -Destination "$proof/SourceInputs.json"
Copy-Item -LiteralPath $PSCommandPath -Destination "$proof/Producer.ps1"
$run=Start-Process -FilePath $exe -ArgumentList $line -WindowStyle Hidden -WorkingDirectory (Split-Path $exe) -PassThru
$null=$run.Handle
@{pid=$run.Id;startedUtc=[DateTime]::UtcNow.ToString('o');arguments=$options;sourceSnapshotSha256=Sha $snapshotPath;moduleHashes=$inputs.modules;test=$TestPath;scope='One native geometry fixture only; no campaign or full regression acceptance.'}|ConvertTo-Json -Depth 10|Set-Content "$proof/Invocation.json"
$deadline=[DateTime]::UtcNow.AddMinutes(5);$timedOut=$false
try{while(!$run.WaitForExit(1000)){if([DateTime]::UtcNow -gt $deadline){$timedOut=$true;break}}}
finally{if(!$run.HasExited){Stop-Process -Id $run.Id -Force;$run.WaitForExit()};$code=$run.ExitCode;$run.Dispose()}
CheckInputs
$text=Get-Content -LiteralPath $log -Raw
$completedTests=[regex]::Matches($text,'Test Completed\. Result=\{([^}]+)\} Name=\{([^}]+)\} Path=\{([^}]+)\}')
$passed=$code -eq 0 -and !$timedOut -and $completedTests.Count -eq 1 -and $completedTests[0].Groups[1].Value -eq 'Success' -and $completedTests[0].Groups[3].Value -eq $TestPath -and $text -match 'Automation Test Queue Empty 1 tests performed'
@{passed=$passed;nativeExitCode=$code;timedOut=$timedOut;testsCompleted=$completedTests.Count;sourceAndModulesUnchanged=$true;nativeLogSha256=Sha $log;finishedUtc=[DateTime]::UtcNow.ToString('o');scope='One actual native geometry fixture only; no full regression, earned recovery or fresh campaign claim.'}|ConvertTo-Json -Depth 6|Set-Content "$proof/Verification.json"
if(!$passed){throw 'Targeted native fixture failed; preserve this attempt.'}
Write-Output "Targeted native fixture passed: $proof"
