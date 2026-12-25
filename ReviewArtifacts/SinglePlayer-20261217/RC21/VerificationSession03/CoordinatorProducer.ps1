# Prepared for root review. Run once only after original BuildResult=false and supplemental BuildAcceptance=true are recorded.
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root='F:/lshields/UnrealAA/UnrealAA'
$candidate='M:/CodexScratch/UnrealAA/SinglePlayer-20261217-RC21'
$package="$candidate/Package-v0.04/Windows"
$proof="$root/ReviewArtifacts/SinglePlayer-20261217/RC21"
$sessionRoot="$proof/VerificationSession03"
$statusPath="$sessionRoot/SessionStatus.json"
$paladinName='Loop13-Shipping-Paladin-20261217-12'
$priestName='Loop13-Shipping-Priest-20261217-14'
$paladinProof="$root/ReviewArtifacts/$paladinName";$priestProof="$root/ReviewArtifacts/$priestName"
$paladinProfile="$root/Saved/${paladinName}ShippingRehearsalProfile"
$priestProfile="$root/Saved/${priestName}ShippingRehearsalProfile"
$playerProfile="$candidate/PlayerReviewProfile"
$launcherProof="$root/ReviewArtifacts/SinglePlayer-20261225/PlayerReviewLauncher-RC21"
$installerReview="$candidate/Installer-Rehearsal-Review";$installRoot="$candidate/Installed-Rehearsal"
$smokeName='RC21-InstalledSmoke-01'
$smokeProof="$root/ReviewArtifacts/SinglePlayer-20261224/$smokeName"
$smokeProfile="$root/Saved/Loop13-ShippingRehearsal-$smokeName"
function ReadJson([string]$p){Get-Content -LiteralPath $p -Raw|ConvertFrom-Json}
function Need([bool]$ok,[string]$message){if(!$ok){throw $message}}
function TrueBool($v){return ($v -is [bool] -and $v)}
function FalseBool($v){return ($v -is [bool] -and !$v)}
function Sha([string]$p){(Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash.ToLowerInvariant()}
function Full([string]$p){[IO.Path]::GetFullPath($p).TrimEnd('\','/')}
function SamePath([string]$a,[string]$b){return ((Full $a) -ieq (Full $b))}
# No status or any other output is created until supplemental build acceptance is verified.
$build=ReadJson "$proof/BuildResult.json"
Need ((FalseBool $build.passed) -and $build.failure -ceq 'Final source/module/regression/earned inputs changed during release build.') 'Require the preserved original failed post-build module gate.'
$buildAcceptance=ReadJson "$proof/BuildAcceptance.json"
Need ((TrueBool $buildAcceptance.passed) -and (TrueBool $buildAcceptance.complete) -and (FalseBool $buildAcceptance.originalBuildResultPassed) -and (TrueBool $buildAcceptance.originalGateFailurePreserved) -and (FalseBool $buildAcceptance.originalGateRelabeledPassed) -and $buildAcceptance.basis -ceq 'unchanged-source-post-build-editor-relink-full-regression') 'Require explicit passed supplemental acceptance; do not relabel the original gate.'
Need ($buildAcceptance.originalBuildResultSha256 -ceq (Sha "$proof/BuildResult.json") -and $buildAcceptance.sourceCommit -ceq $build.sourceCommit -and (TrueBool $buildAcceptance.all432SourceHashesUnchanged) -and (TrueBool $buildAcceptance.sourceHeadUnchanged) -and $buildAcceptance.postBuildFullRegressionTests -eq 441 -and (FalseBool $buildAcceptance.earnedL12CurrentRelinkedModuleCoverageClaimed)) 'Supplemental source/regression/original-failure binding differs.'
$script:buildAcceptancePin=Sha "$proof/BuildAcceptance.json"
Need ((FalseBool $build.installed) -and (FalseBool $build.published)) 'Unexpected build disposition.'
Need (!(Test-Path -LiteralPath $sessionRoot)) 'Exclusive session already exists; inspect it without resuming or retrying.'
foreach($p in @($paladinProof,$priestProof,$paladinProfile,$priestProfile,$playerProfile,$installerReview,$installRoot,$smokeProof,$smokeProfile,"$proof/FreshPair.json","$proof/ReloadAcceptance.json")){
 Need (!(Test-Path -LiteralPath $p)) "Fresh-only coordinator refuses an existing attempt/output/profile: $p"
}
$null=New-Item -ItemType Directory -Path $sessionRoot
$script:state=[ordered]@{schema=1;candidate='RC21';coordinatorPid=$PID;startedUtc=[DateTime]::UtcNow.ToString('o');updatedUtc=$null;status='running';phase='preflight';passed=$false;complete=$false;error=$null;activeChildIds=@();sourceCommit=$null;installer=$null;installerSha256=$null;executableSha256=$null;completedPhases=@();primaryInstallerLaunched=$false;published=$false;playerGameLaunched=$false;humanReviewPending=$true}
function SaveStatus {
 $script:state.updatedUtc=[DateTime]::UtcNow.ToString('o')
 [IO.File]::WriteAllText($statusPath,($script:state|ConvertTo-Json -Depth 15)+"`n",(New-Object Text.UTF8Encoding($false)))
}
$bytes=(New-Object Text.UTF8Encoding($false)).GetBytes(($script:state|ConvertTo-Json -Depth 15)+"`n")
$stream=[IO.File]::Open($statusPath,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::Read)
try{$stream.Write($bytes,0,$bytes.Length)}finally{$stream.Dispose()}
function Phase([string]$name){
 $script:state.phase=$name;SaveStatus
 [IO.File]::AppendAllText("$root/LOG.md",("`r`n{0} - RC21 verification phase started: {1}. No acceptance inferred.`r`n" -f [DateTime]::UtcNow.ToString('yyyy-MM-dd'),$name),[Text.Encoding]::ASCII)
}
function Done {
 $script:state.completedPhases+=@($script:state.phase);SaveStatus
 [IO.File]::AppendAllText("$root/LOG.md",("`r`n{0} - RC21 verification phase passed checked proof: {1}.`r`n" -f [DateTime]::UtcNow.ToString('yyyy-MM-dd'),$script:state.phase),[Text.Encoding]::ASCII)
}
function Child([string]$exe,[string[]]$options){
 $stem="$sessionRoot/Session-$($script:state.phase)"
 Need (!(Test-Path "$stem.stdout") -and !(Test-Path "$stem.stderr")) 'Exclusive child logs already exist.'
 $line=($options|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
 $child=Start-Process -FilePath $exe -ArgumentList $line -WorkingDirectory $root -WindowStyle Hidden -PassThru -RedirectStandardOutput "$stem.stdout" -RedirectStandardError "$stem.stderr"
 $null=$child.Handle
 $script:state.activeChildIds=@($child.Id);SaveStatus
 try{while(!$child.WaitForExit(1000)){SaveStatus};$code=$child.ExitCode}
 finally{$child.Dispose();$script:state.activeChildIds=@();SaveStatus}
 Need ($code -eq 0) "Child failed during $($script:state.phase), exit $code. Preserve proof and stop; no retries."
}
function Python {param([Parameter(ValueFromRemainingArguments=$true)][string[]]$options) Child 'python.exe' $options}
function RunPSChild {param([string]$scriptPath,[Parameter(ValueFromRemainingArguments=$true)][string[]]$options) Child 'powershell.exe' (@('-NoProfile','-File',$scriptPath)+$options)}
function NativeGuard {
 $busy=@(Get-Process -ErrorAction SilentlyContinue|Where-Object {$_.ProcessName -like 'UnrealAA*' -or $_.ProcessName -like 'UnrealEditor*' -or $_.ProcessName -like 'AutomationTool*' -or $_.ProcessName -like 'UnrealBuildTool*'})
 Need ($busy.Count -eq 0) 'Another native game/editor/build is active; preserve this session and stop.'
}
function Seal {
 Need ((Sha "$proof/BuildAcceptance.json") -ceq $script:buildAcceptancePin -and (Sha "$proof/BuildResult.json") -ceq $buildAcceptance.originalBuildResultSha256) 'Original failure or supplemental acceptance changed.'
 Need ((Sha "$proof/PayloadVerification.json") -ceq $script:receiptPin) 'Full payload receipt changed.'
 Need ((Sha "$proof/PayloadVerificationProducer.py") -ceq $script:payload.payloadVerifierProducerSha256) 'Full reconciled payload producer changed.'
 Need ((Sha $script:installer) -ceq $script:installerPin -and (Get-Item $script:installer).Length -eq $script:installerBytes) 'Primary installer changed.'
 Need ((Sha "$package/UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe") -ceq $script:exePin) 'Shipping executable changed.'
 $release=ReadJson "$package/ReleaseBuild.json"
 Need ($release.sourceCommit -ceq $script:commit -and $release.configuration -ceq 'Shipping' -and $release.platform -ceq 'Win64' -and (FalseBool $release.rehearsal)) 'Frozen package identity changed.'
 $rows=@($script:payload.payloadHashes.PSObject.Properties)
 Need ($rows.Count -eq 33) 'Full payload receipt must enumerate all 33 hashes.'
 foreach($row in $rows){
  $path=Full (Join-Path $package $row.Name)
  Need ($path.StartsWith((Full $package)+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)) 'Unsafe payload receipt path.'
  Need ((Sha $path) -ceq ([string]$row.Value).ToLowerInvariant()) "Payload hash changed: $($row.Name)"
 }
 Need (@(Get-ChildItem -LiteralPath $package -Recurse -File).Count -eq 34) 'Payload file census differs from 33 sealed files plus manifest.'
}
function Campaign([string]$name,[string]$class,[string]$evidence,[int]$id){
 NativeGuard;Seal
 RunPSChild "$root/scripts/verify_native_campaign.ps1" @('-PackageRoot',$package,'-Name',$name,'-Phase','Campaign','-Shipping','-LogicalViewport','-ProgressReporting','-CharacterClass',$class)
 $native=ReadJson "$evidence/Campaign-shipping.json";$observer=ReadJson "$evidence/Loop13-campaign-state.json"
 Need ((TrueBool $native.passed) -and (FalseBool $native.injected_advancement) -and (FalseBool $native.used_startup_console_commands) -and $native.class -eq $id -and $native.health -gt 0) 'Fresh campaign native class/live/no-grant contract failed.'
 Need ((TrueBool $observer.passed) -and (TrueBool $observer.complete) -and $observer.character_class -eq $id -and @($observer.maps|Sort-Object -Unique).Count -eq 30) 'Fresh campaign Boolean completion/all-30 class contract failed.'
 $inv=ReadJson "$evidence/Invocation.json";$exit=ReadJson "$evidence/Campaign-exit.json"
 Need ($inv.sourceCommit -ceq $script:commit -and $inv.executableSha256 -ieq $script:exePin -and (TrueBool $inv.initiallyEmpty)) 'Fresh campaign frozen source/executable/profile binding failed.'
 Need ($exit.observedExitCode -eq 0 -and (FalseBool $exit.timedOut) -and (FalseBool $exit.forcedStop)) 'Fresh campaign did not exit normally.'
 Seal
}
try {
 Phase 'full-payload'
 NativeGuard
 if(!(Test-Path "$proof/PayloadVerification.json")){
  Need (!(Test-Path "$proof/PayloadVerificationProducer.py")) 'Incomplete prior payload verification attempt; stop.'
  Python @("$root/Saved/AgentWork/verify_dec25_rc21_reconciled_payload.py")
 }
 $script:payload=ReadJson "$proof/PayloadVerification.json"
 Need ((TrueBool $script:payload.passed) -and (FalseBool $script:payload.packageOnly) -and (FalseBool $script:payload.installed) -and (FalseBool $script:payload.published)) 'Require full passed RC21 payload and primary-installer verification.'
 Need ($script:payload.buildAcceptanceSha256 -ceq $script:buildAcceptancePin -and (FalseBool $script:payload.originalBuildResultPassed) -and (TrueBool $script:payload.originalGateFailurePreserved) -and (FalseBool $script:payload.earnedL12CurrentRelinkedModuleCoverageClaimed) -and $script:payload.actualFullRegressionCount -eq 441) 'Full payload does not consume explicit supplemental acceptance and original failure.'
 Need ((SamePath $script:payload.packageRoot $package) -and $script:payload.payloadFilesChecked -eq 33) 'Full verification package/count mismatch.'
 $script:commit=[string]$script:payload.releaseBuild.sourceCommit
 Need ($script:commit -cmatch '^[0-9a-f]{40}$' -and $script:commit -ceq $build.sourceCommit) 'Full exact source commit differs from successful build.'
 $script:installer=[string]$script:payload.installer;$script:installerPin=[string]$script:payload.installerSha256;$script:installerBytes=$script:payload.installerBytes;$script:exePin=[string]$script:payload.executableSha256
 Need ((SamePath $script:installer "$candidate/Installer/AmuletsAndArmor-Setup-v0.04.exe") -and $script:installerPin -cmatch '^[0-9a-f]{64}$' -and $script:exePin -cmatch '^[0-9a-f]{64}$') 'Invalid full verified installer/executable binding.'
 $script:receiptPin=Sha "$proof/PayloadVerification.json"
 $script:state.sourceCommit=$script:commit;$script:state.installer=$script:installer;$script:state.installerSha256=$script:installerPin;$script:state.executableSha256=$script:exePin
 Seal;Done
 Phase 'byte-archive'
 if(!(Test-Path "$proof/ProducerBinding.json")){Python @("$root/Saved/AgentWork/archive_rc21_proof_bytes.py")}
 $binding=ReadJson "$proof/ProducerBinding.json"
 Need ((TrueBool $binding.passed) -and (TrueBool $binding.rawFileSetUnchanged) -and $binding.fullPayloadVerificationSha256 -ceq $script:receiptPin) 'Byte-preservation proof failed.'
 foreach($entry in $binding.entries){Need ((Sha $entry.gzipPath) -ceq $entry.gzipSha256 -and (Sha $entry.rawPath) -ceq $entry.rawSha256) 'Existing/new byte-preservation archive or raw binding changed.'}
 Seal;Done
 Phase 'player-launcher'
 if(!(Test-Path $launcherProof)){
  Need (!(Test-Path "$candidate/PlayerReview/Play-v0.04.bat") -and !(Test-Path "$candidate/PlayerReview/Play-v0.04.bat.json")) 'Partial immutable launcher attempt exists; stop.'
  Python @("$root/Saved/AgentWork/prepare_rc21_player_review_launcher.py")
 }
 $handoff=ReadJson "$launcherProof/Handoff.json"
 Need ((TrueBool $handoff.passed) -and (FalseBool $handoff.gameLaunched) -and (TrueBool $handoff.humanReviewPending) -and (TrueBool $handoff.sealedPayloadUnchanged) -and $handoff.sourceCommit -ceq $script:commit -and $handoff.installerSha256 -ceq $script:installerPin -and $handoff.payloadHashesChecked -eq 33 -and !(Test-Path $playerProfile)) 'Existing/generated launcher handoff differs or player profile exists.'
 Need ((Sha $handoff.launcher) -ceq $handoff.launcherSha256 -and (Sha $handoff.metadata) -ceq $handoff.metadataSha256) 'Launcher bytes differ from checked handoff.'
 Seal;Done
 Phase 'paladin12-campaign';Campaign $paladinName 'Paladin' $paladinProof 8;Done
 Phase 'priest14-campaign';Campaign $priestName 'Priest' $priestProof 4;Done
 Phase 'fresh-pair'
 $freshVerifier="$root/ReviewArtifacts/SinglePlayer-20261217/VerifyFreshShippingCampaigns.py"
 Copy-Item -LiteralPath $freshVerifier -Destination "$proof/VerifyFreshShippingCampaigns.py"
 Need ((Sha $freshVerifier) -ceq (Sha "$proof/VerifyFreshShippingCampaigns.py")) 'Fresh verifier archive differs.'
 Python @("$proof/VerifyFreshShippingCampaigns.py",$priestProof,$paladinProof,'--package-root',$package,'--quest-dir',"$root/Plugins/AmuletsAndArmorPort/External/AmuletsAndArmor/Exe/MAPDESC",'--output',"$proof/FreshPair.json")
 $pair=ReadJson "$proof/FreshPair.json"
 Need ((TrueBool $pair.passed) -and $pair.payload.sourceCommit -ceq $script:commit -and @($pair.classes).Count -eq 2) 'Independent fresh pair failed.'
 foreach($row in $pair.classes){Need (@($row.maps_unique).Count -eq 30 -and $row.health -gt 0) 'Fresh pair lacks all 30/live outcome.'}
 Seal;Done
 foreach($item in @(@($paladinName,'Paladin',$paladinProof),@($priestName,'Priest',$priestProof))){
  Phase ($item[1].ToLowerInvariant()+'-reload');NativeGuard;Seal
  Need (!(Test-Path "$($item[2])/Reload-process.json") -and !(Test-Path "$($item[2])/Reload.json")) 'Reload attempt already exists; no silent resume.'
  RunPSChild "$root/scripts/verify_native_campaign.ps1" @('-PackageRoot',$package,'-Name',$item[0],'-Phase','Reload','-Shipping','-LogicalViewport','-ProgressReporting','-CharacterClass',$item[1],'-TimeoutMinutes','5')
  $reload=ReadJson "$($item[2])/Reload.json"
  Need ((TrueBool $reload.passed) -and (TrueBool $reload.complete)) 'Native reload did not pass and complete.'
  Seal;Done
 }
 Phase 'reload-acceptance'
 Python @("$root/Saved/AgentWork/verify_final_shipping_reloads.py","$proof/FreshPair.json",'--package-root',$package,'--output',"$proof/ReloadAcceptance.json")
 $reloads=ReadJson "$proof/ReloadAcceptance.json"
 Need ((TrueBool $reloads.passed) -and $reloads.payload.sourceCommit -ceq $script:commit -and @($reloads.classes).Count -eq 2) 'Independent final reload acceptance failed.'
 foreach($row in $reloads.classes){Need (TrueBool $row.passed) 'A final reload class did not pass.'}
 Seal;Done
 # Use an encoded command to pass string arrays intact across powershell.exe -File.
 $installerScript="$root/Saved/AgentWork/verify_rc04_rehearsal_installer.ps1"
 function InstallerPhase([string]$which){
  Phase ('installer-'+$which.ToLowerInvariant());NativeGuard;Seal
  $params=@{Phase=$which;PackageRoot=$package;PrimaryInstaller=$script:installer;ExpectedSourceCommit=$script:commit;ReviewRoot=$installerReview;InstallRoot=$installRoot;AdditionalProtectedProfileRoots=@($paladinProfile,$priestProfile,$playerProfile)}
  $json=$params|ConvertTo-Json -Depth 6 -Compress
  $command='$p=ConvertFrom-Json '+("'"+$json.Replace("'","''")+"'")+'; $h=@{}; $p.PSObject.Properties|ForEach-Object {$h[$_.Name]=$_.Value}; & '+("'"+$installerScript.Replace("'","''")+"'")+' @h; if(!$?){exit 1}'
  $encoded=[Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($command))
  Child 'powershell.exe' -options @('-NoProfile','-EncodedCommand',$encoded)
  $file=switch($which){'Compile'{'Compile.json'};'Install'{'Install-Acceptance.json'};'Uninstall'{'Uninstall-Acceptance.json'}}
  $accept=ReadJson "$installerReview/$file";Need (TrueBool $accept.passed) "Isolated installer $which acceptance failed."
  if($which -eq 'Uninstall'){Need ((TrueBool $accept.ownAppIdRemoved) -and (TrueBool $accept.ownDirectoryRemoved) -and (TrueBool $accept.primaryInstallationAndProfilesUnchanged)) 'Own uninstall/protection not verified.'}
  else{Need ($accept.sourceCommit -ceq $script:commit) 'Isolated installer source differs.'}
  Seal;Done
 }
 InstallerPhase 'Compile';InstallerPhase 'Install'
 Phase 'installed-smoke';NativeGuard;Seal
 $params=@{InstallerReviewRoot=$installerReview;ExpectedSourceCommit=$script:commit;FinalCampaignProfiles=@($paladinProfile,$priestProfile);Name=$smokeName}
 $json=$params|ConvertTo-Json -Depth 6 -Compress
 $command='$p=ConvertFrom-Json '+("'"+$json.Replace("'","''")+"'")+'; $h=@{}; $p.PSObject.Properties|ForEach-Object {$h[$_.Name]=$_.Value}; & '+("'"+"$root/Saved/AgentWork/run_candidate_installed_smoke.ps1"+"'")+' @h; if(!$?){exit 1}'
 Child 'powershell.exe' -options @('-NoProfile','-EncodedCommand',[Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($command)))
 $executed=ReadJson "$smokeProof/ExecutionComplete.json"
 Need ((TrueBool $executed.complete) -and $executed.sourceCommit -ceq $script:commit) 'Smoke wrapper did not complete on exact source.'
 Seal;Done
 Phase 'installed-smoke-acceptance'
 Python @("$root/Saved/AgentWork/verify_candidate_installed_smoke.py",$smokeProof,'--expected-source-commit',$script:commit)
 $smoke=ReadJson "$smokeProof/IndependentAcceptance.json"
 Need ((TrueBool $smoke.passed) -and (TrueBool $smoke.complete) -and $smoke.sourceCommit -ceq $script:commit) 'Independent installed smoke acceptance failed; do not uninstall automatically.'
 Seal;Done
 InstallerPhase 'Uninstall'
 Phase 'complete';Seal
 Need (!(Test-Path $playerProfile)) 'Player review profile unexpectedly created.'
 $script:state.status='passed';$script:state.passed=$true;$script:state.complete=$true;SaveStatus
 [IO.File]::AppendAllText("$root/LOG.md",("`r`n{0} - RC21 fresh Paladin12 and Priest14, independent final reloads, separate installer smoke and own uninstall passed checked proof. Primary installer and player game were not launched. Human review and publication remain pending.`r`n" -f [DateTime]::UtcNow.ToString('yyyy-MM-dd')),[Text.Encoding]::ASCII)
} catch {
 $script:state.status='failed';$script:state.error=$_.Exception.Message;$script:state.passed=$false;$script:state.complete=$false;SaveStatus
 $message=($script:state.error -replace '[^\x20-\x7E]',' ')
 [IO.File]::AppendAllText("$root/LOG.md",("`r`n{0} - RC21 verification stopped in {1}: {2} Evidence preserved; no retry or acceptance claimed.`r`n" -f [DateTime]::UtcNow.ToString('yyyy-MM-dd'),$script:state.phase,$message),[Text.Encoding]::ASCII)
 throw
}
