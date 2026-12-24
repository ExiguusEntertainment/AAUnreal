$ErrorActionPreference='Stop'
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../../..'))
$runner=Join-Path $project 'scripts/verify_native_campaign.ps1'
$resultPath=Join-Path $PSScriptRoot 'Verification.json'
if(Test-Path -LiteralPath $resultPath){throw 'Verification evidence is immutable.'}
$checks=@();$writer=$null
function Check([bool]$condition,[string]$message){if(!$condition){throw $message};$script:checks+=@($message)}
function NewState([string]$name){
 $dir=Join-Path $PSScriptRoot $name;$null=New-Item -ItemType Directory -Path $dir
 $history=Join-Path $dir 'History.jsonl';[IO.File]::WriteAllText($history,'')
 return @{source=(Join-Path $dir 'ReviewProgress.json');history=$history;lastStamp=$null;snapshots=0;partialReads=0;lastReadComplete=$false;errors=@()}
}
try {
 $tokens=$null;$parseErrors=$null
 $ast=[System.Management.Automation.Language.Parser]::ParseFile($runner,[ref]$tokens,[ref]$parseErrors)
 Check ($parseErrors.Count -eq 0) 'Actual runner PowerShell syntax is valid.'
 $assignment=@($ast.FindAll({param($node) $node -is [System.Management.Automation.Language.AssignmentStatementAst] -and $node.Left.Extent.Text -ceq '$collectNativeProgress'},$true))
 Check ($assignment.Count -eq 1) 'Exactly one actual production collector script block is extracted without executing the runner.'
 $collect=$assignment[0].Right.Expression.ScriptBlock.GetScriptBlock()
 Add-Type -TypeDefinition @'
using System;
using System.IO;
using System.Text;
using System.Threading;
public sealed class ProgressCollectorWriter : IDisposable {
 public readonly ManualResetEventSlim Ready=new ManualResetEventSlim(false);
 public readonly ManualResetEventSlim BeginUpdate=new ManualResetEventSlim(false);
 public readonly ManualResetEventSlim Release=new ManualResetEventSlim(false);
 public readonly ManualResetEventSlim Done=new ManualResetEventSlim(false);
 public string Error;
 readonly Thread worker;
 public ProgressCollectorWriter(string path,string payload,bool partial) {
  worker=new Thread(()=>{
   try {
    using(var stream=new FileStream(path,FileMode.Create,FileAccess.Write,FileShare.Read)) {
     var bytes=Encoding.UTF8.GetBytes(partial ? "{\"utc\":" : payload);
     stream.Write(bytes,0,bytes.Length);stream.Flush();Ready.Set();
     if(partial) {
      if(!BeginUpdate.Wait(5000))throw new Exception("No bounded update signal");
      Thread.Sleep(35);
      bytes=Encoding.UTF8.GetBytes(payload);stream.Position=0;stream.SetLength(0);
      stream.Write(bytes,0,bytes.Length);stream.Flush();
     }
     if(!Release.Wait(5000))throw new Exception("No bounded writer release");
    }
   }catch(Exception e){Error=e.ToString();Ready.Set();}finally{Done.Set();}
  });worker.IsBackground=true;worker.Start();
 }
 public void Dispose(){Release.Set();if(!Done.Wait(6000))throw new Exception("Writer thread did not finish");worker.Join();Ready.Dispose();BeginUpdate.Dispose();Release.Dispose();Done.Dispose();}
}
'@
 $payload="{`r`n  `"utc`": `"2026-12-24T22:30:01.123Z`", `"sample`":1, `"text`":`"literal spaces and \\slashes`"`r`n}"
 $progressState=NewState 'HeldWriter'
 $writer=[ProgressCollectorWriter]::new($progressState.source,$payload,$false)
 Check ($writer.Ready.Wait(5000) -and !$writer.Error) 'Independent writer holds a flushed valid snapshot open for writing with FileShare.Read.'
 $oldSharingFailure=$false
 try {$null=[IO.File]::ReadAllText($progressState.source)} catch {
  $exception=$_.Exception;while($exception.InnerException){$exception=$exception.InnerException}
  $oldSharingFailure=$exception -is [IO.IOException] -and (($exception.HResult -band 0xffff) -eq 32)
 }
 Check $oldSharingFailure 'Old ReadAllText demonstrably encounters Windows sharing violation while the writer handle remains open.'
 & $collect
 Check ($progressState.snapshots -eq 1 -and $progressState.lastReadComplete -and $progressState.errors.Count -eq 0) 'Production shared reader collects exactly one actual snapshot despite the open writer.'
 & $collect
 Check ($progressState.snapshots -eq 1 -and @(Get-Content -LiteralPath $progressState.history).Count -eq 1) 'An unchanged native snapshot is not duplicated.'
 $line=[IO.File]::ReadAllText($progressState.history)
 Check ($line.Contains('"utc":"2026-12-24T22:30:01.123Z"') -and $line.Contains('literal spaces and \\slashes')) 'Compaction preserves the original UTC spelling and string contents.'
 $writer.Dispose();Check (!$writer.Error) 'Held writer closes normally without a leaked handle.';$writer=$null

 $progressState=NewState 'PartialThenComplete'
 $writer=[ProgressCollectorWriter]::new($progressState.source,$payload,$true)
 Check ($writer.Ready.Wait(5000) -and !$writer.Error) 'Concurrent writer exposes a deliberately incomplete JSON snapshot.'
 $writer.BeginUpdate.Set();& $collect
 Check ($progressState.snapshots -eq 1 -and $progressState.partialReads -gt 0 -and $progressState.partialReads -lt 5 -and $progressState.lastReadComplete -and $progressState.errors.Count -eq 0) 'Bounded retries reject partial JSON, then collect only the completed actual snapshot.'
 Check (@(Get-Content -LiteralPath $progressState.history).Count -eq 1) 'Partial reads create no invented history rows.'
 $transientPartialReads=$progressState.partialReads
 $writer.Dispose();Check (!$writer.Error) 'Partial writer finishes normally without a leaked handle.';$writer=$null

 $progressState=NewState 'PersistentPartial'
 [IO.File]::WriteAllText($progressState.source,'{"utc":')
 $watch=[Diagnostics.Stopwatch]::StartNew();& $collect;$watch.Stop()
 Check ($progressState.snapshots -eq 0 -and $progressState.partialReads -eq 5 -and !$progressState.lastReadComplete -and $progressState.errors.Count -eq 1) 'Exhausted partial-write retries retain an explicit diagnostic error and zero collected snapshots.'
 Check ($watch.Elapsed.TotalSeconds -lt 5 -and ([IO.File]::ReadAllText($progressState.history)).Length -eq 0) 'Persistent invalid input returns within a bound and leaves history empty.'
 [IO.File]::WriteAllText($progressState.source,$payload);& $collect
 Check ($progressState.snapshots -eq 1 -and $progressState.lastReadComplete -and $progressState.errors.Count -eq 1) 'A later valid sample is collected without erasing an earlier exhausted-retry diagnostic.'
 $complete=($progressState.snapshots -gt 0 -and $progressState.lastReadComplete -and $progressState.errors.Count -eq 0)
 Check (!$complete) 'The unchanged exit-record completeness gate remains false after a persistent collection failure.'

 $progressState=NewState 'NotYetCreated'; & $collect
 Check ($progressState.snapshots -eq 0 -and !$progressState.lastReadComplete -and $progressState.errors.Count -eq 0) 'A not-yet-created native snapshot produces neither a fabricated sample nor a false collection completion.'
 $report=[ordered]@{passed=$true;scope='Actual production script block exercised against independent concurrent writer handles; no native game, campaign, installer or semantic acceptance.';
  runner=$runner;runnerSha256=(Get-FileHash -LiteralPath $runner -Algorithm SHA256).Hash;checks=$checks;transientPartialReads=$transientPartialReads;
  persistentFailureDiagnosticPreserved=$true;nativeGameLaunched=$false;verifiedUtc=[DateTime]::UtcNow.ToString('o')}
} catch {
 $report=[ordered]@{passed=$false;checks=$checks;error=$_.Exception.Message;nativeGameLaunched=$false;verifiedUtc=[DateTime]::UtcNow.ToString('o')}
} finally {if($null -ne $writer){$writer.Dispose()}}
$report|ConvertTo-Json -Depth 15|Set-Content -LiteralPath $resultPath -Encoding UTF8
if(!$report.passed){throw $report.error}
"Progress collector verification passed: $resultPath"
