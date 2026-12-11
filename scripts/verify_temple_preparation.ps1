param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$Name = 'TemplePreparation-20261210-01',
    [string]$SourceProfile = 'Saved/Loop13-Fresh-20261210-04Profile',
    [long]$ExpectedWallet = 5305
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if ($Name -notmatch '^TemplePreparation-[A-Za-z0-9-]+$') { throw 'Use a unique TemplePreparation- name.' }
$profile = Join-Path $root "Saved/Loop13-${Name}Profile"
$evidence = Join-Path $root "ReviewArtifacts/$Name"
foreach ($path in @($profile, $evidence)) {
    if (Test-Path -LiteralPath $path) { throw 'Temple preparation requires new isolated profile and evidence directories.' }
}
New-Item -ItemType Directory -Path $evidence | Out-Null
$reviewPath = Join-Path $evidence 'Review.json'
$saveDirectory = $null
$review = [ordered]@{
    passed=$false;complete=$false;phase='Setup';error='';profile=$profile
    scope='Actual earned quest 3 Town return through ordinary target 4 preparation, legitimate earlier-quest funding if needed, L51/L52/L41/L44 and original Temple Town reward. Not a fresh campaign, later adventure, or independent reload proof.'
    maximumJourneyLaunches=1;journeyLaunches=0;automaticRetries=0;freshCampaignLaunches=0
    independentReload=$false;startedUtc=[DateTime]::UtcNow.ToString('o')
}
function Write-Review {
    $review | ConvertTo-Json -Depth 9 | Set-Content -LiteralPath $reviewPath -Encoding UTF8
}
function Get-Hashes([string]$Directory) {
    @(Get-ChildItem -LiteralPath $Directory -File | Sort-Object Name | ForEach-Object {
        [pscustomobject]@{name=[string]$_.Name;path=[string]$_.FullName;sha256=[string](Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash}
    })
}
function Assert-SourceFiles {
    foreach ($file in $manifest.sourceFiles) {
        if (!(Test-Path -LiteralPath $file.path -PathType Leaf) -or
            [string](Get-FileHash -LiteralPath $file.path -Algorithm SHA256).Hash -ne $file.sha256) {
            throw "Original earned source changed: $($file.name)."
        }
    }
}
function Assert-FrozenInputs {
    if ([string](Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne $manifest.executableSha256) { throw 'Packaged executable changed.' }
    $current = @(Get-ChildItem -LiteralPath $pakDirectory -File)
    if ($current.Count -ne $manifest.archives.Count) { throw 'Packaged archive filename set changed.' }
    foreach ($file in $current) {
        $match = @($manifest.archives | Where-Object { $_.name -ceq $file.Name })
        if ($match.Count -ne 1 -or [string](Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash -ne $match[0].sha256) {
            throw "Packaged archive changed: $($file.Name)."
        }
    }
    Assert-SourceFiles
}
function Archive-Checkpoints([bool]$RequireFinal) {
    if (!(Test-Path -LiteralPath $saveDirectory -PathType Container)) { return }
    $destination = Join-Path $evidence 'Checkpoints/Final'
    New-Item -ItemType Directory -Path $destination -Force | Out-Null
    $required = @('NativeWadCampaignTown4Review.sav','NativeWadCharacter0.sav','NativeWadCharacterRoster.sav')
    foreach ($saveName in @($required) + @('NativeWadCampaignFailureReview.sav')) {
        $actual = Join-Path $saveDirectory $saveName
        if (Test-Path -LiteralPath $actual -PathType Leaf) { Copy-Item -LiteralPath $actual -Destination (Join-Path $destination $saveName) }
        elseif ($RequireFinal -and $required -contains $saveName) { throw "Missing actual final checkpoint: $saveName" }
    }
    $hashes = @(Get-Hashes $destination)
    foreach ($file in $hashes) {
        $actual = Join-Path $saveDirectory $file.name
        if ([string](Get-FileHash -LiteralPath $actual -Algorithm SHA256).Hash -ne $file.sha256) { throw 'Actual checkpoint changed while archiving Temple proof.' }
    }
    $hashes | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $evidence 'CheckpointHashes.json') -Encoding UTF8
    $review.checkpointArchive=$destination;$review.checkpointFiles=$hashes
}
try {
    $package = (Resolve-Path -LiteralPath $PackageRoot).Path
    $exe = Join-Path $package 'UnrealAA/Binaries/Win64/UnrealAA.exe'
    $pakDirectory = Join-Path $package 'UnrealAA/Content/Paks'
    if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Missing packaged executable: $exe" }
    $sourcePath = if ([IO.Path]::IsPathRooted($SourceProfile)) { $SourceProfile } else { Join-Path $root $SourceProfile }
    $sourceSaves = (Resolve-Path -LiteralPath (Join-Path $sourcePath 'Saved/SaveGames')).Path
    $copiedNames = @('NativeWadCampaignTown3Review.sav','NativeWadCharacter0.sav','NativeWadCharacterRoster.sav')
    $sourceFiles = @($copiedNames | ForEach-Object {
        $actual = Join-Path $sourceSaves $_
        if (!(Test-Path -LiteralPath $actual -PathType Leaf)) { throw "Missing actual earned source save: $_" }
        [pscustomobject]@{name=[string]$_;path=[string]$actual;sha256=[string](Get-FileHash -LiteralPath $actual -Algorithm SHA256).Hash}
    })
    $sourceBytes = [IO.File]::ReadAllBytes((Join-Path $sourceSaves $copiedNames[0]))
    $sourceText = [Text.Encoding]::ASCII.GetString($sourceBytes)
    $inventory = [regex]::Matches($sourceText, 'WadItems=([^?\x00]*)')
    if ($inventory.Count -ne 1) { throw 'Missing unambiguous earned Town inventory.' }
    $owned = @($inventory[0].Groups[1].Value.Split(','))
    $expectedGreater = [Math]::Max(0, 20 - @($owned | Where-Object { $_ -eq '801' }).Count)
    $expectedMana = [Math]::Max(0, 4 - @($owned | Where-Object { $_ -eq '362' }).Count)
    $expectedPaid = 300L * $expectedGreater + 150L * $expectedMana
    $expectedRemaining = $ExpectedWallet - $expectedPaid
    if ($expectedPaid -le 0 -or $expectedRemaining -lt 0) { throw 'This focused fixture requires missing supplies and enough earned cash.' }
    $archives = @(Get-Hashes $pakDirectory)
    if ($archives.Count -eq 0) { throw 'Packaged archive directory is empty.' }
    $tracked = @(& git -c core.safecrlf=false -C $root diff --name-only -- Plugins/AmuletsAndArmorPort/Source)
    if ($LASTEXITCODE -ne 0) { throw 'Could not inspect tracked candidate source.' }
    $untracked = @(& git -C $root ls-files --others --exclude-standard -- Plugins/AmuletsAndArmorPort/Source)
    if ($LASTEXITCODE -ne 0) { throw 'Could not inspect new candidate source.' }
    $dirty = @(@($tracked) + @($untracked) | ForEach-Object { ([string]$_).TrimEnd() } | Where-Object { $_ -match '\.(cpp|h|cs)$' } | Sort-Object -Unique)
    $candidate = @($dirty | ForEach-Object {
        $actual=Join-Path $root $_;$exists=Test-Path -LiteralPath $actual -PathType Leaf
        [pscustomobject]@{path=[string]$_;exists=[bool]$exists;sha256=if($exists){[string](Get-FileHash -LiteralPath $actual -Algorithm SHA256).Hash}else{$null}}
    })
    $commit = ([string](& git -C $root rev-parse HEAD)).Trim()
    if ($LASTEXITCODE -ne 0) { throw 'Could not identify source commit.' }
    $manifest = [ordered]@{
        name=$Name;scope=$review.scope;profile=$profile;sourceProfile=$sourceSaves;sourceFiles=$sourceFiles;sourceProfileCopies=1
        sourceCommit=$commit;sourceDirtyAtLaunch=($candidate.Count -gt 0);candidateSourceFiles=$candidate
        executable=$exe;executableSha256=[string](Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash;archives=$archives
        runnerSha256=[string](Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash
        maximumJourneyLaunches=1;automaticRetries=0;timeoutMinutes=12;startedUtc=[DateTime]::UtcNow.ToString('o')
    }
    $manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $evidence 'Invocation.json') -Encoding UTF8
    $saveDirectory = Join-Path $profile 'Saved/SaveGames'
    New-Item -ItemType Directory -Path $saveDirectory | Out-Null
    foreach ($file in $sourceFiles) {
        $copy = Join-Path $saveDirectory $file.name
        Copy-Item -LiteralPath $file.path -Destination $copy
        if ([string](Get-FileHash -LiteralPath $copy -Algorithm SHA256).Hash -ne $file.sha256) { throw 'Copied earned source differs from its actual checkpoint.' }
    }
    $sourceArchive = Join-Path $evidence 'Checkpoints/Source'
    New-Item -ItemType Directory -Path $sourceArchive | Out-Null
    foreach ($file in $sourceFiles) { Copy-Item -LiteralPath $file.path -Destination (Join-Path $sourceArchive $file.name) }
    $sourceArchiveHashes = @(Get-Hashes $sourceArchive)
    foreach ($file in $sourceArchiveHashes) {
        $expected = @($sourceFiles | Where-Object { $_.name -ceq $file.name })
        if ($expected.Count -ne 1 -or $file.sha256 -ne $expected[0].sha256) { throw 'Archived source checkpoint differs from the actual source.' }
    }
    $sourceArchiveHashes | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $evidence 'SourceCheckpointHashes.json') -Encoding UTF8
    $review.sourceCheckpointArchive=$sourceArchive;$review.sourceCheckpointFiles=$sourceArchiveHashes
    Assert-FrozenInputs
    $review.phase='Temple preparation and Temple journey';Write-Review
    $log = Join-Path $root "Saved/Logs/$Name-Journey.log"
    $output = Join-Path $evidence 'Journey.png'
    $options = @(
        '/Game/Maps/WadTown?WadLoad=NativeWadCampaignTown3Review','-unattended','-nop4','-nosplash','-NoEOS','-nosound','-nullrhi',
        '-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400',
        '-WadReviewLogicalTownViewport','-stdout','-FullStdOutLogOutput',"-UserDir=$($profile.Replace('\','/'))", "-abslog=$($log.Replace('\','/'))",
        '-TestExit=Native WAD port review finished',"-ExecCmds=AA.ExportNativeWadPortReview templepreparedchain $($output.Replace('\','/')) 512"
    )
    $arguments = ($options | ForEach-Object { '"'+$_.Replace('"','\"')+'"' }) -join ' '
    $reviewRuntime = & (Join-Path $PSScriptRoot 'get_native_review_launch.ps1') -Executable $exe -LogPath $log
    $arguments += ' ' + (($reviewRuntime.Arguments | ForEach-Object { '"' + $_.Replace('"','\"') + '"' }) -join ' ')
    $game = Start-Process -FilePath $reviewRuntime.Executable -ArgumentList $arguments -WorkingDirectory (Split-Path -Parent $reviewRuntime.Executable) `
        -WindowStyle Hidden -PassThru -RedirectStandardOutput ($log+'.stdout') -RedirectStandardError ($log+'.stderr')
    $null=$game.Handle;$review.journeyLaunches=1;Write-Review
    [ordered]@{processId=$game.Id;startedUtc=[DateTime]::UtcNow.ToString('o');timeoutMinutes=12;muted=$true;renderer='nullrhi';fixedSimulationHz=60;benchmarkUncapped=$true;arguments=@($options | ForEach-Object {[string]$_})} |
        ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $evidence 'Journey-process.json') -Encoding UTF8
    $deadline=[DateTime]::UtcNow.AddMinutes(12)
    try {
        while (!$game.WaitForExit(1000)) { if ([DateTime]::UtcNow -gt $deadline) { throw 'Temple preparation journey exceeded its twelve-minute bound.' } }
        $exitCode=$game.ExitCode
    } finally { if (!$game.HasExited) { Stop-Process -Id $game.Id -Force } }
    $review.exitCode=$exitCode
    $actualLog=if(Test-Path -LiteralPath $log){$log}else{$log+'.stdout'}
    if (!(Test-Path -LiteralPath $actualLog -PathType Leaf)) { throw 'Temple journey did not create a native log.' }
    $text=[string](Get-Content -LiteralPath $actualLog -Raw)
    Get-Content -LiteralPath $actualLog | Where-Object {$_ -match 'LogTemp:' -and $_.Length -lt 1400} |
        ForEach-Object {[string]$_.TrimEnd()} | Set-Content -LiteralPath (Join-Path $evidence 'Journey-events.log') -Encoding UTF8
    $review.log=$actualLog;$review.logSha256=[string](Get-FileHash -LiteralPath $actualLog -Algorithm SHA256).Hash
    $review.nativeCompletion=[bool]($text -match 'Native WAD port review finished')
    $review.defeatLogCount=[regex]::Matches($text,'WAD player defeated at').Count
    $entries = @()
    foreach ($mapNumber in @(51,52,41,44)) {
        if ($text -match "Verified campaign arrival at L$mapNumber\.") { $entries += $mapNumber }
    }
    $review.observedTempleMaps=$entries
    $review.earnedTempleReward=[bool]($text -match 'Verified campaign quest 4 turn-in: 35 gold, 200000 experience\.')
    if ($exitCode -ne 0 -or $text -match 'LogTemp: Error:|Fatal error|WAD player defeated at' -or
        !$review.nativeCompletion -or $entries.Count -ne 4 -or !$review.earnedTempleReward) {
        throw 'Temple preparation, source map route, and original Town reward did not complete cleanly.'
    }
    if ($text -notmatch 'Prepared Temple journey completed through original Store purchases and all four maps; stopping after Astarte Town return\.') {
        throw 'Missing bounded original controller Temple-stop marker.'
    }
    $resultPath = Join-Path $evidence 'TemplePreparation-journey.json'
    if (!(Test-Path -LiteralPath $resultPath -PathType Leaf)) { throw 'Missing native Temple preparation transaction witness.' }
    $proof = Get-Content -LiteralPath $resultPath -Raw | ConvertFrom-Json
    $review.nativeReport=$resultPath;$review.nativeReportSha256=[string](Get-FileHash -LiteralPath $resultPath -Algorithm SHA256).Hash
    if ($proof.passed -isnot [bool] -or !$proof.passed -or $proof.complete -isnot [bool] -or !$proof.complete) {
        throw 'Native Temple preparation witness did not pass and complete.'
    }
    $ledger=$proof.town_transactions
    if (!$ledger -or $ledger.enabled -ne $true -or $ledger.overflowed -ne $false -or $ledger.schema -ne 1 -or
        $ledger.PSObject.Properties.Name -notcontains 'rows') { throw 'Missing valid actual Town transaction ledger.' }
    $rows=@($ledger.rows)
    if ($ledger.row_count -ne $rows.Count) { throw 'Temple transaction count differs from its actual rows.' }
    $greater=0;$mana=0;$paid=0L;$netWallet=0L;$netBank=0L;$purchases=@()
    for ($ordinal=0;$ordinal -lt $rows.Count;$ordinal++) {
        $row=$rows[$ordinal]
        if ($row.ordinal -ne $ordinal -or $row.accepted -isnot [bool]) { throw 'Invalid Temple transaction ordinal or accepted flag.' }
        if (!$row.accepted) { continue }
        $netWallet += [long]$row.after.wallet - [long]$row.before.wallet
        $netBank += [long]$row.after.bank - [long]$row.before.bank
        if ($row.action -ne 'purchase' -or $row.bank_shop -ne $false) { throw 'Unexpected accepted non-Store transaction in the funded Temple fixture.' }
        if ($row.type -eq 801 -and $row.source_unit_price -eq 300) { $greater++ }
        elseif ($row.type -eq 362 -and $row.source_unit_price -eq 150) { $mana++ }
        else { throw 'Temple purchase differs from the actual source-priced missing basket.' }
        if ([long]$row.after.wallet -ne ([long]$row.before.wallet - [long]$row.source_unit_price) -or
            [long]$row.after.bank -ne [long]$row.before.bank -or
            $row.item_count_after -ne $row.item_count_before+1) { throw 'Temple purchase lacks its exact cash and ownership delta.' }
        $paid += [long]$row.source_unit_price;$purchases += $row
    }
    if ($greater -ne $expectedGreater -or $mana -ne $expectedMana -or $paid -ne $expectedPaid -or $netWallet -ne -$expectedPaid -or $netBank -ne 0 -or
        $ledger.net_wallet_delta -ne $netWallet -or $ledger.net_bank_delta -ne $netBank -or
        $purchases[0].before.wallet -ne $ExpectedWallet -or $purchases[-1].after.wallet -ne $expectedRemaining) {
        throw 'Actual Temple preparation differs from the missing supplies and expected earned purse.'
    }
    $preparationPath=Join-Path $evidence 'Campaign-preparation.json'
    if (!(Test-Path -LiteralPath $preparationPath -PathType Leaf)) { throw 'Missing ordinary preparation decision audit.' }
    $preparation=Get-Content -LiteralPath $preparationPath -Raw | ConvertFrom-Json
    $readyDecisions=@($preparation.decisions | Where-Object {
        $_.target_quest -eq 4 -and $_.preparation.paid_copper -eq $expectedPaid -and $_.preparation.items_bought -eq ($expectedGreater + $expectedMana) -and
        $_.wallet -eq $expectedRemaining -and $_.preparation.decision -eq 'Ready'
    })
    if ($readyDecisions.Count -ne 1) { throw 'Preparation audit does not agree with actual paid Store transactions.' }
    $start=[regex]::Match($text,'Verified campaign arrival at L51\.').Index
    $finish=[regex]::Match($text,'Verified campaign quest 4 turn-in: 35 gold, 200000 experience\.').Index
    if ($finish -le $start) { throw 'Temple reward preceded its actual map entry.' }
    $templeLog=$text.Substring($start,$finish-$start)
    $manaUses=[regex]::Matches($templeLog,'Used WAD item 362\.').Count
    if ($manaUses -lt 1) { throw 'No actual owned mana supply was consumed during the Temple route.' }
    $review.actualStorePurchases=[ordered]@{greaterHealing801=$greater;mana362=$mana;paidCopper=$paid;walletBefore=$ExpectedWallet;walletAfter=$expectedRemaining}
    $review.actualOwnedManaUses=$manaUses
    $review.preparationAudit=$preparationPath;$review.preparationAuditSha256=[string](Get-FileHash -LiteralPath $preparationPath -Algorithm SHA256).Hash
    Assert-FrozenInputs
    Archive-Checkpoints $true
    Assert-FrozenInputs
    $review.passed=$true;$review.complete=$true;$review.phase='Stopped after original Temple Town return'
    $review.sameExecutableAndContent=$true;$review.originalSourceSavesUnchanged=$true
} catch {
    $review.error=[string]$_.Exception.Message;$review.failedPhase=[string]$review.phase
    try {if($saveDirectory){Archive-Checkpoints $false}}catch{$review.archiveError=[string]$_.Exception.Message}
    throw
} finally {
    $review.finishedUtc=[DateTime]::UtcNow.ToString('o');Write-Review
}
Write-Output "Temple preparation and Temple continuation passed; no further journey queued. Evidence: $evidence"
