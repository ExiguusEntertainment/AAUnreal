# Two interactive EOS clients. Keep the usual host's save paths, including
# when adding a guest to a game already started by RunOnlineCoop.bat.
[CmdletBinding()]
param(
    [switch]$Check,
    [switch]$GuestOnly,
    [string]$Editor='M:\Games\UE_5.6\Engine\Binaries\Win64\UnrealEditor.exe'
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$project=Join-Path $root 'UnrealAA.uproject'
$binary=Join-Path $root 'Plugins\AmuletsAndArmorPort\Binaries\Win64\UnrealEditor-AAOriginal.dll'
$saved=Join-Path $root 'Saved'
$pair=Join-Path $saved 'OnlineCoop'
$guestProfile=(Join-Path $pair 'Guest').Replace('\','/')
& (Join-Path $PSScriptRoot 'setup_online_coop.ps1') -Check
foreach ($file in @($Editor,$project,$binary)) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing $file. Build UnrealAAEditor Win64 Development first." }
}

function Get-OnlinePairWindows {
    $found=@{}
    $projectPattern='(?:^|\s)'+[regex]::Escape($project.Replace('\','/'))+'(?=\s|$)'
    $guestPattern='(?:^|\s)-UserDir='+[regex]::Escape($guestProfile)+'/?(?=\s|$)'
    foreach ($proc in Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe'") {
        if (!$proc.CommandLine) { continue }
        $line=$proc.CommandLine.Replace('\','/').Replace('"','')
        if ($line -notmatch $projectPattern -or $line -notmatch '\s-game(?=\s|$)') { continue }
        if ($line -match $guestPattern) { $side='Guest' }
        elseif ($line -notmatch '\s-UserDir=') { $side='Host' }
        else { continue }
        if ($line -notmatch '\s-WadOnline(?=\s|$)' -or $line -notmatch '\s-CustomConfig=AAOnline(?=\s|$)') {
            if ($side -eq 'Host' -and $GuestOnly) { continue }
            throw "The $side profile is running in another mode. Close that game before using it online."
        }
        $found[$side]=$proc.ProcessId
    }
    return $found
}

Add-Type -AssemblyName System.Windows.Forms
$area=[System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea
$width=[Math]::Min(1280,[Math]::Max(640,[int]($area.Width/2)-24))
$height=[Math]::Min([int]($area.Height-90),[int]($width*0.625))
$roles=if ($GuestOnly) { 'Guest' } else { 'Host','Guest' }
Write-Host 'Host (left)   Alt+H, your online hero name, Enter. Sign in with your usual Epic account.'
Write-Host 'Guest (right) Alt+J, a different hero name, Enter. Use a SECOND authorized Epic account.'
Write-Host 'Wait for the host to reach Town, then select that game and press Enter. F5 refreshes.'
Write-Host 'The guest is muted. Running this launcher again opens only missing windows.'
$pairLock=$null
$primaryLock=$null
try {
    if (!$Check) {
        $null=[IO.Directory]::CreateDirectory($pair)
        try { $pairLock=[IO.File]::Open((Join-Path $pair 'Launch.lock'),'OpenOrCreate','ReadWrite','None') }
        catch [IO.IOException] { throw 'Another pair launcher is starting. Try again shortly.' }
    }
    $running=Get-OnlinePairWindows
    if (!$Check -and !$GuestOnly -and !$running.ContainsKey('Host')) {
        # Coordinate with the single-window launcher while starting the primary profile.
        try { $primaryLock=[IO.File]::Open((Join-Path $saved 'RunGame.lock'),'OpenOrCreate','ReadWrite','None') }
        catch [IO.IOException] { throw 'The primary game is starting. Retry when its window appears.' }
        $running=Get-OnlinePairWindows
    }
    foreach ($side in $roles) {
        if ($running.ContainsKey($side)) {
            Write-Host "$side is already running (PID $($running[$side])). Keeping that window."
            continue
        }
        $x=$area.Left+8
        if ($side -eq 'Guest') { $x+=[int]($area.Width/2) }
        $work=Join-Path $pair $side
        $log=Join-Path $work 'Game.log'
        $flags=@($project,'/Game/Maps/WadTown?WadSkipTitle','-game','-windowed','-nosplash',
            '-CustomConfig=AAOnline','-WadOnline','-NoSteam','-NoP4','-NoLiveCoding',
            '-NoZenAutoLaunch','-ddc=InstalledNoZenLocalFallback','-ExecCmds=t.MaxFPS 45',
            "-WinX=$x","-WinY=$($area.Top+40)","-ResX=$width","-ResY=$height",
            "-ShaderWorkingDir=$work\Shaders","-abslog=$log",
            "-ini:Game:[/Script/EngineSettings.GeneralProjectSettings]:ProjectDisplayedTitle=UnrealAA $side")
        if ($side -eq 'Guest') {
            $flags+=@("-UserDir=$guestProfile",'-nosound',
                '-ini:Engine:[/Script/OnlineSubsystemEOS.EOSSettings]:CacheDir=AAOnlineGuestCache')
        }
        $line=($flags|ForEach-Object {'"'+$_+'"'}) -join ' '
        if ($Check) { Write-Host "$side $line"; continue }
        $null=[IO.Directory]::CreateDirectory((Join-Path $work 'Shaders'))
        $game=Start-Process -FilePath $Editor -WorkingDirectory (Split-Path -Parent $Editor) -ArgumentList $line -WindowStyle Normal -PassThru
        Write-Host "$side started (PID $($game.Id)). Log $log"
        $game.Dispose()
    }
} finally {
    if ($primaryLock) { $primaryLock.Dispose() }
    if ($pairLock) { $pairLock.Dispose() }
}
