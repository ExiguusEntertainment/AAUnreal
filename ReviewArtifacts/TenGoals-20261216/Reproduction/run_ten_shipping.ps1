param(
 [Parameter(Mandatory)][string]$Name,
 [Parameter(Mandatory)][string]$PackageRoot,
 [ValidateSet('characterpath','characterreload','loop13reload','reservedpalette','wandimpacts','sourcepicking')][string]$Mode='characterpath',
 [string]$ExistingProfile,
 [string]$CopyFrom,
 [string]$Witness,
 [switch]$Paladin,
 [switch]$Headless,
 [string]$ExtraUrl
)
$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$proof="$root/ReviewArtifacts/TenGoals-20261216/$Name"
$profile=if($ExistingProfile){"$root/Saved/$ExistingProfile"}else{"$root/Saved/Loop13-ShippingRehearsal-$Name"}
if(Test-Path -LiteralPath $proof){throw 'Immutable review identity exists'}
if(!$ExistingProfile -and (Test-Path -LiteralPath $profile)){throw 'Fresh rehearsal profile exists'}
$null=New-Item -ItemType Directory -Force -Path $proof,"$profile/Saved/SaveGames","$profile/Saved/ShippingRehearsal"
if($CopyFrom){Copy-Item -Path "$root/Saved/$CopyFrom/Saved/SaveGames/*.sav" -Destination "$profile/Saved/SaveGames"}
if($Witness){Copy-Item -LiteralPath $Witness -Destination "$profile/Saved/ShippingRehearsal/Loop13-campaign-state.json"}
$report="$profile/Saved/ShippingRehearsal.json"
if(Test-Path -LiteralPath $report){Move-Item -LiteralPath $report -Destination "$profile/Saved/ShippingRehearsal-$Name-prior.json"}
$url=switch($Mode){
 'characterpath' {'/Game/Maps/WadTown'}
 'characterreload' {'/Game/Maps/L30?WadLoad=NativeWadCharacterReview'}
 'loop13reload' {'/Game/Maps/WadTown?WadLoad=NativeWadCampaignTown6Review?WadCampaignVerification'}
 'reservedpalette' {'/Game/Maps/L30?WadReservedPaletteFixture'}
 'wandimpacts' {'/Game/Maps/L30'}
 'sourcepicking' {'/Game/Maps/L30?WadPickingFixture'}
}
if($ExtraUrl){$url+="?"+$ExtraUrl}
$log="$root/Saved/Logs/TenGoals-$Name.log"
$runtime=& "$root/scripts/get_native_review_launch.ps1" -Executable (Join-Path $PackageRoot 'UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe') -LogPath $log -Configuration Shipping
$options=@($url,'-unattended','-nosound','-NoEOS','-ddc=InstalledNoZenLocalFallback','-FixedSeed','-WadReviewLogicalTownViewport','-ResX=800','-ResY=500',"-UserDir=$profile","-WadShippingRehearsal=$Mode")+$runtime.Arguments
if($ExtraUrl -match 'WadReservedPaletteSurface'){$options+='-WadShippingSurface'}
if($ExtraUrl -match 'WadReservedPalettePerspective'){$options+='-WadShippingPerspective'}
if($Headless){$options+='-nullrhi'}else{$options+='-RenderOffscreen'}
if($Paladin){$options+='-WadReviewPaladin'}
$quoted=($options|ForEach-Object {'"'+$_.Replace('"','\"')+'"'}) -join ' '
$run=Start-Process $runtime.Executable -ArgumentList $quoted -WorkingDirectory (Split-Path $runtime.Executable) -WindowStyle Hidden -PassThru
[ordered]@{pid=$run.Id;mode=$Mode;profile=$profile;sourceExecutable=$runtime.Executable;sha256=$runtime.ExecutableSha256;launchRecord=$runtime.RecordPath;arguments=$options;startedUtc=[DateTime]::UtcNow.ToString('o')}|ConvertTo-Json -Depth 5|Set-Content "$proof/Invocation.json"
$run.WaitForExit();$code=$run.ExitCode;$run.Dispose()
[ordered]@{observedExitCode=$code;exitedUtc=[DateTime]::UtcNow.ToString('o')}|ConvertTo-Json|Set-Content "$proof/ProcessExit.json"
if(!(Test-Path -LiteralPath $report)){throw "No native Shipping rehearsal report, process exit $code"}
Copy-Item -LiteralPath $report -Destination "$proof/Acceptance.json"
Copy-Item -Path "$profile/Saved/ShippingRehearsal/*" -Destination $proof -Recurse
$result=Get-Content -LiteralPath $report -Raw|ConvertFrom-Json
if($code -ne 0 -or !$result.passed -or $result.configuration -ne 'Shipping'){throw "Native Shipping rehearsal failed: $($result.failure), exit $code"}
"Shipping rehearsal passed: $Name"
