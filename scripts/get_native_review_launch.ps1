param(
    [Parameter(Mandatory)][string]$Executable,
    [Parameter(Mandatory)][string]$LogPath,
    [ValidateSet('Development','Shipping')][string]$Configuration='Development'
)
$ErrorActionPreference = 'Stop'
$sourceExecutable = Get-Item -LiteralPath $Executable
$expectedName = if ($Configuration -eq 'Shipping') {'UnrealAA-Win64-Shipping.exe'} else {'UnrealAA.exe'}
if ($sourceExecutable.Name -ne $expectedName -or $sourceExecutable.Directory.Name -ne 'Win64' -or
    $sourceExecutable.Directory.Parent.Name -ne 'Binaries' -or $sourceExecutable.Directory.Parent.Parent.Name -ne 'UnrealAA') {
    throw 'Review staging requires the native UnrealAA/Binaries/Win64/UnrealAA.exe.'
}
$packageRoot = $sourceExecutable.Directory.Parent.Parent.Parent.FullName
$runtime = & (Join-Path $PSScriptRoot 'stage_native_review_runtime.ps1') -PackageRoot $packageRoot -Configuration $Configuration
$networkArguments = @(& (Join-Path $PSScriptRoot 'native_review_network_arguments.ps1'))
$records = Join-Path (Split-Path -Parent $PSScriptRoot) 'ReviewArtifacts/LaunchRecords'
New-Item -ItemType Directory -Path $records -Force | Out-Null
$recordPath = Join-Path $records (([IO.Path]::GetFileNameWithoutExtension($LogPath)) + '-' + [Guid]::NewGuid().ToString('N') + '.json')
[ordered]@{
    schema = 1
    stagedUtc = [DateTime]::UtcNow.ToString('o')
    log = $LogPath
    sourceExecutable = [string]$sourceExecutable.FullName
    executable = [string]$runtime.Executable
    executableSha256 = [string]$runtime.ExecutableSha256
    sourcePackageRoot = [string]$runtime.SourcePackageRoot
    runtimePackageRoot = [string]$runtime.PackageRoot
    archiveFiles = @($runtime.ArchiveFiles)
    networkArguments = $networkArguments
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $recordPath -Encoding UTF8
[pscustomobject]@{
    Executable = [string]$runtime.Executable
    Arguments = $networkArguments
    RecordPath = [string]$recordPath
    ExecutableSha256 = [string]$runtime.ExecutableSha256
}
