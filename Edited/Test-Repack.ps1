$ErrorActionPreference = "Stop"
$testTag = 'RepackQA' + [Guid]::NewGuid().ToString('N').Substring(0,12)
$player1Profile = $testTag + 'P1'
$player2Profile = $testTag + 'P2'

$editedRoot = $PSScriptRoot
$root = Split-Path -Parent $editedRoot
$repack = Join-Path $editedRoot "Repack.ps1"
$packageName = "Lost_Planet_for_SH_-_SH-03A_Version"
$openDoJa = Join-Path $root "tools\opendoja-lpsh-0.2.5.jar"
$javap = Join-Path $root "tools\jdk-26\bin\javap.exe"
$jar = Join-Path $root "tools\jdk-26\bin\jar.exe"
$applyTestingOptions = Join-Path $editedRoot "Apply-TestingOptions.ps1"
$testingOptionsFixture = Join-Path $editedRoot "test-data\testing-options.json"
$applicationData = [Environment]::GetFolderPath("ApplicationData")
$repackSource = Get-Content -LiteralPath $repack -Raw
if ($repackSource -notmatch "\[int\]\`$Scale\s*=\s*1") {
    throw "OpenDoJa preservation scaling no longer defaults to 1x."
}
if ($repackSource -match '"-Dopendoja\.(lpshMatchMode|lpshProfile)="\s*\+') {
    throw "An OpenDoJa JVM property is constructed as a split PowerShell array expression."
}
if ($repackSource -notmatch '"-Dopendoja\.displayRotation=\$displayRotation"' -or
    $repackSource -notmatch '"-Dopendoja\.hostScale=\$Scale"') {
    throw "OpenDoJa no longer launches at configurable 1x scale and rotation."
}

function Invoke-ProfileBuild {
    param([string]$Profile)

    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $repack `
        -Mode opendoja-build `
        -Locale en-US `
        -MatchMode offline `
        -Profile $Profile
    if ($LASTEXITCODE -ne 0) {
        throw "OpenDoJa repack failed for $Profile."
    }
}

function Get-BigEndianInt32 {
    param(
        [byte[]]$Buffer,
        [int]$Offset
    )

    return (([int]$Buffer[$Offset] -shl 24) -bor
        ([int]$Buffer[$Offset + 1] -shl 16) -bor
        ([int]$Buffer[$Offset + 2] -shl 8) -bor
        [int]$Buffer[$Offset + 3])
}

function Get-BigEndianInt16 {
    param(
        [byte[]]$Buffer,
        [int]$Offset
    )
    return (([int]$Buffer[$Offset] -shl 8) -bor [int]$Buffer[$Offset + 1])
}

function Assert-AllMissionsUnlocked {
    param([string]$Path)

    $bytes = [System.IO.File]::ReadAllBytes($Path)
    $payloadOffset = if ($bytes.Length -ge 92224 -and
        [System.BitConverter]::ToInt32($bytes, 0) -eq 92160) { 64 } else { 0 }
    $expectedCounts = @(4, 3, 4, 4, 5, 4, 6, 6)
    if ((Get-BigEndianInt32 $bytes ($payloadOffset + 4294)) -ne 12345) {
        throw "Mission-open magic was not written: $Path"
    }
    for ($index = 0; $index -lt $expectedCounts.Count; $index++) {
        $actual = Get-BigEndianInt32 $bytes ($payloadOffset + 4298 + ($index * 4))
        if ($actual -ne $expectedCounts[$index]) {
            throw "Mission count $index is $actual instead of $($expectedCounts[$index]): $Path"
        }
    }
    if ((Get-BigEndianInt32 $bytes ($payloadOffset + 4330)) -ne 12345 -or
        (Get-BigEndianInt32 $bytes ($payloadOffset + 4334)) -ne 8) {
        throw "All eight mission areas were not unlocked: $Path"
    }
}

Invoke-ProfileBuild $player1Profile
Invoke-ProfileBuild $player2Profile

$player1Root = Join-Path $root "Build\Profiles\$player1Profile\$packageName"
$player2Root = Join-Path $root "Build\Profiles\$player2Profile\$packageName"
$gameJar = Join-Path $player1Root "bin\Lost_Planet.jar"

$appSnd = (& $javap -classpath $gameJar -p -s -c AppSnd 2>&1) -join "`n"
if ($LASTEXITCODE -ne 0) {
    throw "Could not inspect AppSnd."
}
if ($appSnd -notmatch "setSound:\(Lcom/nttdocomo/ui/MediaSound;\)V") {
    throw "Converted AppSnd does not use the OpenDoJa MediaSound descriptor."
}
if ($appSnd -match "com/docomostar/media/MediaSound") {
    throw "Converted AppSnd still contains the incompatible Star MediaSound descriptor."
}

$scene = (& $javap -classpath $gameJar -p -c SceneMG 2>&1) -join "`n"
if ($LASTEXITCODE -ne 0) {
    throw "Could not inspect SceneMG."
}
if ($scene -notmatch "(?s)private void selectMode\(boolean, boolean\).*?bipush\s+6\s+\d+:\s+istore_3") {
    throw "SceneMG still limits the main menu to five entries."
}
if ($scene -notmatch [regex]::Escape("opendoja.lpsh.debugMenu")) {
    throw "SceneMG does not contain the recovered debug-menu launch gate."
}

