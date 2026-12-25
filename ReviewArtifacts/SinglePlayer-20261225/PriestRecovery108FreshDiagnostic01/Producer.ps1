$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$proof="$root/ReviewArtifacts/SinglePlayer-20261225/PriestRecovery108FreshDiagnostic01"
$profile="$root/Saved/Loop13-PriestRecovery108-ShippingRehearsal"
if((Test-Path $proof) -or (Test-Path $profile)){throw 'Exclusive diagnostic attempt exists.'}
python "$root/Saved/AgentWork/check_unreal_build_safety.py"
if($LASTEXITCODE -ne 0){throw 'Another native/build process exists.'}
$snapshot="$root/ReviewArtifacts/SinglePlayer-20261217/Editor108-SourceInputs.json"
$inputs=Get-Content -LiteralPath $snapshot -Raw|ConvertFrom-Json
function Sha([string]$p){(Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash.ToLowerInvariant()}
foreach($group in @($inputs.files,$inputs.modules)){foreach($row in $group.PSObject.Properties){if((Sha "$root/$($row.Name)") -cne $row.Value){throw 'Actual108 source/module differs.'}}}
$null=New-Item -ItemType Directory -Path $proof,$profile
Copy-Item -LiteralPath $PSCommandPath -Destination "$proof/Producer.ps1"
Copy-Item -LiteralPath $snapshot -Destination "$proof/SourceInputs.json"
$exe='M:/Games/UE_5.6/Engine/Binaries/Win64/UnrealEditor.exe'
$options=@("$root/UnrealAA.uproject",'/Game/Maps/WadTown?WadCampaignVerification','-game','-unattended','-NoEOS','-nosound','-nullrhi','-NoZenAutoLaunch','-ddc=InstalledNoZenLocalFallback','-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400','-WadReviewLogicalCampaignViewport','-WadReviewLogicalTownViewport','-WadReviewFireWand','-WadReviewProgress','-WadShippingRehearsal=campaign',"-UserDir=$profile","-abslog=$proof/Native.log")
$options+=& "$root/scripts/native_review_network_arguments.ps1"
$quoted=($options|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
$run=Start-Process -FilePath $exe -ArgumentList $quoted -WorkingDirectory (Split-Path $exe) -WindowStyle Hidden -PassThru
$null=$run.Handle
@{pid=$run.Id;startedUtc=[DateTime]::UtcNow.ToString('o');arguments=$options;profile=$profile;snapshotSha256=Sha $snapshot;moduleHashes=$inputs.modules;scope='One fresh Editor development diagnostic using ordinary campaign driver; not a final Shipping campaign or release acceptance.'}|ConvertTo-Json -Depth 10|Set-Content "$proof/Invocation.json"
$deadline=[DateTime]::UtcNow.AddMinutes(20);$timeout=$false
try{while(!$run.WaitForExit(1000)){if([DateTime]::UtcNow -gt $deadline){$timeout=$true;break}}}
finally{if(!$run.HasExited){Stop-Process -Id $run.Id -Force;$run.WaitForExit()};$code=$run.ExitCode;$run.Dispose()}
@{observedExitCode=$code;timedOut=$timeout;finishedUtc=[DateTime]::UtcNow.ToString('o');scope='Diagnostic process lifecycle only; actual native semantics and failure telemetry require independent review.'}|ConvertTo-Json|Set-Content "$proof/ProcessExit.json"
Write-Output "Fresh Editor diagnostic exited $code, timeout=$timeout. Inspect actual native reports."
exit $code
