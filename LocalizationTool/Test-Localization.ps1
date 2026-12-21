$ErrorActionPreference = "Stop"

$toolRoot = $PSScriptRoot
$root = Split-Path -Parent $toolRoot
$build = Join-Path $toolRoot "build.ps1"
$java = Join-Path $root "tools\jdk-26\bin\java.exe"
$tool = Join-Path $root "tools\lpsh-localization-tool.jar"
$baseJar = Join-Path $root "The Patch\Lost_Planet.jar"
$testRoot = Join-Path ([System.IO.Path]::GetTempPath()) ("lpsh-localization-" + [Guid]::NewGuid().ToString("N"))
$emptyOverlay = Join-Path $testRoot "empty"
$catalog = Join-Path $testRoot "roundtrip.po"
$rebuilt = Join-Path $testRoot "roundtrip.jar"

Add-Type -AssemblyName System.IO.Compression

function Get-ZipPayloads {
    param([string]$Path)
    $result = @{}
    $stream = [System.IO.File]::OpenRead($Path)
    try {
        $zip = [System.IO.Compression.ZipArchive]::new(
            $stream,
            [System.IO.Compression.ZipArchiveMode]::Read,
            $false
        )
        try {
            foreach ($entry in $zip.Entries) {
                if ([string]::IsNullOrEmpty($entry.Name)) {
                    continue
                }
                $input = $entry.Open()
                try {
                    $memory = [System.IO.MemoryStream]::new()
                    try {
                        $input.CopyTo($memory)
                        $result[$entry.FullName] = $memory.ToArray()
                    }
                    finally {
                        $memory.Dispose()
                    }
                }
                finally {
                    $input.Dispose()
                }
            }
        }
        finally {
            $zip.Dispose()
        }
    }
    finally {
        $stream.Dispose()
    }
    return $result
}

try {
    New-Item -ItemType Directory -Path $emptyOverlay -Force | Out-Null
    & $build
    if ($LASTEXITCODE -ne 0) {
        throw "Localization tool build failed."
    }
    & $java -jar $tool extract --base $baseJar --edited $emptyOverlay --locale ja-JP --output $catalog
    if ($LASTEXITCODE -ne 0) {
        throw "Localization extraction failed."
    }
    if (-not (Select-String -LiteralPath $catalog `
            -SimpleMatch 'msgctxt "native:match-history:title"' -Quiet)) {
        throw "Native match-history strings were not added to the catalog."
    }
    & $java -jar $tool build --base $baseJar --catalog $catalog --output $rebuilt
    if ($LASTEXITCODE -ne 0) {
        throw "Localization round-trip build failed."
    }

    $expected = Get-ZipPayloads $baseJar
    $actual = Get-ZipPayloads $rebuilt
    if ($expected.Count -ne $actual.Count) {
        throw "Round-trip changed the top-level resource count."
    }
    foreach ($name in $expected.Keys) {
        if (-not $actual.ContainsKey($name)) {
            throw "Round-trip removed $name."
        }
        if (-not [System.Linq.Enumerable]::SequenceEqual(
            [byte[]]$expected[$name],
            [byte[]]$actual[$name]
        )) {
            throw "Round-trip changed the payload bytes for $name."
        }
    }
    Write-Host "Localization byte-identical payload round-trip passed."
}
finally {
    $resolved = [System.IO.Path]::GetFullPath($testRoot)
    $tempRoot = [System.IO.Path]::GetFullPath([System.IO.Path]::GetTempPath())
    if ($resolved.StartsWith($tempRoot, [System.StringComparison]::OrdinalIgnoreCase) -and
        (Test-Path -LiteralPath $resolved)) {
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
}
