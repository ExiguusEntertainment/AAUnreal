param(
    [Parameter(Mandatory)][ValidateNotNullOrEmpty()][string]$PackageRoot,
    [ValidateSet('Development','Shipping')][string]$Configuration='Development'
)
$ErrorActionPreference = 'Stop'
$callerNativeExitCode = $global:LASTEXITCODE
$projectRoot = [IO.Path]::GetFullPath((Split-Path -Parent $PSScriptRoot))
$evidenceParent = [IO.Path]::GetFullPath((Join-Path $projectRoot 'Saved/ReviewRuntime'))
$localAppData = [Environment]::GetFolderPath('LocalApplicationData')
if ([string]::IsNullOrWhiteSpace($localAppData)) { throw 'Windows LocalApplicationData is unavailable.' }
$localAppData = [IO.Path]::GetFullPath((Resolve-Path -LiteralPath $localAppData).ProviderPath)
$runtimeParent = [IO.Path]::GetFullPath((Join-Path $localAppData 'AAUnreal/ReviewRuntime'))
$runtimeRoot = [IO.Path]::GetFullPath((Join-Path $runtimeParent 'Windows'))
$expectedParent = [IO.Path]::GetFullPath((Join-Path $localAppData 'AAUnreal/ReviewRuntime'))
if (![string]::Equals($runtimeParent,$expectedParent,[StringComparison]::OrdinalIgnoreCase) -or
    !$runtimeParent.StartsWith($localAppData+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase) -or
    !$runtimeRoot.StartsWith($expectedParent+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)) {
    throw 'Stable runtime target escaped resolved LocalApplicationData/AAUnreal/ReviewRuntime.'
}
$sourceRoot = [IO.Path]::GetFullPath((Resolve-Path -LiteralPath $PackageRoot).ProviderPath).TrimEnd('\','/')
$runtimeRoot = $runtimeRoot.TrimEnd('\','/')
if ([string]::Equals($sourceRoot,$runtimeRoot,[StringComparison]::OrdinalIgnoreCase) -or
    $sourceRoot.StartsWith($runtimeParent+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase) -or
    $runtimeRoot.StartsWith($sourceRoot+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)) {
    throw 'Source package and stable runtime must be separate, nonoverlapping directories.'
}
$nativeRelative = 'UnrealAA/Binaries/Win64/UnrealAA.exe'
$sourceExe = Join-Path $sourceRoot $nativeRelative
if ($Configuration -eq 'Shipping') { $sourceExe = Join-Path $sourceRoot 'UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe' }
$runtimeExe = Join-Path $runtimeRoot $nativeRelative
$sourcePaks = Join-Path $sourceRoot 'UnrealAA/Content/Paks'
$runtimePaks = Join-Path $runtimeRoot 'UnrealAA/Content/Paks'
if (!(Test-Path -LiteralPath $sourceExe -PathType Leaf) -or !(Test-Path -LiteralPath $sourcePaks -PathType Container)) {
    throw "Source must contain the native $Configuration executable and UnrealAA/Content/Paks."
}
foreach ($process in @(Get-Process)) {
    $processPath = $null
    try { $processPath = $process.Path } catch { continue }
    if ($processPath -and [string]::Equals([IO.Path]::GetFullPath($processPath),$runtimeExe,[StringComparison]::OrdinalIgnoreCase)) {
        throw "The stable review executable is running (PID $($process.Id)); close it before staging. No process was stopped."
    }
}
function Get-ArchiveHashes([string]$Directory) {
    @(Get-ChildItem -LiteralPath $Directory -File | Sort-Object Name | ForEach-Object {
        [pscustomobject]@{Name=[string]$_.Name;Path=[string]$_.FullName;Bytes=[long]$_.Length;Sha256=[string](Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash}
    })
}
$sourceExeHash = [string](Get-FileHash -LiteralPath $sourceExe -Algorithm SHA256).Hash
$archives = @(Get-ArchiveHashes $sourcePaks)
if ($archives.Count -eq 0) { throw 'Source package has no content archives.' }
# /E deliberately does not delete anything. Refuse stale content rather than
# silently retaining archives from an earlier package or using /MIR cleanup.
if (Test-Path -LiteralPath $runtimePaks -PathType Container) {
    foreach ($existing in @(Get-ChildItem -LiteralPath $runtimePaks -File)) {
        if (@($archives | Where-Object {$_.Name -ceq $existing.Name}).Count -ne 1) {
            throw "Stable runtime contains stale archive '$($existing.Name)'. Remove that exact obsolete archive manually before staging; no files were deleted."
        }
    }
}
New-Item -ItemType Directory -Path $runtimeParent -Force | Out-Null
New-Item -ItemType Directory -Path $runtimeRoot -Force | Out-Null
New-Item -ItemType Directory -Path $evidenceParent -Force | Out-Null
$copyLog = Join-Path $evidenceParent 'Staging-copy.log'
& robocopy $sourceRoot $runtimeRoot /E /COPY:DAT /R:1 /W:1 /NFL /NDL /NP /NJH /NJS *> $copyLog
$copyCode = $LASTEXITCODE
if ($copyCode -ge 8) { throw "Stable runtime copy failed with robocopy exit code $copyCode. See $copyLog. No game was launched." }
# Compare bytes rather than timestamps. Reusing identical bytes avoids a
# needless write while Windows is releasing a just-exited image section.
# Changed generations are still real copies, never hardlinks.
function Copy-VerifiedGeneration([string]$Source,[string]$Target,[string]$ExpectedHash) {
    for ($attempt=0; $attempt -lt 8; ++$attempt) {
        try {
            if (!(Test-Path -LiteralPath $Target -PathType Leaf) -or
                [string](Get-FileHash -LiteralPath $Target -Algorithm SHA256).Hash -ne $ExpectedHash) {
                Copy-Item -LiteralPath $Source -Destination $Target -Force
            }
            if ([string](Get-FileHash -LiteralPath $Target -Algorithm SHA256).Hash -ne $ExpectedHash) {
                throw [IO.IOException]::new('Staged generation differs from its source hash.')
            }
            return
        } catch [IO.IOException] {
            if ($attempt -eq 7) { throw }
            Start-Sleep -Milliseconds 250
        }
    }
}
Copy-VerifiedGeneration $sourceExe $runtimeExe $sourceExeHash
$bootstrap = Join-Path $sourceRoot 'UnrealAA.exe'
$bootstrapWitness = $null
if (Test-Path -LiteralPath $bootstrap -PathType Leaf) {
    $bootstrapHash = [string](Get-FileHash -LiteralPath $bootstrap -Algorithm SHA256).Hash
    $runtimeBootstrap = Join-Path $runtimeRoot 'UnrealAA.exe'
    Copy-VerifiedGeneration $bootstrap $runtimeBootstrap $bootstrapHash
    if ([string](Get-FileHash -LiteralPath $runtimeBootstrap -Algorithm SHA256).Hash -ne $bootstrapHash -or
        [string](Get-FileHash -LiteralPath $bootstrap -Algorithm SHA256).Hash -ne $bootstrapHash) { throw 'Bootstrap copy verification failed.' }
    $bootstrapWitness = [ordered]@{Source=$bootstrap;Runtime=$runtimeBootstrap;Sha256=$bootstrapHash}
}
$runtimeExeHash = [string](Get-FileHash -LiteralPath $runtimeExe -Algorithm SHA256).Hash
if ($runtimeExeHash -ne $sourceExeHash -or [string](Get-FileHash -LiteralPath $sourceExe -Algorithm SHA256).Hash -ne $sourceExeHash) {
    throw 'Native executable verification failed or the immutable source executable changed during staging.'
}
$runtimeArchives = @(Get-ArchiveHashes $runtimePaks)
if ($runtimeArchives.Count -ne $archives.Count) { throw 'Stable runtime archive filename set differs from the source package.' }
foreach ($archive in $archives) {
    $actual = @($runtimeArchives | Where-Object {$_.Name -ceq $archive.Name})
    if ($actual.Count -ne 1 -or $actual[0].Sha256 -ne $archive.Sha256 -or
        [string](Get-FileHash -LiteralPath $archive.Path -Algorithm SHA256).Hash -ne $archive.Sha256) {
        throw "Archive verification failed or immutable source changed: $($archive.Name). No game was launched."
    }
}
[ordered]@{
    Schema=1;StagedUtc=[DateTime]::UtcNow.ToString('o');SourcePackageRoot=$sourceRoot;PackageRoot=$runtimeRoot
    SourceExecutable=$sourceExe;Executable=$runtimeExe;SourceExecutableSha256=$sourceExeHash;ExecutableSha256=$runtimeExeHash
    SourceArchiveFiles=$archives;ArchiveFiles=$runtimeArchives;Bootstrap=$bootstrapWitness
    SourceHashesUnchanged=$true;NormalCopiesOnly=$true;FirewallChanged=$false;GameLaunched=$false
    Configuration=$Configuration
    RobocopyExitCode=$copyCode;ScriptSha256=[string](Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash
} | ConvertTo-Json -Depth 7 | Set-Content -LiteralPath (Join-Path $evidenceParent 'Staging-manifest.json') -Encoding UTF8
# Robocopy success includes nonzero codes 1 through 7. Do not leak those
# statuses into a calling review runner or wrapper that exits LASTEXITCODE.
$global:LASTEXITCODE = $callerNativeExitCode
[pscustomobject]@{
    Executable=$runtimeExe;PackageRoot=$runtimeRoot;SourcePackageRoot=$sourceRoot
    ExecutableSha256=$runtimeExeHash;ArchiveFiles=$runtimeArchives
}
