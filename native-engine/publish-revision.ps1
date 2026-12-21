param([string]$MenuReport, [string]$ReplayReport, [string]$Assets, [string]$Server, [switch]$FilesOnly)
$ErrorActionPreference='Stop'
$revision=(Get-Content -LiteralPath (Join-Path $PSScriptRoot 'BUILD-REVISION.txt') -Raw).Trim()
if($revision -notmatch '^[1-9][0-9]*$'){throw 'Invalid build revision'}
$root=Split-Path -Parent $PSScriptRoot
$windows=(Resolve-Path -LiteralPath (Join-Path $root 'Build\Windows')).Path
$name='Lost Planet SH Windows'
$current=Join-Path $windows $name
if((Get-Item -LiteralPath $current).Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Current build must be a local directory'}
$archive=Join-Path $windows "Lost-Planet-SH-Windows-r$revision-Internal-Test.zip"
if(Test-Path -LiteralPath $archive){throw "Build r$revision is already published; bump BUILD-REVISION.txt before rebuilding"}
$stage=Join-Path $windows ('.release-r'+$revision+'-'+[Guid]::NewGuid().ToString('N'))
$package=Join-Path $stage $name
New-Item -ItemType Directory -Path $package | Out-Null
foreach($asset in 'fonts','licenses'){
    Copy-Item -LiteralPath (Join-Path $current $asset) -Destination $package -Recurse
}
if(!$Server){$Server=Join-Path $current 'lpsh-server.exe'}
Copy-Item -LiteralPath $Server -Destination (Join-Path $package 'lpsh-server.exe')
if(!$Assets){$Assets=Join-Path $current 'assets'}
Copy-Item -LiteralPath $Assets -Destination (Join-Path $package 'assets') -Recurse
$exe=Join-Path $package 'lost-planet-windows.exe'
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'build\lost-planet-windows.exe') -Destination $exe
$versionFile=Join-Path $stage 'versions.json'
$child=Start-Process -FilePath $exe -ArgumentList ('"--version-report='+$versionFile+'"') -WindowStyle Hidden -Wait -PassThru
if($child.ExitCode -ne 0){throw 'Build binary did not report its version'}
$version=Get-Content -LiteralPath $versionFile -Raw | ConvertFrom-Json
if($version.buildRevision -ne [int]$revision){throw 'Rebuild the executable before publishing the revision'}
$hash=(Get-FileHash -LiteralPath $exe).Hash
$reports=@{}
foreach($report in @(@{name='menu-verification.json';path=$MenuReport},@{name='mission-flow-verification.json';path=$ReplayReport})){
    if(!$report.path){continue}
    $evidence=Get-Content -LiteralPath $report.path -Raw | ConvertFrom-Json
    if($evidence.executableSha256 -ne $hash -or $evidence.assetManifestSha256 -ne (Get-FileHash -LiteralPath (Join-Path $package 'assets\manifest.json')).Hash){throw "Stale verification: $($report.path)"}
    $destination=Join-Path $package $report.name
    Copy-Item -LiteralPath $report.path -Destination $destination
    $reports[$report.name]=(Get-FileHash -LiteralPath $destination).Hash
}
$metadata=[ordered]@{
    buildRevision=[int]$revision;engine=$version.runtime;locale='en-US';builtUtc=(Get-Item -LiteralPath $exe).LastWriteTimeUtc.ToString('o');binaryVersionReport=$true
    nativeStateVersion=$version.nativeStateVersion;nativeProtocolVersion=$version.nativeProtocolVersion;windowsConfigVersion=$version.windowsConfigVersion
    executableSha256=$hash;serverSha256=(Get-FileHash -LiteralPath (Join-Path $package 'lpsh-server.exe')).Hash
    assetManifestSha256=(Get-FileHash -LiteralPath (Join-Path $package 'assets\manifest.json')).Hash
    nativeUiSha256=(Get-FileHash -LiteralPath (Join-Path $package 'assets\native-ui.json')).Hash
    nativeTextSha256=(Get-FileHash -LiteralPath (Join-Path $package 'assets\native-game-translations.json')).Hash
    fontSha256=(Get-FileHash -LiteralPath (Join-Path $package 'fonts\NotoSansCJKjp-Regular.otf')).Hash
    verificationFiles=$reports;windowedOnly=$true;fullCampaignAcceptance=$false;internetTested=$false
}
$metadata | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $package 'build.json') -Encoding utf8
@"
Lost Planet SH Windows — build r$revision

Run lost-planet-windows.exe with the bundled assets and fonts beside it.
Choose Game Start to test single-player. No server is required.
For same-PC multiplayer, choose Multiplayer > Local Play > Campaign Co-op
or Points Duel. Assign the keyboard to one seat and a controller to the other,
or claim a different controller for each seat. Local Play uses split-screen
in one window; it does not start a server. Player 1 controls the briefing,
pause choices and results. Either seat can open Pause with Escape or Options.
After a Points Duel select Rematch or Back to Local Play.
Internet/LAN play is under Multiplayer > Online Play (one player per PC).
Display, controls, texture packs and diagnostics are under Options > Advanced.
In Display, Apply Original Phone preset sets the phone-style graphics and a
windowed 2x phone layout in your selected orientation. Choose Display FPS
10 for the original target or 20 for an intermediate cap; neither changes
the 30 Hz Windows simulation. The preset itself defaults to 30 FPS.
Controller defaults: Cross / A interacts (pickup, Data Posts and revival) and
confirms menus; Circle / B goes back; Options / Menu pauses; R2 / RT fires.
F1 / L3 + R3 opens desktop tools.
F2 / L3 + D-Pad Up toggles offline Freecam. Fly with WASD, mouse and Q/E,
or both sticks and LB/RB. F3 / R3 + D-Pad Down toggles the gameplay HUD.
Use windowed mode. To keep test progress separate, run:
  .\lost-planet-windows.exe --data=.\single-player-test --profile=Player1

For bug reports, include the build number, mission, orientation and engine.log
from the active profile. This package has not passed full campaign or Internet
multiplayer acceptance. See build.json for the checks run against this binary.
"@ | Set-Content -LiteralPath (Join-Path $package 'INTERNAL-TEST.txt') -Encoding utf8
$temporary=Join-Path $stage 'candidate.zip'
& tar.exe -a -cf $temporary -C $stage $name
if($LASTEXITCODE -ne 0){throw 'ZIP creation failed'}
& (Join-Path $PSScriptRoot 'test-package.ps1') -Archive $temporary -FilesOnly:$FilesOnly
# Retain the previous directory intact and restore it if promoting the new
# package fails. Both resolved destinations are under the Build\Windows root.
$previous=Join-Path $stage 'previous-unpacked-build'
Move-Item -LiteralPath $current -Destination $previous
try{Move-Item -LiteralPath $package -Destination $current}catch{Move-Item -LiteralPath $previous -Destination $current;throw}
Move-Item -LiteralPath $temporary -Destination $archive
Write-Output "Published r$revision`: $archive"
Write-Output "Current unpacked build: $current"
