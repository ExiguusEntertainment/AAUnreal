param(
    [string]$SourceSnapshot='F:/lshields/UnrealAA/UnrealAA/ReviewArtifacts/SinglePlayer-20261217/Editor82-SourceInputs.json'
)
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$name='EarnedPaladinQ5Continuous01'
$source="$root/Saved/Loop13-Shipping-Paladin-20261217-09ShippingRehearsalProfile/Saved/SaveGames"
$slot='NativeWadCampaignTown4Review'
# Inspected actual fresh Paladin09 Town4 before any Q5 map entry; original failure remains failed.
$pin='b01be704ee75410c5acd481ff4d2ce065a05d699390f918c16301b5bf1630580'
$pinCapturedUtc='2026-12-25T00:34:34.282654+00:00'
$lineagePin='27435febabe6912a2dd83d8f169e70393ffa5696c0a4a16340c2d533ff3a9a37'
$profile="$root/Saved/Loop13-$name-ShippingRehearsal"
$proof="$root/ReviewArtifacts/SinglePlayer-20261217/$name"
$log="$root/Saved/Logs/SinglePlayer-20261217-$name.log"
$module="$root/Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll"
$exe='M:/Games/UE_5.6/Engine/Binaries/Win64/UnrealEditor.exe'
function Sha([string]$Path){(Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()}
function SaveExclusive([string]$Path,$Data){
    $bytes=(New-Object Text.UTF8Encoding($false)).GetBytes(($Data|ConvertTo-Json -Depth 12)+"`n")
    $file=[IO.File]::Open($Path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    try{$file.Write($bytes,0,$bytes.Length)}finally{$file.Dispose()}
}
if((Test-Path -LiteralPath $profile) -or (Test-Path -LiteralPath $proof) -or (Test-Path -LiteralPath $log)){throw 'Immutable Q5Continuous01 profile, evidence or log already exists.'}
python "$root/Saved/AgentWork/check_unreal_build_safety.py"
if($LASTEXITCODE -ne 0){throw 'Another Unreal game, test, cooker or build is still active.'}
if(!(Test-Path -LiteralPath "$source/$slot.sav") -or (Sha "$source/$slot.sav") -cne $pin){throw 'Actual fresh Paladin09 Town4 does not match the pinned earned alias.'}
if(!(Test-Path -LiteralPath $SourceSnapshot)){throw 'Create the actual Editor82 source/module snapshot after compiling before launching Q5Continuous01.'}
$snapshot=Get-Content -LiteralPath $SourceSnapshot -Raw|ConvertFrom-Json
$moduleHash=Sha $module
$moduleKey='Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll'
$moduleExpected=$snapshot.modules.PSObject.Properties[$moduleKey].Value
if(!$moduleExpected -or $moduleHash -cne ([string]$moduleExpected).ToLowerInvariant()){throw 'Loaded AAOriginal module does not match the actual path-keyed Editor82 snapshot.'}
foreach($entry in $snapshot.files.PSObject.Properties){
    $path=Join-Path $root $entry.Name
    if(!(Test-Path -LiteralPath $path) -or (Sha $path) -cne ([string]$entry.Value).ToLowerInvariant()){throw "Current source differs from the consumed Editor82 snapshot: $($entry.Name)"}
}
$protected=@(Get-ChildItem -LiteralPath $source -File -Filter *.sav|Sort-Object Name|ForEach-Object {[ordered]@{Path=$_.FullName;Hash=Sha $_.FullName;Bytes=$_.Length}})
if(!$protected.Count){throw 'No original earned saves found.'}
$lineagePath="$root/ReviewArtifacts/Loop13-Shipping-Paladin-20261217-09/FailureSummary.json"
if(!(Test-Path -LiteralPath $lineagePath) -or (Sha $lineagePath) -cne $lineagePin){throw 'Exact preserved failed Paladin09 lineage is required.'}
$lineage=Get-Content -LiteralPath $lineagePath -Raw|ConvertFrom-Json
if($lineage.passed -ne $false -or $lineage.complete -ne $false -or $lineage.nativeSemanticFailure -ne $true -or $lineage.map -cne 'L73' -or $lineage.routePoint -ne 79){throw 'Original fresh Paladin09 failure qualification differs.'}
python "$root/Saved/AgentWork/inspect_earned_paladin_q5_continuous01.py" --source "$source/$slot.sav"
if($LASTEXITCODE -ne 0){throw 'Actual earned Town4 checkpoint gate failed.'}
if(Test-Path -LiteralPath "$source/NativeWadCampaignTown5Review.sav"){throw 'Original failed source unexpectedly already contains Town5.'}
$null=New-Item -ItemType Directory -Path "$profile/Saved/SaveGames","$proof/LoadedSource"
foreach($entry in $protected){
    $target=Join-Path "$profile/Saved/SaveGames" ([IO.Path]::GetFileName($entry.Path))
    Copy-Item -LiteralPath $entry.Path -Destination $target
    if((Sha $target) -cne $entry.Hash -or (Sha $entry.Path) -cne $entry.Hash){throw 'Original/clone bytes changed before launch.'}
}
Copy-Item -LiteralPath $SourceSnapshot -Destination "$proof/Editor82-SourceInputs.json"
# Archive exact source inputs and the actually loaded module, without touching either.
foreach($entry in $snapshot.files.PSObject.Properties){
    $path=Join-Path $root $entry.Name
    $target=Join-Path "$proof/LoadedSource" $entry.Name
    $null=New-Item -ItemType Directory -Path (Split-Path $target) -Force
    Copy-Item -LiteralPath $path -Destination $target
    if((Sha $target) -cne ([string]$entry.Value).ToLowerInvariant()){throw 'Consumed source archive differs.'}
}
$null=New-Item -ItemType Directory -Path "$proof/LoadedModule"
Copy-Item -LiteralPath $module -Destination "$proof/LoadedModule/UnrealEditor-AAOriginal.dll"
if((Sha "$proof/LoadedModule/UnrealEditor-AAOriginal.dll") -cne $moduleHash){throw 'Actually loaded module archive differs.'}
Copy-Item -LiteralPath $lineagePath -Destination "$proof/SourcePaladin09-FailureSummary.json"
if((Sha "$proof/SourcePaladin09-FailureSummary.json") -cne $lineagePin){throw 'Failed original lineage archive differs.'}
$inspector="$root/Saved/AgentWork/inspect_earned_paladin_q5_continuous01.py"
$codec="$root/Saved/AgentWork/verify_earned_paladin_destruction03.py"
Copy-Item -LiteralPath $PSCommandPath -Destination "$proof/run_earned_paladin_q5_continuous01.ps1"
Copy-Item -LiteralPath $inspector -Destination "$proof/inspect_earned_paladin_q5_continuous01.py"
Copy-Item -LiteralPath $codec -Destination "$proof/ConsumedTaggedSaveCodec.py"
$loadedAliasInitialHash=Sha "$profile/Saved/SaveGames/$slot.sav"
$cloned=@(Get-ChildItem -LiteralPath "$profile/Saved/SaveGames" -File -Filter *.sav|Sort-Object Name|ForEach-Object {[ordered]@{Name=$_.Name;Hash=Sha $_.FullName}})
if(@($cloned|Where-Object {$_.Name -ceq 'NativeWadCampaignTown5Review.sav'}).Count){throw 'Initial clone already contains Town5; newly produced milestone cannot be established.'}
$sourceCommit=(&git -C $root rev-parse HEAD).Trim()
$options=@("$root/UnrealAA.uproject","/Game/Maps/WadTown?WadLoad=$slot",'-game','-unattended','-NoEOS','-nosound','-NoZenAutoLaunch','-ddc=InstalledNoZenLocalFallback','-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400','-nullrhi','-WadReviewLogicalCampaignViewport','-WadReviewLogicalTownViewport',"-UserDir=$profile","-abslog=$log",'-TestExit=Native WAD port review finished',"-ExecCmds=t.MaxFPS 0,AA.ExportNativeWadPortReview lostcitypreparedchain $proof/Review.png 512",'-WadReviewNamedTactics','-WadReviewProgress','-WadReviewPaladin')
$options+=& "$root/scripts/native_review_network_arguments.ps1"
if(@($options|Where-Object {$_ -match '(?i)Wad(?:Items|XP|Health|Mana|Attributes)='}).Count){throw 'An injected resource argument was introduced.'}
$quoted=($options|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
$started=[DateTime]::UtcNow
$run=Start-Process -FilePath $exe -ArgumentList $quoted -WorkingDirectory (Split-Path $exe) -WindowStyle Hidden -PassThru
$pidValue=$run.Id
SaveExclusive "$proof/Invocation.json" ([ordered]@{pid=$pidValue;startedUtc=$started.ToString('o');profile=$profile;arguments=$options;originalSaveHashes=$protected;clonedSaveHashes=$cloned;loadedAlias=$slot;loadedAliasInitialSha256=$loadedAliasInitialHash;scope='DIAGNOSTIC continuous actual fresh Paladin09 Town4 through normal paid Q5 preparation and L74/L73/L72. Stops after observing a newly written valid Town5 milestone, native failure or wall bound. Existing native mode may begin later progression before polling stops it. Not native full-route, fresh, installer or rendered acceptance.';logical=$true;sourceCommit=$sourceCommit;snapshotHead=$snapshot.head;sourceSnapshot=$SourceSnapshot;sourceSnapshotSha256=Sha $SourceSnapshot;moduleSha256=$moduleHash;declaredEditorBuild='Editor82';executableSha256=Sha $exe;runnerSha256=Sha $PSCommandPath;sourceProfile='Loop13-Shipping-Paladin-20261217-09ShippingRehearsalProfile';sourceFailureLineageSha256=$lineagePin;inspectorSha256=Sha $inspector;codecSha256=Sha $codec;diagnosticOnly=$true;sourceAliasPinCapturedUtc=$pinCapturedUtc;sourceFailedCampaignRemainsFailed=$true;originalPaladin09RemainsFailed=$true;wallTimeoutMinutes=30;injectedResources=$false})
$null=$run.Handle;$deadline=$started.AddMinutes(30);$timedOut=$false;$forcedStop=$false;$town5Observed=$false;$town5Gate=$null;$town5ObservedUtc=$null;$town5GateErrors=0;$town5ObservedBeforeStop=$false
$progressPath="$proof/ReviewProgress.json";$history="$proof/Progress.jsonl";$progressRows=0;$partialReads=0;$lastProgress='';$finalProgressRead=$false
function CaptureProgress {
    if(!(Test-Path -LiteralPath $progressPath)){return}
    try {
        $stream=[IO.File]::Open($progressPath,[IO.FileMode]::Open,[IO.FileAccess]::Read,([IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete))
        try {$reader=New-Object IO.StreamReader($stream);try{$text=$reader.ReadToEnd()}finally{$reader.Dispose()}}finally{$stream.Dispose()}
        $value=$text|ConvertFrom-Json
        if($text -ne $script:lastProgress){
            $row=[ordered]@{observedUtc=[DateTime]::UtcNow.ToString('o');native=$value}|ConvertTo-Json -Depth 16 -Compress
            [IO.File]::AppendAllText($history,$row+"`n",(New-Object Text.UTF8Encoding($false)))
            $script:progressRows++;$script:lastProgress=$text
        }
        $script:finalProgressRead=$true
    } catch {$script:partialReads++;$script:finalProgressRead=$false}
}
$town5Path="$profile/Saved/SaveGames/NativeWadCampaignTown5Review.sav"
$journalPath="$profile/Saved/ReviewDamage.jsonl"
try {
    while(!$run.WaitForExit(1000)){
        CaptureProgress
        if(Test-Path -LiteralPath $town5Path){
            $gateOutput=& python $inspector --town5 $town5Path 2>$null
            if($LASTEXITCODE -eq 0){
                $town5Gate=($gateOutput -join "`n")|ConvertFrom-Json
                $town5Observed=$true;$town5ObservedBeforeStop=$true;$town5ObservedUtc=[DateTime]::UtcNow.ToString('o');break
            }else{$town5GateErrors++}
        }
        if([DateTime]::UtcNow -ge $deadline){$timedOut=$true;break}
    }
} finally {
    if(!$run.HasExited){$forcedStop=$true;Stop-Process -Id $pidValue -Force;$run.WaitForExit()}
    $code=$run.ExitCode;$run.Dispose();CaptureProgress
}
# Preserve immediate damage telemetry on success, native failure and timeout alike.
$journalPresent=Test-Path -LiteralPath $journalPath
$journalHash=$null
if($journalPresent){
    Copy-Item -LiteralPath $journalPath -Destination "$proof/ReviewDamage.jsonl"
    $journalHash=Sha $journalPath
    if((Sha "$proof/ReviewDamage.jsonl") -cne $journalHash){throw 'Actual damage journal archive differs.'}
}
if(Test-Path -LiteralPath $town5Path){
    if(!$town5Observed){
        $gateOutput=& python $inspector --town5 $town5Path 2>$null
        if($LASTEXITCODE -eq 0){$town5Gate=($gateOutput -join "`n")|ConvertFrom-Json;$town5Observed=$true;$town5ObservedUtc=[DateTime]::UtcNow.ToString('o')}
        else{$town5GateErrors++}
    }
    Copy-Item -LiteralPath $town5Path -Destination "$proof/Actual-NewTown5.sav"
}
if($town5Observed){SaveExclusive "$proof/ObservedTown5Milestone.json" ([ordered]@{observedUtc=$town5ObservedUtc;checkpointGate=$town5Gate;newAliasAbsentFromInitialClone=$true;observedBeforeProcessStop=$town5ObservedBeforeStop;diagnosticOnly=$true;nativeSemanticCompletionClaimed=$false;laterProgressionMayHaveBegunBeforePollingStop=$true})}
$unchanged=$true
$after=@(Get-ChildItem -LiteralPath $source -File -Filter *.sav|Sort-Object Name)
if($after.Count -ne $protected.Count){$unchanged=$false}
foreach($entry in $protected){if(!(Test-Path -LiteralPath $entry.Path) -or (Sha $entry.Path) -cne $entry.Hash){$unchanged=$false}}
if((Sha $lineagePath) -cne $lineagePin -or (Sha "$proof/SourcePaladin09-FailureSummary.json") -cne $lineagePin){$unchanged=$false}
if(Test-Path "$profile/Saved/LogicalCampaignViewport.json"){Copy-Item "$profile/Saved/LogicalCampaignViewport.json" "$proof/LogicalCampaignViewport.json"}
SaveExclusive "$proof/ProcessExit.json" ([ordered]@{processId=$pidValue;observedExitCode=$code;originalSavesPreserved=$unchanged;timedOut=$timedOut;forcedStop=$forcedStop;intentionalStopAfterObservedTown5=($town5ObservedBeforeStop -and $forcedStop);town5MilestoneObserved=$town5Observed;town5GateErrors=$town5GateErrors;laterProgressionMayHaveBegunBeforePollingStop=$town5Observed;finishedUtc=[DateTime]::UtcNow.ToString('o');damageJournalPresent=$journalPresent;damageJournalSha256=$journalHash;damageStagesMustNotBeSummed=$true;damageOwnerAttribution='unknown unless actually recorded';progressCapture=[ordered]@{snapshots=$progressRows;partialReads=$partialReads;finalReadSucceeded=$finalProgressRead;continuousCoverageClaimed=$false};diagnosticOnly=$true;nativeSemanticCompletionClaimed=$false;gameplayAcceptanceClaimed=$false;qualification='Native process exit and the independently observed normal Town5 milestone are distinct. Intentional polling stop does not certify native route completion or logical viewport cleanup; later progression may already have begun. Missing journal is not success.'})
if(!$unchanged){throw 'A protected original Paladin09 save or failure lineage changed.'}
python $inspector --evidence $proof
if($LASTEXITCODE -ne 0){throw 'Diagnostic inventory could not be preserved; raw native evidence remains.'}
Write-Output "Q5Continuous01 diagnostic preserved. Exit $code; observed Town5 $town5Observed; timeout $timedOut; journal $journalPresent. No gameplay acceptance claimed."
# A diagnostic can legitimately fail. ProcessExit and native files preserve its actual outcome.
exit 0
