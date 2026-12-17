param([Parameter(Mandatory)][string]$Name)
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$proof="$root/ReviewArtifacts/SinglePlayer-20261217/$Name"
$invocation="$proof/Invocation.json"
$until=[DateTime]::UtcNow.AddSeconds(90)
while(!(Test-Path -LiteralPath $invocation)){if([DateTime]::UtcNow -gt $until){throw 'No native invocation appeared.'};Start-Sleep -Milliseconds 250}
$native=Get-Content -LiteralPath $invocation -Raw|ConvertFrom-Json
$processId=[int]$native.pid
$rows=[Collections.Generic.List[object]]::new()
$deadline=[DateTime]::UtcNow.AddMinutes(12)
while($true){
 $process=Get-Process -Id $processId -ErrorAction SilentlyContinue
 if(!$process){break};$process.Dispose()
 if([DateTime]::UtcNow -gt $deadline){throw 'GPU monitor bounded deadline; native watchdog is separate.'}
 $sample=Get-Counter '\GPU Process Memory(*)\Dedicated Usage','\GPU Process Memory(*)\Shared Usage' -ErrorAction SilentlyContinue
 $owned=@($sample.CounterSamples|Where-Object {$_.Status -eq 0 -and $_.InstanceName -match ('^pid_'+$processId+'_')})
 if(!$owned.Count){Start-Sleep -Milliseconds 500;continue}
 $dedicated=($owned|Where-Object {$_.Path -like '*\dedicated usage'}|Measure-Object CookedValue -Sum).Sum
 $shared=($owned|Where-Object {$_.Path -like '*\shared usage'}|Measure-Object CookedValue -Sum).Sum
 $rows.Add([pscustomobject][ordered]@{utc=[DateTime]::UtcNow.ToString('o');pid=$processId;dedicatedBytes=$dedicated;sharedBytes=$shared;instances=@($owned|Select-Object InstanceName,Path,CookedValue)})
 $rows[-1]|ConvertTo-Json -Depth 5 -Compress|Add-Content -LiteralPath "$proof/HostGPU-samples.jsonl"
 Start-Sleep -Milliseconds 500
}
if(Test-Path -LiteralPath "$proof/HostGPU.json"){throw 'Immutable GPU monitor report exists.'}
[ordered]@{passed=($rows.Count -gt 0);scope='Windows GPU Process Memory PDH counters for the actual native process PID. Shared/dedicated allocation, not a GPU-wide leak claim. Native paused map-load report supplies transition labels and RHI texture counters.';pid=$processId;samples=$rows;peakDedicatedBytes=($rows|Measure-Object dedicatedBytes -Maximum).Maximum;peakSharedBytes=($rows|Measure-Object sharedBytes -Maximum).Maximum}|ConvertTo-Json -Depth 7|Set-Content "$proof/HostGPU.json"
"Collected $($rows.Count) per-PID GPU observations."
