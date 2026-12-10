param(
    [Parameter(Mandatory)][string]$PackageRoot,
    [string]$Name = 'ElmorePreparation-20261210-01',
    [string]$SourceProfile = 'Saved/Loop13-Fresh-20261210-06Profile'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if ($Name -notmatch '^ElmorePreparation-[A-Za-z0-9-]+$') { throw 'Use a unique ElmorePreparation- name.' }
$profile = Join-Path $root "Saved/Loop13-${Name}Profile"
$evidence = Join-Path $root "ReviewArtifacts/$Name"
foreach ($path in @($profile, $evidence)) {
    if (Test-Path -LiteralPath $path) { throw 'Elmore preparation requires new isolated profile and evidence directories.' }
}
New-Item -ItemType Directory -Path $evidence | Out-Null
$reviewPath = Join-Path $evidence 'Review.json'
$saveDirectory = $null
$review = [ordered]@{
    passed=$false;complete=$false;phase='Setup';error='';profile=$profile
    scope='Actual earned Andrew Town return through ordinary target 2 preparation, L64/L65/L34/L151/L152/L153, original Orb and Elmore Town reward. Not a fresh campaign, quest 3 journey, full campaign, or independent reload proof.'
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
# Read the actual saved player payload without loading or editing the save.
# Unsupported/malformed encodings fail before any native process is launched.
function Read-SourceInteger([byte[]]$Bytes,[string]$Field,[string]$PropertyType,[int]$Size) {
    $raw=[Text.Encoding]::ASCII.GetString($Bytes)
    $tag=[Text.Encoding]::ASCII.GetString([BitConverter]::GetBytes([int]($PropertyType.Length+1)))+$PropertyType+[char]0+
        [Text.Encoding]::ASCII.GetString([byte[]]@(0,0,0,0,$Size,0,0,0,0))
    $needle=$Field+[char]0+$tag
    $index=$raw.IndexOf($needle,[StringComparison]::Ordinal)
    if($index -lt 0){return 0L}
    if($index -lt 4 -or [BitConverter]::ToInt32($Bytes,$index-4) -ne $Field.Length+1 -or
        $raw.IndexOf($needle,$index+1,[StringComparison]::Ordinal) -ge 0){throw "Ambiguous native source property: $Field"}
    $offset=$index+$needle.Length
    if($Bytes.Length-$offset -lt $Size){throw "Truncated native source property: $Field"}
    if($Size -eq 4){return [long][BitConverter]::ToInt32($Bytes,$offset)}
    return [BitConverter]::ToInt64($Bytes,$offset)
}
function Read-SourcePreparation([string]$Path) {
    $bytes=[IO.File]::ReadAllBytes($Path);$raw=[Text.Encoding]::ASCII.GetString($bytes)
    $objects=[regex]::Matches($raw,'WadObjectData=([^?\x00]*)')
    $legacy=[regex]::Matches($raw,'WadItems=([^?\x00]*)')
    if($objects.Count -ne 1 -or $legacy.Count -ne 1){throw 'Source lacks one unambiguous actual player inventory payload.'}
    $payload=[regex]::Match($objects[0].Groups[1].Value,'^1;(?<count>[0-9]+);(?<records>.*)$')
    if(!$payload.Success){throw 'Unsupported actual carried-object payload version.'}
    $records=@();if($payload.Groups['records'].Value.Length){$records=@($payload.Groups['records'].Value.Split(','))}
    if($records.Count -ne [int]$payload.Groups['count'].Value){throw 'Actual carried-object count is inconsistent.'}
    $types=@();$objectRecords=@()
    foreach($record in $records){
        $item=[regex]::Match($record,'^(?<type>[0-9]+):[01]:(?<aux>[0-9]+)$')
        if(!$item.Success -or [long]$item.Groups['type'].Value -lt 1 -or [long]$item.Groups['type'].Value -gt 65535 -or
            [long]$item.Groups['aux'].Value -gt 65535){throw 'Malformed actual carried-object metadata.'}
        $types+=[int]$item.Groups['type'].Value
        $objectRecords += [pscustomobject]@{type=[int]$item.Groups['type'].Value;recorded=($record.Split(':')[1] -eq '1');accessory=[int]$item.Groups['aux'].Value}
    }
    if(($types -join ',') -cne $legacy[0].Groups[1].Value){throw 'Actual saved inventory and per-object metadata disagree.'}
    $gold=Read-SourceInteger $bytes 'Gold' 'IntProperty' 4
    $remainder=Read-SourceInteger $bytes 'CopperRemainder' 'IntProperty' 4
    $bank=Read-SourceInteger $bytes 'BankCopper' 'Int64Property' 8
    if($gold -lt 0 -or $remainder -lt 0 -or $remainder -gt 99 -or $bank -lt 0){throw 'Invalid actual source purse or bank.'}
    $greater=@($types | Where-Object {$_ -eq 801}).Count;$mana=@($types | Where-Object {$_ -eq 362}).Count
    $electric=@($types | Where-Object {$_ -eq 370}).Count;$armor=@($types | Where-Object {$_ -eq 358}).Count
    $missingGreater=[Math]::Max(0,12-$greater);$missingMana=[Math]::Max(0,7-$mana);$missingElectric=[Math]::Max(0,1-$electric);$missingArmor=[Math]::Max(0,4-$armor)
    $identity=@{}
    foreach($key in @('WadClass','WadNameHex','WadCharacterSlot','WadXP')) {
        $matches=[regex]::Matches($raw,([regex]::Escape($key)+'=([^?\x00]*)'))
        if($matches.Count -ne 1){throw "Missing or ambiguous saved character identity: $key"}
        $identity[$key]=$matches[0].Groups[1].Value
    }
    if($identity.WadClass -notmatch '^[0-9]+$' -or $identity.WadCharacterSlot -notmatch '^[0-9]+$' -or
        $identity.WadNameHex -notmatch '^(?:[0-9A-Fa-f]{2})+$' -or $identity.WadXP -notmatch '^[0-9]+$') {throw 'Malformed saved character identity.'}
    [pscustomobject]@{types=$types;objects=$objectRecords;characterClass=[int]$identity.WadClass;characterSlot=[int]$identity.WadCharacterSlot;nameHex=$identity.WadNameHex;experience=[long]$identity.WadXP;
        ownedGreater801=$greater;ownedMana362=$mana;ownedElectric370=$electric;ownedArmor358=$armor;
        missingGreater801=$missingGreater;missingMana362=$missingMana;missingElectric370=$missingElectric;missingArmor358=$missingArmor;
        expectedPaidCopper=([long]$missingGreater*300+[long]$missingMana*150+[long]$missingElectric*450+[long]$missingArmor*300);walletCopper=($gold*100+$remainder);bankCopper=$bank}
}
function Get-ObjectWitness($Objects) {
    $records=@(foreach($item in @($Objects)) {
        if($item.recorded -isnot [bool] -or [long]$item.type -lt 1 -or [long]$item.type -gt 65535 -or
            [long]$item.accessory -lt 0 -or [long]$item.accessory -gt 65535){throw 'Malformed ledger object metadata.'}
        '{0}:{1}:{2}' -f [int]$item.type,[int][bool]$item.recorded,[int]$item.accessory
    })
    $records -join ','
}
function Assert-CharacterIdentity($Actual,$Expected) {
    if($Actual.characterClass -ne $Expected.characterClass -or $Actual.characterSlot -ne $Expected.characterSlot -or
        $Actual.nameHex -cne $Expected.nameHex){throw 'Earned character identity changed during preparation or replay.'}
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
    foreach($file in $manifest.candidateSourceFiles) {
        $actual=Join-Path $root $file.path
        if((Test-Path -LiteralPath $actual -PathType Leaf) -ne $file.exists -or
            ($file.exists -and [string](Get-FileHash -LiteralPath $actual -Algorithm SHA256).Hash -ne $file.sha256)) {
            throw "Candidate source changed during the journey: $($file.path)."
        }
    }
    Assert-SourceFiles
}
function Archive-Checkpoints([bool]$RequireFinal) {
    if (!(Test-Path -LiteralPath $saveDirectory -PathType Container)) { return }
    $destination = Join-Path $evidence 'Checkpoints/Final'
    New-Item -ItemType Directory -Path $destination -Force | Out-Null
    $required = @('NativeWadCampaignTown2Review.sav','NativeWadCharacter0.sav','NativeWadCharacterRoster.sav')+
        @(64,65,34,151,152,153 | ForEach-Object {"NativeWadCampaignL${_}Review.sav"})
    $optional=@('NativeWadCampaignFailureReview.sav','NativeWadCampaignTown1Review.sav')
    foreach ($saveName in @($required) + $optional) {
        $actual = Join-Path $saveDirectory $saveName
        if (Test-Path -LiteralPath $actual -PathType Leaf) { Copy-Item -LiteralPath $actual -Destination (Join-Path $destination $saveName) }
        elseif ($RequireFinal -and $required -contains $saveName) { throw "Missing actual final checkpoint: $saveName" }
    }
    $hashes = @(Get-Hashes $destination)
    foreach ($file in $hashes) {
        $actual = Join-Path $saveDirectory $file.name
        if ([string](Get-FileHash -LiteralPath $actual -Algorithm SHA256).Hash -ne $file.sha256) { throw 'Actual checkpoint changed while archiving Elmore proof.' }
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
    $copiedNames = @('NativeWadCampaignTown1Review.sav','NativeWadCharacter0.sav','NativeWadCharacterRoster.sav')
    $sourceFiles = @($copiedNames | ForEach-Object {
        $actual = Join-Path $sourceSaves $_
        if (!(Test-Path -LiteralPath $actual -PathType Leaf)) { throw "Missing actual earned source save: $_" }
        [pscustomobject]@{name=[string]$_;path=[string]$actual;sha256=[string](Get-FileHash -LiteralPath $actual -Algorithm SHA256).Hash}
    })
    $baseline=Read-SourcePreparation (Join-Path $sourceSaves 'NativeWadCampaignTown1Review.sav')
    if($baseline.characterClass -ne 4 -or $baseline.characterSlot -ne 0){throw 'This earned Elmore controller requires its actual named slot 0 Priest.'}
    $review.actualSourcePreparation=$baseline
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
        name=$Name;scope=$review.scope;profile=$profile;sourceProfile=$sourceSaves;sourceFiles=$sourceFiles;sourceProfileCopies=1;actualSourcePreparation=$baseline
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
    $review.phase='Elmore preparation and Elmore journey';Write-Review
    $log = Join-Path $root "Saved/Logs/$Name-Journey.log"
    $output = Join-Path $evidence 'Journey.png'
    $options = @(
        '/Game/Maps/WadTown?WadLoad=NativeWadCampaignTown1Review','-unattended','-nop4','-nosplash','-NoEOS','-nosound','-nullrhi',
        '-FixedSeed','-benchmark','-UseFixedTimeStep','-FPS=60','-ResX=640','-ResY=400',
        '-WadReviewLogicalTownViewport','-stdout','-FullStdOutLogOutput',"-UserDir=$($profile.Replace('\','/'))", "-abslog=$($log.Replace('\','/'))",
        '-TestExit=Native WAD port review finished',"-ExecCmds=AA.ExportNativeWadPortReview elmorepreparedchain $($output.Replace('\','/')) 512"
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
        while (!$game.WaitForExit(1000)) { if ([DateTime]::UtcNow -gt $deadline) { throw 'Elmore preparation journey exceeded its twelve-minute bound.' } }
        $exitCode=$game.ExitCode
    } finally { if (!$game.HasExited) { Stop-Process -Id $game.Id -Force } }
    $review.exitCode=$exitCode
    $actualLog=if(Test-Path -LiteralPath $log){$log}else{$log+'.stdout'}
    if (!(Test-Path -LiteralPath $actualLog -PathType Leaf)) { throw 'Elmore journey did not create a native log.' }
    $text=[string](Get-Content -LiteralPath $actualLog -Raw)
    Get-Content -LiteralPath $actualLog | Where-Object {$_ -match 'LogTemp:' -and $_.Length -lt 1400} |
        ForEach-Object {[string]$_.TrimEnd()} | Set-Content -LiteralPath (Join-Path $evidence 'Journey-events.log') -Encoding UTF8
    $review.log=$actualLog;$review.logSha256=[string](Get-FileHash -LiteralPath $actualLog -Algorithm SHA256).Hash
    $review.nativeCompletion=[bool]($text -match 'Native WAD port review finished')
    $review.defeatLogCount=[regex]::Matches($text,'WAD player defeated at').Count
    $entries = @()
    foreach ($mapNumber in @(64,65,34,151,152,153)) {
        if ($text -match "Verified campaign arrival at L$mapNumber\.") { $entries += $mapNumber }
    }
    $review.observedElmoreMaps=$entries
    $review.concaveApproachVerified=[bool]($text -match 'Verified L34 concave corridor approach')
    $review.originalOrbVerified=[bool]($text -match 'Verified the original Orb of Defense\.')
    $review.actualOrb954Collected=[bool]($text -match 'Collected WAD item type 954\. Count [1-9][0-9]*\.')
    $review.earnedElmoreReward=[bool]($text -match 'Verified campaign quest 2 turn-in: 0 gold, 150000 experience\.')
    if ($exitCode -ne 0 -or $text -match 'LogTemp: Error:|Fatal error|WAD player defeated at' -or
        !$review.nativeCompletion -or $entries.Count -ne 6 -or !$review.earnedElmoreReward -or
        !$review.concaveApproachVerified -or !$review.originalOrbVerified -or !$review.actualOrb954Collected) {
        throw 'Elmore preparation, source map route, and original Town reward did not complete cleanly.'
    }
    if ($text -notmatch 'Prepared Elmore journey completed through original Store purchases and all six maps; stopping after Elmore Town return\.') {
        throw 'Missing bounded original controller Elmore-stop marker.'
    }
    $resultPath = Join-Path $evidence 'ElmorePreparation-journey.json'
    if (!(Test-Path -LiteralPath $resultPath -PathType Leaf)) { throw 'Missing native Elmore preparation transaction witness.' }
    $proof = Get-Content -LiteralPath $resultPath -Raw | ConvertFrom-Json
    $review.nativeReport=$resultPath;$review.nativeReportSha256=[string](Get-FileHash -LiteralPath $resultPath -Algorithm SHA256).Hash
    if ($proof.passed -isnot [bool] -or !$proof.passed -or $proof.complete -isnot [bool] -or !$proof.complete) {
        throw 'Native Elmore preparation witness did not pass and complete.'
    }
    $ledger=$proof.town_transactions
    if (!$ledger -or $ledger.enabled -ne $true -or $ledger.overflowed -ne $false -or $ledger.schema -ne 1 -or
        $ledger.PSObject.Properties.Name -notcontains 'rows') { throw 'Missing valid actual Town transaction ledger.' }
    $rows=@($ledger.rows)
    if ($ledger.row_count -ne $rows.Count) { throw 'Elmore transaction count differs from its actual rows.' }
    $preparationPath=Join-Path $evidence 'Campaign-preparation.json'
    if (!(Test-Path -LiteralPath $preparationPath -PathType Leaf)) { throw 'Missing ordinary preparation decision audit.' }
    $preparation=Get-Content -LiteralPath $preparationPath -Raw | ConvertFrom-Json
    $targetDecisions=@($preparation.decisions | Where-Object {$_.target_quest -eq 2})
    $readyDecisions=@($targetDecisions | Where-Object {$_.preparation.decision -eq 'Ready'})
    if($readyDecisions.Count -ne 1 -or $targetDecisions[-1].preparation.decision -ne 'Ready') {
        throw 'The target 2 audit must end with exactly one successful Ready decision.'
    }
    $ready=$readyDecisions[0];$completedReplays=[int]$ready.completed_replays
    if($completedReplays -lt 0 -or $completedReplays -gt 3){throw 'Andrew preparation replay count exceeds the native three-replay policy.'}
    $requests=@($targetDecisions | Where-Object {$_.preparation.decision -eq 'ReplayEarlierQuest'})
    if($requests.Count -ne $completedReplays -or $targetDecisions.Count -ne $completedReplays+1) {
        throw 'Every requested earlier quest must have one completed replay before target 2 becomes Ready.'
    }
    $initialDeficit=[Math]::Max(0L,[long]$baseline.expectedPaidCopper-[long]$baseline.walletCopper-[long]$baseline.bankCopper)
    $previousDeficit=$initialDeficit
    for($index=0;$index -lt $requests.Count;$index++) {
        $request=$requests[$index]
        if($request.completed_replays -ne $index -or $request.preparation.completed_replays -ne $index -or
            $request.deficit_copper -le 0 -or $request.deficit_copper -ne $request.preparation.deficit_copper -or
            ($index -eq 0 -and $request.deficit_copper -ne $initialDeficit) -or
            ($index -gt 0 -and $request.deficit_copper -ge $previousDeficit)) {
            throw 'Actual replay reassessment did not start from the earned deficit or improve it after successful work.'
        }
        $previousDeficit=[long]$request.deficit_copper
    }
    if(($completedReplays -eq 0 -and $initialDeficit -gt 0) -or $ready.deficit_copper -ne 0 -or
        $ready.preparation.deficit_copper -ne 0 -or $ready.preparation.completed_replays -ne $completedReplays -or
        @($ready.preparation.missing_items).Count -ne 0) {throw 'Ready is inconsistent with actual remaining supply requirements.'}
    $replayLogs=@([regex]::Matches($text,'Automatic preparation: quest 2 needs ([0-9]+) more copper; replaying Andrew, attempt ([0-9]+) of 3\.'))
    if($replayLogs.Count -ne $completedReplays){throw 'Actual Andrew replay launches differ from the preparation decisions.'}
    for($index=0;$index -lt $replayLogs.Count;$index++) {
        if([long]$replayLogs[$index].Groups[1].Value -ne $requests[$index].deficit_copper -or
            [int]$replayLogs[$index].Groups[2].Value -ne $index+1){throw 'Replay launch ordinal or actual deficit differs from its decision.'}
    }
    $mapOrder=@([regex]::Matches($text,'Verified campaign arrival at L([0-9]+)\.') | ForEach-Object {[int]$_.Groups[1].Value})
    $expectedMaps=@();for($index=0;$index -lt $completedReplays;$index++){$expectedMaps+=@(25,20,60)}
    $expectedMaps+=@(64,65,34,151,152,153)
    if(($mapOrder -join ',') -cne ($expectedMaps -join ',')){throw 'Actual ordered Andrew and Elmore map arrivals do not match the completed replay count.'}
    $returnLogs=@([regex]::Matches($text,'Verified campaign quest 1 turn-in: 20 gold, 0 experience\.'))
    $allReturns=@([regex]::Matches($text,'Verified campaign quest [0-9]+ turn-in:'))
    if($returnLogs.Count -ne $completedReplays -or $allReturns.Count -ne $completedReplays+1) {
        throw 'Every actual Andrew replay must earn exactly its source 20 gold and zero quest XP before Elmore.'
    }
    $elmoreEntry=[regex]::Match($text,'Verified campaign arrival at L64\.').Index
    if(@($returnLogs | Where-Object {$_.Index -ge $elmoreEntry}).Count -ne 0){throw 'Andrew reward was recorded after Elmore started.'}

    $greater=0;$mana=0;$electric=0;$armor=0;$basic=0;$paid=0L;$netWallet=0L;$netBank=0L;$purchases=@()
    for($ordinal=0;$ordinal -lt $rows.Count;$ordinal++) {
        $row=$rows[$ordinal];$before=$row.before;$after=$row.after
        if($row.ordinal -ne $ordinal -or $row.accepted -isnot [bool]) {throw 'Invalid Elmore transaction ordinal or accepted flag.'}
        $beforeWitness=Get-ObjectWitness $before.objects;$afterWitness=Get-ObjectWitness $after.objects
        if(!$row.accepted) {
            if($beforeWitness -cne $afterWitness -or ($before | ConvertTo-Json -Depth 8 -Compress) -cne ($after | ConvertTo-Json -Depth 8 -Compress)) {
                throw 'A refused preparation transaction mutated the actual owner state.'
            }
            continue
        }
        $netWallet += [long]$after.wallet-[long]$before.wallet;$netBank += [long]$after.bank-[long]$before.bank
        if($row.action -ne 'purchase' -or $row.bank_shop -ne $false){throw 'Unexpected accepted transaction outside the source-priced Store preparation.'}
        if($row.type -eq 801 -and $row.source_unit_price -eq 300){$greater++}
        elseif($row.type -eq 362 -and $row.source_unit_price -eq 150){$mana++}
        elseif($row.type -eq 370 -and $row.source_unit_price -eq 450){$electric++}
        elseif($row.type -eq 358 -and $row.source_unit_price -eq 300){$armor++}
        elseif($row.type -eq 800 -and $row.source_unit_price -eq 150 -and $completedReplays -gt 0){$basic++}
        else{throw 'Accepted purchase differs from the exact source-priced Elmore or Andrew preparation stock.'}
        $old=@($before.objects);$new=@($after.objects)
        if($new.Count -ne $old.Count+1 -or
            (Get-ObjectWitness @($new | Select-Object -First $old.Count)) -cne $beforeWitness -or
            [int]$new[-1].type -ne [int]$row.type -or $new[-1].recorded -ne $false -or [int]$new[-1].accessory -ne 0 -or
            $before.metadata_valid -ne $true -or $after.metadata_valid -ne $true -or $after.hand -ne $old.Count -or
            [long]$after.wallet -ne ([long]$before.wallet-[long]$row.source_unit_price) -or
            [long]$after.bank -ne [long]$before.bank -or $after.tier -ne $before.tier -or $after.ready -ne $before.ready -or
            (@($after.worn) -join ',') -cne (@($before.worn) -join ',') -or
            (@($after.jewelry) -join ',') -cne (@($before.jewelry) -join ',')) {
            throw 'Store purchase did not preserve every old object/aux record and equipment owner with exactly one new held item and its paid cash delta.'
        }
        $actualBefore=@($old | Where-Object {$_.type -eq $row.type}).Count
        $actualAfter=@($new | Where-Object {$_.type -eq $row.type}).Count
        if($row.item_count_before -ne $actualBefore -or $row.item_count_after -ne $actualAfter -or $actualAfter -ne $actualBefore+1) {
            throw 'Purchase-reported counts disagree with the actual full-type object records.'
        }
        $expectedKnown=@(@($before.identified)+@([int]$row.type) | Sort-Object -Unique)
        if((@($after.identified | Sort-Object -Unique) -join ',') -cne ($expectedKnown -join ',') -or
            $before.identification_recorded -ne $true -or $after.identification_recorded -ne $true) {
            throw 'A purchase changed type knowledge beyond learning its actual bought type.'
        }
        $paid += [long]$row.source_unit_price;$purchases+=$row
    }
    if($ledger.net_wallet_delta -ne $netWallet -or $ledger.net_bank_delta -ne $netBank -or $netWallet -ne -$paid -or $netBank -ne 0) {
        throw 'Recorded Town transaction totals do not equal the actual accepted cash deltas.'
    }
    $entryPath=Join-Path $saveDirectory 'NativeWadCampaignL64Review.sav'
    $entry=Read-SourcePreparation $entryPath
    Assert-CharacterIdentity $entry $baseline
    if($entry.ownedGreater801 -lt 12 -or $entry.ownedMana362 -lt 7 -or $entry.ownedElectric370 -lt 1 -or $entry.ownedArmor358 -lt 4) {
        throw 'The actual saved L64 arrival lacks the source minimum of twelve Greater, seven mana, one electric and four armor scrolls.'
    }
    $returnPath=Join-Path $saveDirectory 'NativeWadCampaignTown1Review.sav'
    $latestReturn=Read-SourcePreparation $returnPath
    Assert-CharacterIdentity $latestReturn $baseline
    if($completedReplays -eq 0 -and (Get-ObjectWitness $latestReturn.objects) -cne (Get-ObjectWitness $baseline.objects)) {
        throw 'The un-replayed source Town1 inventory changed before preparation.'
    }
    if($latestReturn.bankCopper -ne $baseline.bankCopper -or $entry.bankCopper -ne $baseline.bankCopper -or
        $entry.experience -ne $latestReturn.experience -or
        $entry.walletCopper -ne ([long]$baseline.walletCopper+2000L*$completedReplays-$paid)) {
        throw 'Prepared L64 purse, bank or XP cannot be reconciled with the earned source, exact Andrew rewards and real purchases.'
    }
    # Replays may consume real supplies. Reassess from the genuine latest
    # returned Town1 save, then require its exact append-only Store suffix.
    $postReturn=@();$returnWitness=Get-ObjectWitness $latestReturn.objects
    $needsAfterReturn=$latestReturn.expectedPaidCopper
    if($needsAfterReturn -gt 0) {
        $suffixStarts=@(for($index=0;$index -lt $purchases.Count;$index++) {
            if((Get-ObjectWitness $purchases[$index].before.objects) -ceq $returnWitness -and
                $purchases[$index].before.wallet -eq $latestReturn.walletCopper -and
                $purchases[$index].before.bank -eq $latestReturn.bankCopper){$index}
        })
        if($suffixStarts.Count -ne 1){throw 'Could not identify the unique actual purchase suffix after the latest earned Andrew return.'}
        $postReturn=@($purchases | Select-Object -Skip $suffixStarts[0])
    }
    $postPaid=0L;$expectedObjects=@($latestReturn.objects);$postCounts=@{801=0;362=0;370=0;358=0}
    foreach($row in $postReturn) {
        if(!$postCounts.ContainsKey([int]$row.type)){throw 'Basic healing purchase appeared in Elmore preparation rather than an earlier Andrew preparation.'}
        if((Get-ObjectWitness $row.before.objects) -cne (Get-ObjectWitness $expectedObjects) -or
            $row.before.wallet -ne $latestReturn.walletCopper-$postPaid){throw 'Post-replay Store ownership/cash is discontinuous.'}
        $expectedObjects=@($row.after.objects);$postPaid+=[long]$row.source_unit_price;$postCounts[[int]$row.type]++
    }
    if($postCounts[801] -ne $latestReturn.missingGreater801 -or $postCounts[362] -ne $latestReturn.missingMana362 -or
        $postCounts[370] -ne $latestReturn.missingElectric370 -or $postCounts[358] -ne $latestReturn.missingArmor358 -or
        $postPaid -ne $needsAfterReturn -or (Get-ObjectWitness $entry.objects) -cne (Get-ObjectWitness $expectedObjects) -or
        $entry.walletCopper -ne $latestReturn.walletCopper-$postPaid -or
        $ready.wallet -ne $entry.walletCopper -or $ready.bank -ne $entry.bankCopper -or
        $ready.preparation.paid_copper -ne $postPaid -or $ready.preparation.items_bought -ne $postReturn.Count) {
        throw 'Final preparation does not exactly match the latest earned return, its reassessed missing basket and actual L64 inventory.'
    }
    $final=Read-SourcePreparation (Join-Path $saveDirectory 'NativeWadCampaignTown2Review.sav')
    Assert-CharacterIdentity $final $baseline
    if(@($final.types | Where-Object {$_ -eq 954}).Count -ne 0){throw 'The actual final Town2 save retained its consumed quest objective.'}
    if([string](Get-FileHash -LiteralPath (Join-Path $saveDirectory 'NativeWadCharacter0.sav')).Hash -ne
        [string](Get-FileHash -LiteralPath (Join-Path $saveDirectory 'NativeWadCampaignTown2Review.sav')).Hash) {
        throw 'The actual final canonical checkpoint differs from the verified Town2 return.'
    }
    $review.actualReplayFunding=[ordered]@{completedReplays=$completedReplays;maximumReplays=3;initialDeficitCopper=$initialDeficit;
        actualMapOrder=$mapOrder;exactAndrewGoldRewards=(20*$completedReplays);latestReturn=$latestReturn;latestReturnSha256=[string](Get-FileHash -LiteralPath $returnPath).Hash;
        finalOwnedMinima=$entry;entrySha256=[string](Get-FileHash -LiteralPath $entryPath).Hash;postReturnPaidCopper=$postPaid;postReturnPurchases=$postReturn.Count}
    $start=[regex]::Match($text,'Verified campaign arrival at L64\.').Index
    $finish=[regex]::Match($text,'Verified campaign quest 2 turn-in: 0 gold, 150000 experience\.').Index
    if ($finish -le $start) { throw 'Elmore reward preceded its actual map entry.' }
    $elmoreLog=$text.Substring($start,$finish-$start)
    $manaUses=[regex]::Matches($elmoreLog,'Used WAD item 362\.').Count
    # Preparation proves real purchase/ownership. A successful route may retain
    # its reserves; record actual use without requiring unnecessary consumption.
    $review.actualStorePurchases=[ordered]@{greaterHealing801=$greater;mana362=$mana;electricAttack370=$electric;armor358=$armor;andrewBasicHealing800=$basic;paidCopper=$paid;walletBefore=$baseline.walletCopper;replayRewardCopper=(2000L*$completedReplays);walletAtElmoreEntry=$entry.walletCopper}
    $review.actualOwnedManaUses=$manaUses
    $review.preparationAudit=$preparationPath;$review.preparationAuditSha256=[string](Get-FileHash -LiteralPath $preparationPath -Algorithm SHA256).Hash
    Assert-FrozenInputs
    Archive-Checkpoints $true
    Assert-FrozenInputs
    $review.passed=$true;$review.complete=$true;$review.phase='Stopped after original Elmore Town return'
    $review.sameExecutableAndContent=$true;$review.originalSourceSavesUnchanged=$true
} catch {
    $review.error=[string]$_.Exception.Message;$review.failedPhase=[string]$review.phase
    try {if($saveDirectory){Archive-Checkpoints $false}}catch{$review.archiveError=[string]$_.Exception.Message}
    throw
} finally {
    $review.finishedUtc=[DateTime]::UtcNow.ToString('o');Write-Review
}
Write-Output "Elmore preparation and Elmore continuation passed; no further journey queued. Evidence: $evidence"
