param(
    [string]$OutputName = "Lost-Planet-SH-Native-Internal-Test.zip"
)

$ErrorActionPreference = "Stop"
$clientRoot = $PSScriptRoot
$root = Split-Path -Parent $clientRoot
$nativeRoot = Join-Path $root "Build\Native"
$appImage = Join-Path $nativeRoot "Lost Planet SH"
$instructionsSource = Join-Path $clientRoot "INTERNAL-TEST.txt"
$instructions = Join-Path $nativeRoot "INTERNAL-TEST.txt"
$archive = Join-Path $nativeRoot $OutputName
$temporary = Join-Path $nativeRoot ("internal-test-" + [Guid]::NewGuid().ToString("N") + ".zip")

if (-not (Test-Path -LiteralPath $appImage -PathType Container)) {
    throw "Native app image not found: $appImage"
}
if (-not (Test-Path -LiteralPath $instructionsSource -PathType Leaf)) {
    throw "Internal-test instructions not found: $instructionsSource"
}

Copy-Item -LiteralPath $instructionsSource -Destination $instructions -Force
$revision = (& svn info --show-item last-changed-revision `
    (Join-Path $clientRoot "src\main\java\lpsh\nativeclient\core\coop\CoopProtocol.java") 2>$null)
$identity = [ordered]@{
    engine = "Java/OpenDoJa compatibility build"
    sourceRevision = [string]$revision
    builtUtc = [DateTime]::UtcNow.ToString("O")
    coopProtocol = 6
    gameplayHz = 10
    jarSha256 = (Get-FileHash -LiteralPath (Join-Path $appImage "app\lost-planet-native.jar") -Algorithm SHA256).Hash
}
$identity | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $appImage "build.json") -Encoding UTF8
try {
    $tar = Get-Command tar.exe -ErrorAction SilentlyContinue
    if ($null -ne $tar) {
        Push-Location $nativeRoot
        try {
            & $tar.Source -a -c -f $temporary "Lost Planet SH" "INTERNAL-TEST.txt"
            if ($LASTEXITCODE -ne 0) { throw "ZIP creation failed." }
        }
        finally {
            Pop-Location
        }
    }
    else {
        Compress-Archive -LiteralPath $appImage,$instructions `
            -DestinationPath $temporary -CompressionLevel Optimal
    }
    Move-Item -LiteralPath $temporary -Destination $archive -Force
}
finally {
    if (Test-Path -LiteralPath $temporary) {
        Remove-Item -LiteralPath $temporary -Force
    }
}

Write-Host "Internal test ZIP created: $archive"
