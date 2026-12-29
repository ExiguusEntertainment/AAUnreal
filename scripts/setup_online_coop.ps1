[CmdletBinding()]
param([switch]$Check)
$ErrorActionPreference='Stop'
$projectDir=Split-Path -Parent $PSScriptRoot
$path=Join-Path $projectDir 'Config/Custom/AAOnline/DefaultEngine.ini'
$template=Join-Path $PSScriptRoot 'templates/AAOnline.ini.example'
if (!$Check) {
    if (!(Test-Path -LiteralPath $path)) {
        $null=[IO.Directory]::CreateDirectory((Split-Path -Parent $path))
        [IO.File]::Copy($template,$path,$false)
        Write-Host 'Created local Unreal settings for the Epic development product.'
    }
    Write-Host 'Use the five values from your untrusted EOS game client. See docs/EpicOnline.md.'
    Write-Host 'Keep this file private. Close the editor after saving, then run RunOnlineCoop.bat.'
    Start-Process -FilePath 'notepad.exe' -ArgumentList ('"'+$path+'"') -WindowStyle Normal
    return
}
if (!(Test-Path -LiteralPath $path -PathType Leaf)) {
    throw 'No Epic development settings. See docs/EpicOnline.md and run SetupOnlineCoop.bat first.'
}
# Verify only the template structure and presence of values. Never print an artifact line.
$actual=[IO.File]::ReadAllText($path).Replace("`r","").Trim()
$expected=[IO.File]::ReadAllText($template).Replace("`r","").Trim()
foreach ($item in @('ProductId:YOUR_PRODUCT_ID','SandboxId:YOUR_SANDBOX_ID','DeploymentId:YOUR_DEPLOYMENT_ID','ClientId:YOUR_CLIENT_ID','ClientSecret:YOUR_CLIENT_SECRET')) {
    $field,$marker=$item.Split(':')
    # Epic can issue a base64 token. Keep punctuation limited to the
    # secret field and exclude Unreal's artifact-list delimiters.
    $alphabet=if ($field -eq 'ClientSecret') { '[A-Za-z0-9_./+-]' } else { '[A-Za-z0-9_.-]' }
    $pattern='(,'+$field+'=")'+$alphabet+'{12,256}"'
    if ($actual.Contains($marker) -or ![regex]::IsMatch($actual,$pattern)) { throw "Missing or invalid $field. Run SetupOnlineCoop.bat." }
    $actual=[regex]::Replace($actual,$pattern,('$1'+$marker+'"'))
}
if ($actual -cne $expected) { throw 'Unexpected development settings. Compare with scripts/templates/AAOnline.ini.example.' }
Write-Host 'Local settings match the EOS template. Epic sign-in still requires an online check.'
