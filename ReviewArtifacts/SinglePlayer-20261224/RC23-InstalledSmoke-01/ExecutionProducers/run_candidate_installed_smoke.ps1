param(
 [Parameter(Mandatory)][string]$InstallerReviewRoot,
 [Parameter(Mandatory)][ValidatePattern('^[0-9a-fA-F]{40}$')][string]$ExpectedSourceCommit,
 [Parameter(Mandatory)][ValidateCount(2,2)][string[]]$FinalCampaignProfiles,
 [Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9-]+$')][string]$Name,
 [ValidateRange(60,1800)][int]$TimeoutSeconds=600
)
# Preparation only until the coordinator schedules this after both campaigns/reloads/install.
$ErrorActionPreference='Stop'
$commit=$ExpectedSourceCommit.ToLowerInvariant()
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..')).TrimEnd('\','/')
function Full([string]$p){[IO.Path]::GetFullPath($p).TrimEnd('\','/')}
function Sha([string]$p){[string](Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash}
function Read([string]$p){Get-Content -LiteralPath $p -Raw|ConvertFrom-Json}
function Save($o,[string]$p){if(Test-Path -LiteralPath $p){throw "Immutable artifact exists: $p"};$o|ConvertTo-Json -Depth 100|Set-Content -LiteralPath $p -Encoding UTF8}
function Tree([string]$p){
 $r=[ordered]@{root=$p;exists=[bool](Test-Path -LiteralPath $p);files=@()}
 if($r.exists){
  $base=Get-Item -LiteralPath $p -Force
  $entries=@(Get-ChildItem -LiteralPath $p -Recurse -Force)
  if(($base.Attributes -band [IO.FileAttributes]::ReparsePoint) -or @($entries|Where-Object {$_.Attributes -band [IO.FileAttributes]::ReparsePoint}).Count){throw "Reparse point refused: $p"}
  $r.files=@($entries|Where-Object {!$_.PSIsContainer}|Sort-Object FullName|ForEach-Object {[ordered]@{relative=$_.FullName.Substring($p.Length+1);bytes=[long]$_.Length;sha256=Sha $_.FullName}})
 };return $r
}
function SameTree($expected){
 $now=Tree ([string]$expected.root)
 if($now.exists -ne $expected.exists -or $now.files.Count -ne @($expected.files).Count){throw "Protected tree existence/census changed: $($expected.root)"}
 $lookup=@{};foreach($f in @($expected.files)){$lookup[[string]$f.relative]=$f}
 foreach($f in $now.files){$old=$lookup[$f.relative];if(!$old -or $f.bytes -ne $old.bytes -or $f.sha256 -ine $old.sha256){throw "Protected/payload file changed: $($expected.root)/$($f.relative)"}}
 return $now
}
$ir=Full (Resolve-Path -LiteralPath $InstallerReviewRoot).Path
$compiled=Read (Join-Path $ir 'Compile.json');$installed=Read (Join-Path $ir 'Install-Acceptance.json')
if(!$compiled.passed -or !$installed.passed -or $compiled.sourceCommit -cne $commit -or $installed.sourceCommit -cne $commit -or
 !$installed.separateAppId -or !$installed.primaryInstallationAndProfilesUnchanged -or $installed.observedExitCode -ne 0){throw 'Require actual successful candidate separate installer acceptance.'}
$package=Full $compiled.package;$install=Full $installed.installRoot
if($install -ine (Full $compiled.installRoot)){throw 'Installer path binding differs.'}
$release=Read (Join-Path $package 'ReleaseBuild.json')
if($release.sourceCommit -cne $commit -or $release.configuration -cne 'Shipping' -or $release.version -cne '0.04' -or $release.platform -cne 'Win64' -or $release.rehearsal){throw 'Require exact frozen candidate release payload.'}
$proof=Join-Path $project "ReviewArtifacts/SinglePlayer-20261224/$Name"
$profile=Join-Path $project "Saved/Loop13-ShippingRehearsal-$Name"
if((Test-Path -LiteralPath $proof) -or (Test-Path -LiteralPath $profile)){throw 'Smoke proof and isolated profile must both be fresh.'}
$finalRoots=@($FinalCampaignProfiles|ForEach-Object {Full (Resolve-Path -LiteralPath $_).Path})
if($finalRoots[0] -ieq $finalRoots[1]){throw 'Two distinct actual final campaign profiles are required.'}
foreach($p in $finalRoots){if(@($compiled.protectedBefore.trees|Where-Object {(Full $_.root) -ieq $p -and $_.exists}).Count -ne 1){throw "Actual final profile is missing from the installer protection baseline: $p"}}
foreach($t in $compiled.protectedBefore.trees){
 $p=Full $t.root
 foreach($own in @($proof,$profile)){if($own -ieq $p -or $own.StartsWith($p+'\',[StringComparison]::OrdinalIgnoreCase) -or $p.StartsWith($own+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Smoke paths overlap a protected original.'}}
}
if((Sha $compiled.primaryInstaller) -ine $compiled.primaryInstallerSha256 -or (Sha $compiled.installer) -ine $installed.installerSha256){throw 'Primary/rehearsal installer hash changed.'}
$null=SameTree $compiled.payload
$installedBefore=Tree $install
$lookup=@{};foreach($f in $installed.files){$lookup[[string]$f.relative]=$f}
foreach($f in $installedBefore.files){
 $old=$lookup[$f.relative]
 if($old){if($f.sha256 -ine $old.sha256 -or $f.bytes -ne $old.bytes){throw "Installed payload differs: $($f.relative)"};$lookup.Remove($f.relative)}
 elseif($f.relative -notmatch '^unins\d+\.(exe|dat|msg)$'){throw "Unexpected installed file: $($f.relative)"}
}
if($lookup.Count){throw 'Installed payload files are missing.'}
$mainKey='HKCU:/Software/Microsoft/Windows/CurrentVersion/Uninstall/{5D4C82C4-2116-4307-81A7-1CF8048C7781}_is1'
function MainIdentity {if(Test-Path -LiteralPath $mainKey){Get-ItemProperty -LiteralPath $mainKey|Select-Object DisplayName,DisplayVersion,InstallLocation,UninstallString,QuietUninstallString,InstallDate}else{$null}}
function AssertOriginals {
 if((ConvertTo-Json -InputObject (MainIdentity) -Depth 20 -Compress) -cne (ConvertTo-Json -InputObject $compiled.protectedBefore.primaryIdentity -Depth 20 -Compress)){throw 'Primary installation registry identity changed.'}
 if((Sha $compiled.primaryInstaller) -ine $compiled.primaryInstallerSha256 -or (Sha $compiled.installer) -ine $installed.installerSha256){throw 'Installer bytes changed.'}
 $trees=@(foreach($t in $compiled.protectedBefore.trees){SameTree $t})
 $p=SameTree $compiled.payload;$i=SameTree $installedBefore
 return [ordered]@{primaryIdentity=MainIdentity;trees=$trees;package=$p;installed=$i;primaryInstallerSha256=Sha $compiled.primaryInstaller;rehearsalInstallerSha256=Sha $compiled.installer}
}
$before=AssertOriginals
$active=@(Get-Process -ErrorAction SilentlyContinue|Where-Object {$_.ProcessName -like 'UnrealAA*' -or $_.ProcessName -like 'UnrealEditor*'})
if($active.Count){throw 'Native scheduling guard: an Unreal game/editor is still running.'}
$null=New-Item -ItemType Directory -Path $proof,"$profile/Saved/SaveGames","$profile/Saved/ShippingRehearsal"
$producerRoot=Join-Path $proof 'ExecutionProducers';$null=New-Item -ItemType Directory -Path $producerRoot
$verifier=Join-Path $PSScriptRoot 'verify_candidate_installed_smoke.py'
Copy-Item -LiteralPath $PSCommandPath -Destination (Join-Path $producerRoot 'run_candidate_installed_smoke.ps1')
Copy-Item -LiteralPath $verifier -Destination (Join-Path $producerRoot 'verify_candidate_installed_smoke.py')
Copy-Item -LiteralPath (Join-Path $ir 'Compile.json') -Destination (Join-Path $proof 'Installer-Compile.json')
Copy-Item -LiteralPath (Join-Path $ir 'Install-Acceptance.json') -Destination (Join-Path $proof 'Installer-Install-Acceptance.json')
Save ([ordered]@{schema=1;sourceCommit=$commit;package=$package;installedRoot=$install;installerReview=$ir;profile=$profile;proof=$proof;
 freshSmokeProfile=$true;finalCampaignProfilesNotUsed=$true;protectedFinalCampaignProfiles=$finalRoots;timeoutSeconds=$TimeoutSeconds;renderer='RenderOffscreen';muted=$true;
 producerSha256=[ordered]@{'run_candidate_installed_smoke.ps1'=Sha $PSCommandPath;'verify_candidate_installed_smoke.py'=Sha $verifier};
 scope='Installed original payload staged to the stable firewall runtime; character UI then a fresh-process reload. No bootstrap, shortcut, human upgrade, campaign, or listening certification.';
 preparedUtc=[DateTime]::UtcNow.ToString('o')}) (Join-Path $proof 'SmokeBinding.json')
Save $before (Join-Path $proof 'Originals-Before.json')
$nativeRelative='UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe'
$save=Join-Path $profile 'Saved/SaveGames/NativeWadCharacterReview.sav'
$report=Join-Path $profile 'Saved/ShippingRehearsal.json'
foreach($mode in @('characterpath','characterreload')){
 $stage=Join-Path $proof $mode;$null=New-Item -ItemType Directory -Path $stage
 if(Test-Path -LiteralPath $report){throw 'Stale native report exists before a smoke phase.'}
 $suffix=if($mode -eq 'characterpath'){'mage-active-feather-fall'}else{'mage-restored-active-feather-fall'}
 $shot=Join-Path $profile "Saved/ShippingRehearsal/Review-$suffix.png"
 if(Test-Path -LiteralPath $shot){throw 'Stale phase screenshot exists.'}
 $saveBefore=if(Test-Path -LiteralPath $save){Sha $save}else{$null}
 if(($mode -eq 'characterpath' -and $saveBefore) -or ($mode -eq 'characterreload' -and !$saveBefore)){throw 'Wrong checkpoint precondition for the smoke phase.'}
 $url=if($mode -eq 'characterpath'){'/Game/Maps/WadTown'}else{'/Game/Maps/L30?WadLoad=NativeWadCharacterReview'}
 $log=Join-Path $stage 'Native.log'
 $runtime=& (Join-Path $project 'scripts/get_native_review_launch.ps1') -Executable (Join-Path $install $nativeRelative) -LogPath $log -Configuration Shipping
 Copy-Item -LiteralPath $runtime.RecordPath -Destination (Join-Path $stage 'LaunchRecord.json')
 $options=@($url,'-unattended','-nosound','-NoEOS','-NoZenAutoLaunch','-ddc=InstalledNoZenLocalFallback','-FixedSeed','-WadReviewLogicalTownViewport','-ResX=800','-ResY=500',"-UserDir=$profile","-WadShippingRehearsal=$mode",'-RenderOffscreen','-stdout','-FullStdOutLogOutput',"-abslog=$log")+$runtime.Arguments
 $quoted=($options|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
 $started=[DateTime]::UtcNow
 $run=Start-Process -FilePath $runtime.Executable -ArgumentList $quoted -WorkingDirectory (Split-Path $runtime.Executable) -WindowStyle Hidden -PassThru -RedirectStandardOutput (Join-Path $stage 'Native.stdout.log') -RedirectStandardError (Join-Path $stage 'Native.stderr.log')
 $null=$run.Handle
 Save ([ordered]@{pid=$run.Id;mode=$mode;profile=$profile;installedSourceExecutable=(Join-Path $install $nativeRelative);executable=$runtime.Executable;sha256=$runtime.ExecutableSha256;launchRecord=$runtime.RecordPath;arguments=$options;startedUtc=$started.ToString('o');checkpointBeforeSha256=$saveBefore}) (Join-Path $stage 'Invocation.json')
 $timedOut=$false;$forcedStop=$false;$code=$null
 try{
  while(!$run.WaitForExit(1000)){
   if(([DateTime]::UtcNow-$started).TotalSeconds -ge $TimeoutSeconds){$timedOut=$true;if(!$run.HasExited){$run.Kill();$forcedStop=$true};$null=$run.WaitForExit(10000);break}
  }
  if($run.HasExited){$code=$run.ExitCode}
 }finally{
  Save ([ordered]@{pid=$run.Id;observedExitCode=$code;timedOut=$timedOut;forcedStop=$forcedStop;nativeExited=[bool]$run.HasExited;exitedUtc=[DateTime]::UtcNow.ToString('o')}) (Join-Path $stage 'ProcessExit.json')
  $run.Dispose()
 }
 if(Test-Path -LiteralPath $report){Move-Item -LiteralPath $report -Destination (Join-Path $stage 'Acceptance.json')}
 if(Test-Path -LiteralPath $shot){Copy-Item -LiteralPath $shot -Destination (Join-Path $stage "Review-$suffix.png")}
 if(Test-Path -LiteralPath $save){Copy-Item -LiteralPath $save -Destination (Join-Path $stage 'NativeWadCharacterReview.sav')}
 $after=AssertOriginals;Save $after (Join-Path $stage 'Originals-After.json')
 if($timedOut -or $forcedStop -or $code -ne 0){throw "Smoke $mode did not exit normally: $code; timeout=$timedOut"}
 $accept=Read (Join-Path $stage 'Acceptance.json')
 if(!$accept.passed -or $accept.configuration -cne 'Shipping' -or $accept.mode -cne $mode -or $accept.failure -cne ''){throw "Native $mode failed: $($accept.failure)"}
 if(!(Test-Path -LiteralPath $shot) -or !(Test-Path -LiteralPath $save)){throw 'Native screenshot/checkpoint missing.'}
 if($mode -eq 'characterreload' -and (Sha $save) -ine $saveBefore){throw 'The original character checkpoint changed during reload.'}
}
Save ([ordered]@{complete=$true;sourceCommit=$commit;finishedUtc=[DateTime]::UtcNow.ToString('o');independentAcceptancePending=$true;humanInteractiveUpgradeCertified=$false}) (Join-Path $proof 'ExecutionComplete.json')
"Installed candidate smoke executions finished. Independently verify before uninstalling: $proof"
