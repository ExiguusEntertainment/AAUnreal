$ErrorActionPreference='Stop'
$root='F:/lshields/UnrealAA/UnrealAA'
$generator=Join-Path $root 'tools/release/CreatePlayerReviewLauncher.ps1'
$package='M:/CodexScratch/UnrealAA/SinglePlayer-20261217-RC16/Package-v0.04/Windows'
$work='M:/CodexScratch/UnrealAA/PlayerLauncherValidation-20261224-02'
if(Test-Path -LiteralPath $work){throw 'Validation scratch identity exists'}
$null=New-Item -ItemType Directory -Path $work
$inputFiles=@('ReleaseBuild.json','SHA256SUMS.txt','UnrealAA.exe','UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe')
function Fingerprints { @($inputFiles | ForEach-Object {[ordered]@{relative=$_;sha256=(Get-FileHash -LiteralPath (Join-Path $package $_) -Algorithm SHA256).Hash}}) | ConvertTo-Json -Compress }
$before=Fingerprints
$output=Join-Path $work 'Play-Normal-Review.bat'
$profile=Join-Path $work 'HumanProfile'
& $generator -PackageRoot $package -OutputPath $output -UserDir $profile
$meta=Get-Content -LiteralPath ($output+'.json') -Raw | ConvertFrom-Json
$batch=Get-Content -LiteralPath $output -Raw
$cases=New-Object System.Collections.Generic.List[string]
if(!$meta.humanReviewPending -or $meta.gameLaunched -or !$meta.normalVisibleGame -or !$meta.defaultGameAudioEnabled -or $meta.audioMuteFlagsPresent){throw 'Normal pending-review/audio metadata invalid'}
if(($meta.arguments -notcontains '-windowed') -or ($meta.arguments -notcontains '-ResX=1600') -or ($meta.arguments -notcontains '-ResY=1000')){throw 'Window dimensions missing'}
$forbidden='^-(?:nosound|unattended|automation|ExecCmds|TestExit|WadLoad|WadReview|WadCampaign|FixedSeed|benchmark|UseFixedTimeStep|nullrhi|RenderOffscreen)(?:$|[= :])'
if(@($meta.arguments | Where-Object {$_ -match $forbidden}).Count){throw 'A test/mute/load/advancement argument was generated'}
if($batch -notmatch '(?m)^start "" /D ' -or $batch -match '(?i)start /B'){throw 'Visible normal launch command missing'}
if((Get-FileHash -LiteralPath $output -Algorithm SHA256).Hash.ToLowerInvariant() -cne $meta.launcherSha256){throw 'Launcher hash differs'}
if(Test-Path -LiteralPath $profile){throw 'Generator created/used the human profile'}
$cases.Add('Visible normal Shipping batch, default audio, exact dimensions, sidecar hashes and fresh uncreated human profile')
function Refuses([string]$Name,[string]$Out,[string]$Profile,[string]$Pkg=$package){
 $caught=$false
 try { & $generator -PackageRoot $Pkg -OutputPath $Out -UserDir $Profile | Out-Null }
 catch { $caught=$true }
 if(!$caught){throw "Unsafe case was accepted: $Name"}
 $cases.Add($Name)
}
$originalBatch=(Get-FileHash -LiteralPath $output -Algorithm SHA256).Hash
$originalMeta=(Get-FileHash -LiteralPath ($output+'.json') -Algorithm SHA256).Hash
Refuses 'Exclusive existing-output refusal' $output $profile
if((Get-FileHash -LiteralPath $output -Algorithm SHA256).Hash -cne $originalBatch -or (Get-FileHash -LiteralPath ($output+'.json') -Algorithm SHA256).Hash -cne $originalMeta){throw 'Existing output was modified'}
$insideOutput=Join-Path $package 'PlayerLauncher-MustNotExist.bat'
Refuses 'Output inside sealed payload refused' $insideOutput (Join-Path $work 'InsideOutputProfile')
if(Test-Path -LiteralPath $insideOutput){throw 'Sealed payload changed'}
Refuses 'UserDir inside sealed payload refused' (Join-Path $work 'InsideProfile.bat') (Join-Path $package 'HumanProfile-MustNotExist')
Refuses 'Quote in output refused' (Join-Path $work 'bad"quote.bat') (Join-Path $work 'QuoteProfile')
Refuses 'Percent in output refused' (Join-Path $work 'bad%expand.bat') (Join-Path $work 'PercentProfile')
Refuses 'Unreal command-line text in profile refused' (Join-Path $work 'OptionText.bat') (Join-Path $work 'Human -nosound')
Refuses 'Newline in UserDir refused' (Join-Path $work 'Newline.bat') (Join-Path $work "bad`nprofile")
Refuses 'Primary-save root refused' (Join-Path $work 'Primary.bat') (Join-Path $env:LOCALAPPDATA 'UnrealAA')
Refuses 'Automation profile namespace refused' (Join-Path $work 'Automated.bat') (Join-Path $work 'Loop13-ReservedAutomationProfile')
Refuses 'Launcher may not create its own profile tree' (Join-Path $work 'SharedProfile/Play.bat') (Join-Path $work 'SharedProfile')
Refuses 'Existing profile refused' (Join-Path $work 'ExistingProfile.bat') $work
$fake=Join-Path $work 'NonShippingPackage'
$null=New-Item -ItemType Directory -Path (Join-Path $fake 'UnrealAA/Binaries/Win64')
[IO.File]::WriteAllBytes((Join-Path $fake 'UnrealAA.exe'),[byte[]]@())
[IO.File]::WriteAllBytes((Join-Path $fake 'UnrealAA/Binaries/Win64/UnrealAA-Win64-Shipping.exe'),[byte[]]@())
[IO.File]::WriteAllText((Join-Path $fake 'SHA256SUMS.txt'),'validation stub only')
[ordered]@{configuration='Development';platform='Win64';sourceCommit=('a'*40);version='0.04';rehearsal=$false}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $fake 'ReleaseBuild.json')
Refuses 'Non-Shipping metadata refused' (Join-Path $work 'Development.bat') (Join-Path $work 'DevelopmentProfile') $fake
[ordered]@{configuration='Shipping';platform='Win64';sourceCommit=('a'*40);version='0.04';rehearsal=$true}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $fake 'ReleaseBuild.json')
Refuses 'Rehearsal metadata refused' (Join-Path $work 'Rehearsal.bat') (Join-Path $work 'RehearsalProfile') $fake
$after=Fingerprints
if($before -cne $after){throw 'Sealed RC16 inputs changed'}
[ordered]@{passed=$true;createdUtc=[DateTime]::UtcNow.ToString('o');scope='Launcher generation only. No game/native process, installation or human review performed.';package=$package;packageInputsUnchanged=$true;sourceCommit=$meta.sourceCommit;launcher=$output;metadata=$output+'.json';humanProfileCreated=$false;caseCount=$cases.Count;cases=@($cases);inputFingerprints=($before|ConvertFrom-Json)}|ConvertTo-Json -Depth 6|Set-Content -LiteralPath (Join-Path $work 'Validation.json') -Encoding utf8
"Launcher generation validation passed: $($cases.Count) cases. Game was not launched."