$gameMain = (& $javap -classpath $gameJar -p -c GameMain 2>&1) -join "`n"
if ($LASTEXITCODE -ne 0) {
    throw "Could not inspect GameMain."
}
foreach ($property in @(
    "opendoja.lpsh.invincibility",
    "opendoja.lpsh.unlimitedTeng",
    "opendoja.lpsh.unlimitedAmmo"
)) {
    if ($gameMain -notmatch [System.Text.RegularExpressions.Regex]::Escape($property)) {
        throw "GameMain does not contain the $property testing hook."
    }
}
$driveOnMainStart = $gameMain.IndexOf("private void DriveOnMain();")
if ($driveOnMainStart -lt 0) {
    throw "Could not locate the DriveOnMain cheat preamble."
}
$driveOnMainPreamble = $gameMain.Substring(
    $driveOnMainStart,
    [Math]::Min(7000, $gameMain.Length - $driveOnMainStart)
)
if ($driveOnMainPreamble -notmatch "// int 999000" -or
    $driveOnMainPreamble -notmatch "SVitalElem\.takeWeapons" -or
    ([regex]::Matches($driveOnMainPreamble, "sipush\s+999")).Count -lt 5) {
    throw "GameMain does not contain the 999 T-ENG and player/vehicle ammo patches."
}
if ($driveOnMainPreamble -match "sipush\s+9999" -or
    $driveOnMainPreamble -match "SPlayerWeapon\.nRestFillingBullets") {
    throw "Unlimited ammo still corrupts the HUD magazine value."
}

$gameEntries = (& $jar tf $gameJar 2>&1) -join "`n"
if ($gameEntries -match "com/docomostar/io/SocketConnection.class") {
    throw "The game JAR still embeds the proprietary SDK SocketConnection class."
}
$runtimeEntries = (& $jar tf $openDoJa 2>&1) -join "`n"
if ($runtimeEntries -notmatch "com/docomostar/io/SocketConnection.class") {
    throw "Pinned OpenDoJa does not contain the clean-room Star SocketConnection interface."
}

$player1Scratchpad = Join-Path $player1Root "sp\Lost_Planet.sp"
$player2Scratchpad = Join-Path $player2Root "sp\Lost_Planet.sp"
foreach ($scratchpad in @($player1Scratchpad, $player2Scratchpad)) {
    if (-not (Test-Path -LiteralPath $scratchpad -PathType Leaf)) {
        throw "Profile scratchpad was not produced: $scratchpad"
    }
    Assert-AllMissionsUnlocked $scratchpad
}
if ([System.IO.Path]::GetFullPath($player1Scratchpad) -eq
    [System.IO.Path]::GetFullPath($player2Scratchpad)) {
    throw "Player profiles share the same scratchpad path."
}

$player1ConfigPath = Join-Path $applicationData "LostPlanetSH\profiles\$player1Profile\config.json"
$player2ConfigPath = Join-Path $applicationData "LostPlanetSH\profiles\$player2Profile\config.json"
$player1Config = Get-Content -LiteralPath $player1ConfigPath -Raw | ConvertFrom-Json
$player2Config = Get-Content -LiteralPath $player2ConfigPath -Raw | ConvertFrom-Json
if ([string]$player1Config.profile -ne $player1Profile -or [string]$player2Config.profile -ne $player2Profile) {
    throw "Profile configuration names were not isolated."
}
if ([string]$player1Config.playerId -notmatch "^[A-Z2-9]{12}$" -or
    [string]$player2Config.playerId -notmatch "^[A-Z2-9]{12}$" -or
    [string]$player1Config.playerId -eq [string]$player2Config.playerId) {
    throw "Player profiles do not have distinct valid 12-character IDs."
}

$testingScratchpad = Join-Path $player1Root "sp\Lost_Planet.testing-options-test.sp"
Copy-Item -LiteralPath $player1Scratchpad -Destination $testingScratchpad -Force
try {
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $applyTestingOptions `
        -Path $testingScratchpad -ConfigPath $testingOptionsFixture
    if ($LASTEXITCODE -ne 0) {
        throw "Testing-options scratchpad fixture failed."
    }
    $bytes = [System.IO.File]::ReadAllBytes($testingScratchpad)
    $payloadOffset = if ([System.BitConverter]::ToInt32($bytes, 0) -eq 92160) { 64 } else { 0 }
    $expectedOpenCounts = @(4, 1, 1, 1, 1, 1, 1, 1)
    for ($area = 0; $area -lt $expectedOpenCounts.Count; $area++) {
        $actual = Get-BigEndianInt32 $bytes ($payloadOffset + 4298 + ($area * 4))
        if ($actual -ne $expectedOpenCounts[$area]) {
            throw "Testing-options area $area count is $actual instead of $($expectedOpenCounts[$area])."
        }
    }
    if ((Get-BigEndianInt32 $bytes ($payloadOffset + 4334)) -ne 2) {
        throw "Testing-options fixture did not expose exactly two areas."
    }
    $expectedRanks = @(4, 3, 2, 1, 4)
    for ($index = 0; $index -lt $expectedRanks.Count; $index++) {
        $actual = Get-BigEndianInt16 $bytes ($payloadOffset + 4166 + ($index * 2))
        if ($actual -ne $expectedRanks[$index]) {
            throw "Testing-options rank $index is $actual instead of $($expectedRanks[$index])."
        }
    }
    if ((Get-BigEndianInt32 $bytes ($payloadOffset + 56)) -ne 1592654 -or
        [int]$bytes[$payloadOffset + 62] -ne 2) {
        throw "Testing-options game screen mode was not written to the option save record."
    }
}
finally {
    if (Test-Path -LiteralPath $testingScratchpad -PathType Leaf) {
        Remove-Item -LiteralPath $testingScratchpad -Force
    }
}

Write-Host "Repack bytecode regression tests passed."
