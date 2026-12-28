# Interactive launcher only. Use verify_native_coop.ps1 for hidden automation.
[CmdletBinding()]
param(
    [string]$Editor='M:\Games\UE_5.6\Engine\Binaries\Win64\UnrealEditor.exe',
    [switch]$Check
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$project=Join-Path $root 'UnrealAA.uproject'
$binary=Join-Path $root 'Plugins\AmuletsAndArmorPort\Binaries\Win64\UnrealEditor-AAOriginal.dll'
foreach ($path in @($Editor,$project,$binary)) {
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing $path. Build UnrealAAEditor Win64 Development on Networking first." }
}
$profiles=(Join-Path $root 'Saved\LocalCoop').Replace('\','/')
$existing=Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe'" |
    Where-Object { $_.CommandLine -and $_.CommandLine.Replace('\','/').Contains("$profiles/") }
if ($existing) { throw 'A local co-op review window is already in use. Close that pair before starting another.' }
Add-Type -AssemblyName System.Windows.Forms
$area=[System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea
$width=[Math]::Min(1280,[Math]::Max(640,[int]($area.Width/2)-24))
$height=[Math]::Min([int]($area.Height-90),[int]($width*0.625))
Write-Host 'In the left window choose Host (Alt+H), enter a name and press Enter.'
Write-Host 'In the right window choose Join (Alt+J), enter a different name, Tab, 127.0.0.1, Enter.'
Write-Host 'These two profiles are local to this PC. Only the left window has sound.'
foreach ($side in @('Left','Right')) {
    $profileDir="$profiles/$side"
    $x=$area.Left+8
    if ($side -eq 'Right') { $x+=[int]($area.Width/2) }
    $flags=@($project,'-game','-windowed','-nosplash','-NoSteam','-NoEOS','-NoP4','-NoLiveCoding',
        '-NoZenAutoLaunch','-ddc=InstalledNoZenLocalFallback','-MULTIHOME=127.0.0.1','-port=7777',
        "-WinX=$x","-WinY=$($area.Top+40)","-ResX=$width","-ResY=$height",'-ExecCmds=t.MaxFPS 45',
        "-UserDir=$profileDir","-ShaderWorkingDir=$profileDir/Shaders","-abslog=$profileDir/Game.log")
    if ($side -eq 'Right') { $flags+='-nosound' }
    $line=($flags|ForEach-Object {'"'+$_+'"'}) -join ' '
    if ($Check) { Write-Host "$side $line"; continue }
    $null=New-Item -ItemType Directory -Force -Path "$profileDir/Shaders"
    Start-Process -FilePath $Editor -WorkingDirectory (Split-Path -Parent $Editor) -ArgumentList $line -WindowStyle Normal
}
