param(
    [string]$SourceSnapshot='F:/lshields/UnrealAA/UnrealAA/ReviewArtifacts/SinglePlayer-20261217/Editor81-SourceInputs.json'
)
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$name='EarnedPaladinL73Transit01'
$source="$root/Saved/Loop13-Shipping-Paladin-20261217-08ShippingRehearsalProfile/Saved/SaveGames"
$slot='NativeWadL73PotionsReview'
$pin='ca4f7699dcabb68076833e46183b3a8da3ba037b587067a962f10dd149fe3bb1'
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
if((Test-Path -LiteralPath $profile) -or (Test-Path -LiteralPath $proof) -or (Test-Path -LiteralPath $log)){throw 'Immutable Transit01 profile, evidence or log already exists.'}
python "$root/Saved/AgentWork/check_unreal_build_safety.py"
if($LASTEXITCODE -ne 0){throw 'Another Unreal game, test, cooker or build is still active.'}
if(!(Test-Path -LiteralPath "$source/$slot.sav") -or (Sha "$source/$slot.sav") -cne $pin){throw 'Actual Paladin08 Potions source does not match the pinned earned alias.'}
if(!(Test-Path -LiteralPath $SourceSnapshot)){throw 'Create the actual Editor81 source/module snapshot after compiling before launching Transit01.'}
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
$sourceReport="$root/Saved/Loop13-Shipping-Paladin-20261217-08ShippingRehearsalProfile/Saved/ShippingRehearsal.json"
$sourceOriginInvocation="$root/ReviewArtifacts/Loop13-Shipping-Paladin-20261217-08/Invocation.json"
$origin=Get-Content -LiteralPath $sourceOriginInvocation -Raw|ConvertFrom-Json
if($origin.name -cne 'Loop13-Shipping-Paladin-20261217-08' -or $origin.configuration -cne 'Shipping' -or $origin.characterClass -cne 'Paladin' -or $origin.packageSourceCommit -cne 'a8145734846a7fffd3731b64a8c2b8ced421eb87'){throw 'Actual failed RC17 Paladin08 origin is required.'}
$failure=Get-Content -LiteralPath $sourceReport -Raw|ConvertFrom-Json
if($failure.passed -isnot [bool] -or $failure.passed -or $failure.class -ne 8){throw 'Original Paladin08 failure report is required; a successful or other-class profile may not replace it.'}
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
Copy-Item -LiteralPath $sourceReport -Destination "$proof/SourcePaladin08-FailedShippingReport.json"
Copy-Item -LiteralPath $sourceOriginInvocation -Destination "$proof/SourcePaladin08-Invocation.json"
$loadedAliasInitialHash=Sha "$profile/Saved/SaveGames/$slot.sav"
$cloned=@(Get-ChildItem -LiteralPath "$profile/Saved/SaveGames" -File -Filter *.sav|Sort-Object Name|ForEach-Object {[ordered]@{Name=$_.Name;Hash=Sha $_.FullName}})
$sourceCommit=(&git -C $root rev-parse HEAD).Trim()
$options=@("$root/UnrealAA.uproject","/Game/Maps/L73?WadLoad=$slot",'-game','-unattended','-NoEOS','-nosound','-NoZenAutoLaunch','-ddc=InstalledNoZenLocalFallback','-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400','-nullrhi','-WadReviewLogicalCampaignViewport','-WadReviewLogicalTownViewport',"-UserDir=$profile","-abslog=$log",'-TestExit=Native WAD port review finished',"-ExecCmds=t.MaxFPS 0,AA.ExportNativeWadPortReview campaignl73chain $proof/Review.png 512",'-WadReviewNamedTactics','-WadReviewProgress','-WadReviewPaladin')
$options+=& "$root/scripts/native_review_network_arguments.ps1"
if(@($options|Where-Object {$_ -match '(?i)Wad(?:Items|XP|Health|Mana|Attributes)='}).Count){throw 'An injected resource argument was introduced.'}
$quoted=($options|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
$started=[DateTime]::UtcNow
$run=Start-Process -FilePath $exe -ArgumentList $quoted -WorkingDirectory (Split-Path $exe) -WindowStyle Hidden -PassThru
$pidValue=$run.Id
SaveExclusive "$proof/Invocation.json" ([ordered]@{pid=$pidValue;startedUtc=$started.ToString('o');profile=$profile;arguments=$options;originalSaveHashes=$protected;clonedSaveHashes=$cloned;loadedAlias=$slot;loadedAliasInitialSha256=$loadedAliasInitialHash;scope='Bounded actual Paladin08 earned Potions checkpoint transit through L73/L72 and normal Q5 return; not fresh or whole Q5 campaign acceptance.';logical=$true;sourceCommit=$sourceCommit;snapshotHead=$snapshot.head;sourceSnapshot=$SourceSnapshot;sourceSnapshotSha256=Sha $SourceSnapshot;moduleSha256=$moduleHash;declaredEditorBuild='Editor81';executableSha256=Sha $exe;runnerSha256=Sha $PSCommandPath;sourceProfile='Loop13-Shipping-Paladin-20261217-08ShippingRehearsalProfile';sourceFailedReportSha256=Sha $sourceReport;sourceOriginInvocationSha256=Sha $sourceOriginInvocation;sourcePackageCommit=$origin.packageSourceCommit;wallTimeoutMinutes=20;injectedResources=$false})
$null=$run.Handle;$deadline=$started.AddMinutes(20);$timedOut=$false;$forcedStop=$false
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
if((Sha $sourceReport) -cne (Sha "$proof/SourcePaladin08-FailedShippingReport.json")){$unchanged=$false}
if(Test-Path "$profile/Saved/LogicalCampaignViewport.json"){Copy-Item "$profile/Saved/LogicalCampaignViewport.json" "$proof/LogicalCampaignViewport.json"}
SaveExclusive "$proof/ProcessExit.json" ([ordered]@{processId=$pidValue;observedExitCode=$code;originalSavesPreserved=$unchanged;timedOut=$timedOut;forcedStop=$forcedStop;finishedUtc=[DateTime]::UtcNow.ToString('o');progressCapture=[ordered]@{snapshots=$progressRows;partialReads=$partialReads;finalReadSucceeded=$finalProgressRead;continuousCoverageClaimed=$false;qualification='Periodic best-effort native snapshots only; sharing/partial reads are counted and never synthesized.'};semanticAcceptancePending=$true})
if(!$unchanged){throw 'A protected original Paladin08 file changed.'}
if($timedOut){throw 'Transit01 exceeded its twenty-minute wall bound.'}
Write-Output "Earned Transit01 process exit $code; native semantic, ownership and normal Q5 return verification remains required."
exit $code
