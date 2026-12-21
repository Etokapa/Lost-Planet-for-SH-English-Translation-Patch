param(
    [Parameter(Mandatory = $true)]
    [string]$Path,

    [Parameter(Mandatory = $true)]
    [string]$ConfigPath
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2

$scratchpadSize = 92160
$containerHeaderSize = 64
$rankOffset = 4162
$stageOffset = 4294
$stageMaxOffset = 4330
$saveMagic = 12345
$optionOffset = 56
$optionMagic = 1592654
$screenModeOffset = 6
$missionTotals = @(4, 3, 4, 4, 5, 4, 6, 6)
$missionTotal = 36

function Set-BigEndianInt16 {
    param([byte[]]$Buffer, [int]$Offset, [int]$Value)
    $Buffer[$Offset] = [byte](($Value -shr 8) -band 0xFF)
    $Buffer[$Offset + 1] = [byte]($Value -band 0xFF)
}

function Set-BigEndianInt32 {
    param([byte[]]$Buffer, [int]$Offset, [int]$Value)
    $Buffer[$Offset] = [byte](($Value -shr 24) -band 0xFF)
    $Buffer[$Offset + 1] = [byte](($Value -shr 16) -band 0xFF)
    $Buffer[$Offset + 2] = [byte](($Value -shr 8) -band 0xFF)
    $Buffer[$Offset + 3] = [byte]($Value -band 0xFF)
}

$resolvedPath = (Resolve-Path -LiteralPath $Path).Path
$resolvedConfig = (Resolve-Path -LiteralPath $ConfigPath).Path
$config = Get-Content -LiteralPath $resolvedConfig -Raw | ConvertFrom-Json
$testingProperty = $config.PSObject.Properties["testing"]
if ($null -eq $testingProperty) {
    throw "Profile config has no testing options: $resolvedConfig"
}
$testing = $testingProperty.Value

$gameScreenModeProperty = $testing.PSObject.Properties["gameScreenMode"]
if ($null -ne $gameScreenModeProperty) {
    $gameScreenMode = [int]$gameScreenModeProperty.Value
    if ($gameScreenMode -lt 0 -or $gameScreenMode -gt 2) {
        throw "Game screen mode must be 0 (portrait), 1 (left), or 2 (right)."
    }
}

$availability = @($testing.missionAvailability)
$ranks = @($testing.missionRanks)
if ($availability.Count -ne $missionTotal -or $ranks.Count -ne $missionTotal) {
    throw "Testing options must contain exactly $missionTotal mission availability and rank entries."
}

$unlockedMissionCount = 0
for ($index = 0; $index -lt $missionTotal; $index++) {
    if (-not [bool]$availability[$index]) {
        break
    }
    $unlockedMissionCount++
}
$unlockedMissionCount = [Math]::Max(1, $unlockedMissionCount)

$missionOpenCounts = New-Object int[] $missionTotals.Count
$areaCount = 1
$missionBase = 0
for ($area = 0; $area -lt $missionTotals.Count; $area++) {
    $openInArea = [Math]::Min(
        $missionTotals[$area],
        [Math]::Max(0, $unlockedMissionCount - $missionBase)
    )
    $missionOpenCounts[$area] = [Math]::Max(1, $openInArea)
    if ($openInArea -gt 0) {
        $areaCount = $area + 1
    }
    $missionBase += $missionTotals[$area]
}

$bytes = [System.IO.File]::ReadAllBytes($resolvedPath)
$payloadOffset = 0
if ($bytes.Length -ge ($containerHeaderSize + $scratchpadSize) -and
    [System.BitConverter]::ToInt32($bytes, 0) -eq $scratchpadSize) {
    $payloadOffset = $containerHeaderSize
}
elseif ($bytes.Length -lt $scratchpadSize) {
    throw "Scratchpad is too small: $resolvedPath ($($bytes.Length) bytes)"
}

Set-BigEndianInt32 $bytes ($payloadOffset + $rankOffset) $saveMagic
for ($index = 0; $index -lt $missionTotal; $index++) {
    $rank = [Math]::Max(0, [Math]::Min(4, [int]$ranks[$index]))
    Set-BigEndianInt16 $bytes ($payloadOffset + $rankOffset + 4 + ($index * 2)) $rank
}

Set-BigEndianInt32 $bytes ($payloadOffset + $stageOffset) $saveMagic
for ($area = 0; $area -lt $missionTotals.Count; $area++) {
    Set-BigEndianInt32 $bytes ($payloadOffset + $stageOffset + 4 + ($area * 4)) $missionOpenCounts[$area]
}
Set-BigEndianInt32 $bytes ($payloadOffset + $stageMaxOffset) $saveMagic
Set-BigEndianInt32 $bytes ($payloadOffset + $stageMaxOffset + 4) $areaCount
if ($null -ne $gameScreenModeProperty) {
    Set-BigEndianInt32 $bytes ($payloadOffset + $optionOffset) $optionMagic
    $bytes[$payloadOffset + $optionOffset + $screenModeOffset] = [byte]$gameScreenMode
}

[System.IO.File]::WriteAllBytes($resolvedPath, $bytes)
Write-Host "Applied testing options to: $resolvedPath"
Write-Host "  Available missions: $unlockedMissionCount / $missionTotal"
Write-Host "  Available areas:    $areaCount / $($missionTotals.Count)"
if ($null -ne $gameScreenModeProperty) {
    Write-Host "  Game screen mode:   $gameScreenMode"
}
