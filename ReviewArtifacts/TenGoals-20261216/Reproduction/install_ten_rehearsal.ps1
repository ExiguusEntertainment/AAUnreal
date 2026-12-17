param([Parameter(Mandatory)][string]$Installer,[Parameter(Mandatory)][string]$PackageRoot)
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$proof="$root/ReviewArtifacts/TenGoals-20261216/Installer"
$install='M:/CodexScratch/UnrealAA/TenGoals-Installed-20261216'
$mainKey='HKCU:/Software/Microsoft/Windows/CurrentVersion/Uninstall/{5D4C82C4-2116-4307-81A7-1CF8048C7781}_is1'
$rehearsalKey='HKCU:/Software/Microsoft/Windows/CurrentVersion/Uninstall/{182E1992-BFE7-40EA-9398-F97E772EE1BB}_is1'
if((Test-Path -LiteralPath $install) -or (Test-Path -LiteralPath $rehearsalKey)){throw 'Rehearsal identity already exists; no installation overwritten.'}
if(Test-Path -LiteralPath $proof){throw 'Immutable installer proof already exists'}
$null=New-Item -ItemType Directory -Force -Path $proof
function MainIdentity {if(Test-Path -LiteralPath $mainKey){Get-ItemProperty -LiteralPath $mainKey|Select-Object DisplayName,DisplayVersion,InstallLocation|ConvertTo-Json -Compress}else{'absent'}}
$before=MainIdentity
$log="$root/Saved/Logs/TenGoals-Installer.log"
$options=@('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-','/NOICONS',"/DIR=$install","/LOG=$log")
$quoted=($options|ForEach-Object {'"'+$_+'"'}) -join ' '
$run=Start-Process -FilePath $Installer -ArgumentList $quoted -WindowStyle Hidden -PassThru
$run.WaitForExit();if($run.ExitCode -ne 0){throw "Installer failed: $($run.ExitCode)"}
$after=MainIdentity
if($before -cne $after){throw 'Primary installation identity changed'}
if(!(Test-Path -LiteralPath $rehearsalKey)){throw 'Isolated rehearsal uninstall identity missing'}
$hashes=@(Get-ChildItem -LiteralPath $PackageRoot -Recurse -File|ForEach-Object {
 $relative=$_.FullName.Substring(([IO.Path]::GetFullPath($PackageRoot)).TrimEnd('\','/').Length+1)
 $target=Join-Path $install $relative
 if(!(Test-Path -LiteralPath $target -PathType Leaf)){throw "Installed file missing: $relative"}
 $expected=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash
 $actual=(Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
 if($actual -ne $expected){throw "Installed payload differs: $relative"}
 [ordered]@{relative=$relative;sha256=$actual;bytes=$_.Length}
})
[ordered]@{passed=$true;installer=$Installer;installerSha256=(Get-FileHash -LiteralPath $Installer -Algorithm SHA256).Hash;observedExitCode=$run.ExitCode;installedRoot=$install;sourcePackage=$PackageRoot;mainIdentityBefore=$before;mainIdentityAfter=$after;mainInstallationUnchanged=$true;separateAppId=$true;files=$hashes;logSha256=(Get-FileHash -LiteralPath $log -Algorithm SHA256).Hash}|ConvertTo-Json -Depth 8|Set-Content "$proof/Acceptance.json"
"Rehearsal installation verified at $install; primary installation unchanged."
