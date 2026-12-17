$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$proof="$root/ReviewArtifacts/TenGoals-20261216/Installer"
$immediate="$proof/Uninstall-ImmediateObservation.json"
$output="$proof/Uninstall-Acceptance.json"
if(!(Test-Path -LiteralPath $immediate)){throw 'Original native uninstall observation is required.'}
if(Test-Path -LiteralPath $output){throw 'Final uninstall acceptance already exists.'}
$observed=Get-Content -LiteralPath $immediate -Raw|ConvertFrom-Json
$install=Get-Content -LiteralPath "$proof/Acceptance.json" -Raw|ConvertFrom-Json
$target=[IO.Path]::GetFullPath('M:/CodexScratch/UnrealAA/TenGoals-Installed-20261216').TrimEnd('\')
if(!$observed.passed -or $observed.observedExitCode -ne 0 -or [IO.Path]::GetFullPath($observed.verifiedTarget).TrimEnd('\') -ine $target){throw 'Actual native uninstall observation is invalid.'}
if(Test-Path -LiteralPath $target){throw 'Rehearsal target still exists.'}
$main='HKCU:/Software/Microsoft/Windows/CurrentVersion/Uninstall/{5D4C82C4-2116-4307-81A7-1CF8048C7781}_is1'
$rehearsal='HKCU:/Software/Microsoft/Windows/CurrentVersion/Uninstall/{182E1992-BFE7-40EA-9398-F97E772EE1BB}_is1'
if(Test-Path -LiteralPath $rehearsal){throw 'Rehearsal registration remains.'}
$identity=if(Test-Path -LiteralPath $main){Get-ItemProperty -LiteralPath $main|Select-Object DisplayName,DisplayVersion,InstallLocation|ConvertTo-Json -Compress}else{'absent'}
if($identity -cne $install.mainIdentityBefore){throw 'Primary installation identity changed.'}
$log="$root/Saved/Logs/TenGoals-Uninstall.log"
$text=Get-Content -LiteralPath $log -Raw -ErrorAction Stop
if(!$text.Contains('Uninstallation process succeeded.') -or !$text.Contains('Removed all? Yes') -or !$text.Contains('Log closed.')){throw 'Native completion witness is missing.'}
Copy-Item -LiteralPath $log -Destination "$proof/Uninstall.log"
[ordered]@{passed=$true;observedExitCode=$observed.observedExitCode;verifiedTarget=$target;uninstallerSha256=$observed.uninstallerSha256;separateIdentityRemoved=$true;rehearsalDirectoryRemoved=$true;primaryInstallationUnchanged=$true;mainIdentityAfter=$identity;logSha256=(Get-FileHash -LiteralPath $log -Algorithm SHA256 -ErrorAction Stop).Hash;immediateObservationSha256=(Get-FileHash -LiteralPath $immediate -Algorithm SHA256).Hash;scope='Final native helper completion and closed log, after the initial parent-process exit observation. No reinstall or second uninstall was performed.'}|ConvertTo-Json -Depth 5|Set-Content -LiteralPath $output
'Final uninstaller helper completion verified; target removed and primary installation unchanged.'
