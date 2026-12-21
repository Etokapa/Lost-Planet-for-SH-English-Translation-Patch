param(
    [Parameter(Mandatory = $true)]
    [string]$Path
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2

$scratchpadSize = 92160
$containerHeaderSize = 64
$stageOffset = 4294
$stageMaxOffset = 4330
$stageMagic = 12345
$missionCounts = @(4, 3, 4, 4, 5, 4, 6, 6)

function Set-BigEndianInt32 {
    param(
        [byte[]]$Buffer,
        [int]$Offset,
        [int]$Value
    )

    $Buffer[$Offset] = [byte](($Value -shr 24) -band 0xFF)
    $Buffer[$Offset + 1] = [byte](($Value -shr 16) -band 0xFF)
    $Buffer[$Offset + 2] = [byte](($Value -shr 8) -band 0xFF)
    $Buffer[$Offset + 3] = [byte]($Value -band 0xFF)
}

$resolvedPath = (Resolve-Path -LiteralPath $Path).Path
$bytes = [System.IO.File]::ReadAllBytes($resolvedPath)
$payloadOffset = 0

if ($bytes.Length -ge ($containerHeaderSize + $scratchpadSize) -and
    [System.BitConverter]::ToInt32($bytes, 0) -eq $scratchpadSize) {
    $payloadOffset = $containerHeaderSize
}
elseif ($bytes.Length -lt $scratchpadSize) {
    throw "Scratchpad is too small: $resolvedPath ($($bytes.Length) bytes)"
}

$lastWriteOffset = $payloadOffset + $stageMaxOffset + 8
if ($bytes.Length -lt $lastWriteOffset) {
    throw "Scratchpad does not contain the mission save region: $resolvedPath"
}

Set-BigEndianInt32 $bytes ($payloadOffset + $stageOffset) $stageMagic
for ($index = 0; $index -lt $missionCounts.Count; $index++) {
    Set-BigEndianInt32 $bytes ($payloadOffset + $stageOffset + 4 + ($index * 4)) $missionCounts[$index]
}
Set-BigEndianInt32 $bytes ($payloadOffset + $stageMaxOffset) $stageMagic
Set-BigEndianInt32 $bytes ($payloadOffset + $stageMaxOffset + 4) 8

[System.IO.File]::WriteAllBytes($resolvedPath, $bytes)
Write-Host "Unlocked all 36 single-player missions in: $resolvedPath"
Write-Host "  Scratchpad payload starts at file offset $payloadOffset"
