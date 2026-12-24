param(
    [string]$SourceSnapshot='F:/lshields/UnrealAA/UnrealAA/ReviewArtifacts/SinglePlayer-20261217/Editor81-SourceInputs.json'
)
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$name='EarnedPaladinDestruction03'
$source="$root/Saved/Loop13-EarnedPaladinDestruction02-ShippingRehearsal/Saved/SaveGames"
$slot='NativeWadCampaignTown1Review'
# Captured from actual Destruction02 third normal Q1 Town return, before Q6 purchases; Destruction02 remains partial.
$pin='c9875637e73daa6c7c77565ad0a682df1a2e1a4dcf35dcd00dc1b47dced3a37a'
$pinCapturedUtc='2026-12-24T22:47:10.771918+00:00'
$lineagePin='fbf8fc4c9de62a6fd731d59bfdb70ce5e72e2830ea77f8055c4ddb691de9e326'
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
if((Test-Path -LiteralPath $profile) -or (Test-Path -LiteralPath $proof) -or (Test-Path -LiteralPath $log)){throw 'Immutable Destruction03 profile, evidence or log already exists.'}
python "$root/Saved/AgentWork/check_unreal_build_safety.py"
if($LASTEXITCODE -ne 0){throw 'Another Unreal game, test, cooker or build is still active.'}
if(!(Test-Path -LiteralPath "$source/$slot.sav") -or (Sha "$source/$slot.sav") -cne $pin){throw 'Actual third earned Destruction02 funding Town1 source does not match the pinned earned alias.'}
if(!(Test-Path -LiteralPath $SourceSnapshot)){throw 'Create the actual Editor81 source/module snapshot after compiling before launching Destruction03.'}
$snapshot=Get-Content -LiteralPath $SourceSnapshot -Raw|ConvertFrom-Json
$moduleHash=Sha $module
$moduleKey='Plugins/AmuletsAndArmorPort/Binaries/Win64/UnrealEditor-AAOriginal.dll'
$moduleExpected=$snapshot.modules.PSObject.Properties[$moduleKey].Value
if(!$moduleExpected -or $moduleHash -cne ([string]$moduleExpected).ToLowerInvariant()){throw 'Loaded AAOriginal module does not match the actual path-keyed Editor81 snapshot.'}
foreach($entry in $snapshot.files.PSObject.Properties){
    $path=Join-Path $root $entry.Name
    if(!(Test-Path -LiteralPath $path) -or (Sha $path) -cne ([string]$entry.Value).ToLowerInvariant()){throw "Current source differs from the consumed Editor81 snapshot: $($entry.Name)"}
}
$protected=@(Get-ChildItem -LiteralPath $source -File -Filter *.sav|Sort-Object Name|ForEach-Object {[ordered]@{Path=$_.FullName;Hash=Sha $_.FullName;Bytes=$_.Length}})
if(!$protected.Count){throw 'No original earned saves found.'}
$lineagePath="$root/ReviewArtifacts/SinglePlayer-20261217/EarnedPaladinDestruction02/PartialContinuation.json"
if(!(Test-Path -LiteralPath $lineagePath) -or (Sha $lineagePath) -cne $lineagePin){throw 'Exact independent partial-funding lineage is required.'}
# This read-only verifier checks actual funding, source alias and native quest-selection rules before cloning.
python "$root/Saved/AgentWork/verify_earned_paladin_destruction03.py" --preflight
if($LASTEXITCODE -ne 0){throw 'Actual earned source and independent partial lineage preflight failed.'}
$fundedPath="$root/ReviewArtifacts/SinglePlayer-20261217/EarnedPaladinDestruction02/FundedSource.json"
$fundedHash=Sha $fundedPath
if(Test-Path -LiteralPath "$source/NativeWadCampaignTown6Review.sav"){throw 'Source already contains the target Town6 alias.'}
$null=New-Item -ItemType Directory -Path "$profile/Saved/SaveGames","$proof/LoadedSource"
foreach($entry in $protected){
    $target=Join-Path "$profile/Saved/SaveGames" ([IO.Path]::GetFileName($entry.Path))
    Copy-Item -LiteralPath $entry.Path -Destination $target
    if((Sha $target) -cne $entry.Hash -or (Sha $entry.Path) -cne $entry.Hash){throw 'Original/clone bytes changed before launch.'}
}
Copy-Item -LiteralPath $SourceSnapshot -Destination "$proof/Editor81-SourceInputs.json"
foreach($namePart in @('NativeWadGameplayReview.cpp','NativeWadLogicalCampaignViewport.cpp')){
    $path="$root/Plugins/AmuletsAndArmorPort/Source/AAOriginal/Private/$namePart"
    Copy-Item -LiteralPath $path -Destination "$proof/LoadedSource/$namePart"
    if((Sha "$proof/LoadedSource/$namePart") -cne (Sha $path)){throw 'Consumed source snapshot copy differs.'}
}
Copy-Item -LiteralPath $lineagePath -Destination "$proof/SourceDestruction02-PartialContinuation.json"
if((Sha "$proof/SourceDestruction02-PartialContinuation.json") -cne $lineagePin){throw 'Consumed partial funding lineage copy differs.'}
Copy-Item -LiteralPath $fundedPath -Destination "$proof/SourceDestruction02-FundedSource.json"
if((Sha "$proof/SourceDestruction02-FundedSource.json") -cne $fundedHash){throw 'Consumed independent funded source record differs.'}
$loadedAliasInitialHash=Sha "$profile/Saved/SaveGames/$slot.sav"
$cloned=@(Get-ChildItem -LiteralPath "$profile/Saved/SaveGames" -File -Filter *.sav|Sort-Object Name|ForEach-Object {[ordered]@{Name=$_.Name;Hash=Sha $_.FullName}})
$sourceCommit=(&git -C $root rev-parse HEAD).Trim()
$options=@("$root/UnrealAA.uproject","/Game/Maps/WadTown?WadLoad=$slot",'-game','-unattended','-NoEOS','-nosound','-NoZenAutoLaunch','-ddc=InstalledNoZenLocalFallback','-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400','-nullrhi','-WadReviewLogicalCampaignViewport','-WadReviewLogicalTownViewport',"-UserDir=$profile","-abslog=$log",'-TestExit=Native WAD port review finished',"-ExecCmds=t.MaxFPS 0,AA.ExportNativeWadPortReview destructionpreparedchain $proof/Review.png 512",'-WadReviewNamedTactics','-WadReviewProgress','-WadReviewPaladin')
$options+=& "$root/scripts/native_review_network_arguments.ps1"
if(@($options|Where-Object {$_ -match '(?i)Wad(?:Items|XP|Health|Mana|Attributes)='}).Count){throw 'An injected resource argument was introduced.'}
$quoted=($options|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
$started=[DateTime]::UtcNow
$run=Start-Process -FilePath $exe -ArgumentList $quoted -WorkingDirectory (Split-Path $exe) -WindowStyle Hidden -PassThru
$pidValue=$run.Id
SaveExclusive "$proof/Invocation.json" ([ordered]@{pid=$pidValue;startedUtc=$started.ToString('o');profile=$profile;arguments=$options;originalSaveHashes=$protected;clonedSaveHashes=$cloned;loadedAlias=$slot;loadedAliasInitialSha256=$loadedAliasInitialHash;scope='Bounded third earned Destruction02 Q1 Town return through normal paid Q6 preparation and original Q6 return; no new funding expected; prior Destruction02 remains partial. Not fresh, all-30-map, installer or rendered acceptance.';logical=$true;sourceCommit=$sourceCommit;snapshotHead=$snapshot.head;sourceSnapshot=$SourceSnapshot;sourceSnapshotSha256=Sha $SourceSnapshot;moduleSha256=$moduleHash;declaredEditorBuild='Editor81';executableSha256=Sha $exe;runnerSha256=Sha $PSCommandPath;sourceProfile='Loop13-EarnedPaladinDestruction02-ShippingRehearsal';sourcePartialLineageSha256=$lineagePin;sourceFundedRecordSha256=$fundedHash;sourceAliasPinCapturedUtc=$pinCapturedUtc;sourceFailedCampaignRemainsFailed=$true;priorDestruction02RemainsPartial=$true;wallTimeoutMinutes=30;injectedResources=$false})
$null=$run.Handle;$deadline=$started.AddMinutes(30);$timedOut=$false;$forcedStop=$false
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
try {
    while(!$run.WaitForExit(1000)){
        CaptureProgress
        if([DateTime]::UtcNow -ge $deadline){$timedOut=$true;break}
    }
} finally {
    if(!$run.HasExited){$forcedStop=$true;Stop-Process -Id $pidValue -Force;$run.WaitForExit()}
    $code=$run.ExitCode;$run.Dispose();CaptureProgress
}
$unchanged=$true
$after=@(Get-ChildItem -LiteralPath $source -File -Filter *.sav|Sort-Object Name)
if($after.Count -ne $protected.Count){$unchanged=$false}
foreach($entry in $protected){if(!(Test-Path -LiteralPath $entry.Path) -or (Sha $entry.Path) -cne $entry.Hash){$unchanged=$false}}
if((Sha $lineagePath) -cne $lineagePin -or (Sha "$proof/SourceDestruction02-PartialContinuation.json") -cne $lineagePin -or (Sha $fundedPath) -cne $fundedHash -or (Sha "$proof/SourceDestruction02-FundedSource.json") -cne $fundedHash){$unchanged=$false}
if(Test-Path "$profile/Saved/LogicalCampaignViewport.json"){Copy-Item "$profile/Saved/LogicalCampaignViewport.json" "$proof/LogicalCampaignViewport.json"}
SaveExclusive "$proof/ProcessExit.json" ([ordered]@{processId=$pidValue;observedExitCode=$code;originalSavesPreserved=$unchanged;timedOut=$timedOut;forcedStop=$forcedStop;finishedUtc=[DateTime]::UtcNow.ToString('o');progressCapture=[ordered]@{snapshots=$progressRows;partialReads=$partialReads;finalReadSucceeded=$finalProgressRead;continuousCoverageClaimed=$false;qualification='Periodic best-effort native snapshots only; sharing/partial reads are counted and never synthesized.'};semanticAcceptancePending=$true})
if(!$unchanged){throw 'A protected original Destruction02 file or partial lineage changed.'}
if($timedOut){throw 'Destruction03 exceeded its thirty-minute wall bound.'}
Write-Output "Earned Destruction03 process exit $code; native semantic, ownership and normal Q6 return verification remains required."
exit $code
