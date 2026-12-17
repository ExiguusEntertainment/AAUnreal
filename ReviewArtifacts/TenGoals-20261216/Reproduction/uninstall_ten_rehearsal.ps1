$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$proof="$root/ReviewArtifacts/TenGoals-20261216/Installer"
$expected=[IO.Path]::GetFullPath('M:/CodexScratch/UnrealAA/TenGoals-Installed-20261216').TrimEnd('\')
$accept=Get-Content -LiteralPath "$proof/Acceptance.json" -Raw|ConvertFrom-Json
$actual=(Resolve-Path -LiteralPath $accept.installedRoot).Path.TrimEnd('\')
if(!$accept.passed -or $actual -ine $expected){throw 'Verified isolated rehearsal target does not match the explicit directory.'}
$mainKey='HKCU:/Software/Microsoft/Windows/CurrentVersion/Uninstall/{5D4C82C4-2116-4307-81A7-1CF8048C7781}_is1'
$rehearsalKey='HKCU:/Software/Microsoft/Windows/CurrentVersion/Uninstall/{182E1992-BFE7-40EA-9398-F97E772EE1BB}_is1'
if(!(Test-Path -LiteralPath $rehearsalKey)){throw 'Separate rehearsal uninstall identity missing.'}
$identity=Get-ItemProperty -LiteralPath $rehearsalKey
if([IO.Path]::GetFullPath($identity.InstallLocation).TrimEnd('\') -ine $expected){throw 'Uninstall registration points outside the verified rehearsal directory.'}
function MainIdentity {if(Test-Path -LiteralPath $mainKey){Get-ItemProperty -LiteralPath $mainKey|Select-Object DisplayName,DisplayVersion,InstallLocation|ConvertTo-Json -Compress}else{'absent'}}
if((MainIdentity) -cne $accept.mainIdentityBefore){throw 'Primary installation identity changed before cleanup.'}
if(Test-Path -LiteralPath "$proof/Uninstall-Acceptance.json"){throw 'Immutable uninstall proof already exists.'}
$exe=Join-Path $actual 'unins000.exe'
if(!(Test-Path -LiteralPath $exe -PathType Leaf)){throw 'Verified rehearsal uninstaller missing.'}
$hash=(Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash
$log="$root/Saved/Logs/TenGoals-Uninstall.log"
$options=@('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART',"/LOG=$log")
$quoted=($options|ForEach-Object {'"'+$_+'"'}) -join ' '
$run=Start-Process -FilePath $exe -ArgumentList $quoted -WindowStyle Hidden -PassThru
$run.WaitForExit()
$code=$run.ExitCode;$run.Dispose()
if($code -ne 0){throw "Rehearsal uninstall failed: $code"}
$until=[DateTime]::UtcNow.AddSeconds(30)
while((Test-Path -LiteralPath $rehearsalKey) -and [DateTime]::UtcNow -lt $until){Start-Sleep -Milliseconds 250}
$after=MainIdentity
if((Test-Path -LiteralPath $rehearsalKey) -or (Test-Path -LiteralPath "$actual/UnrealAA.exe") -or $after -cne $accept.mainIdentityBefore){throw 'Uninstall did not clean the rehearsal or preserve the primary identity.'}
$logHash=$null;$until=[DateTime]::UtcNow.AddSeconds(30)
while(!$logHash){
    try {
        $text=Get-Content -LiteralPath $log -Raw -ErrorAction Stop
        if(!$text.Contains('Uninstallation process succeeded.') -or !$text.Contains('Log closed.')){throw 'Uninstaller helper has not finished.'}
        $logHash=(Get-FileHash -LiteralPath $log -Algorithm SHA256 -ErrorAction Stop).Hash
    } catch {if([DateTime]::UtcNow -ge $until){throw};Start-Sleep -Milliseconds 250}
}
if(Test-Path -LiteralPath $actual){throw 'Rehearsal directory remains after uninstaller completion.'}
[ordered]@{passed=$true;observedExitCode=$code;verifiedTarget=$actual;uninstallerSha256=$hash;separateIdentityRemoved=$true;rehearsalGameRemoved=$true;primaryInstallationUnchanged=$true;mainIdentityAfter=$after;logSha256=$logHash}|ConvertTo-Json -Depth 5|Set-Content "$proof/Uninstall-Acceptance.json"
'Rehearsal uninstall verified; primary installation unchanged.'
