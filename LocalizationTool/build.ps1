param(
    [string]$Destination = ""
)

$ErrorActionPreference = "Stop"
$projectRoot = $PSScriptRoot
$workspaceRoot = Split-Path -Parent $projectRoot
$jdk = Join-Path $workspaceRoot "tools\jdk-26"
$javac = Join-Path $jdk "bin\javac.exe"
$jar = Join-Path $jdk "bin\jar.exe"
$dependencyDirectory = Join-Path $workspaceRoot "tools\deps"
$asm = Join-Path $dependencyDirectory "asm-9.8.jar"
if ([string]::IsNullOrWhiteSpace($Destination)) {
    $Destination = Join-Path $workspaceRoot "tools\lpsh-localization-tool.jar"
}

$classes = Join-Path $projectRoot "build\classes"
if (Test-Path -LiteralPath $classes) {
    Remove-Item -LiteralPath $classes -Recurse -Force
}
New-Item -ItemType Directory -Path $classes -Force | Out-Null
if (-not (Test-Path -LiteralPath $asm -PathType Leaf)) {
    New-Item -ItemType Directory -Path $dependencyDirectory -Force | Out-Null
    $download = $asm + ".download"
    try {
        & curl.exe --fail --location `
            --output $download `
            "https://repo.maven.apache.org/maven2/org/ow2/asm/asm/9.8/asm-9.8.jar"
        if ($LASTEXITCODE -ne 0) {
            throw "ASM dependency download failed."
        }
        Move-Item -LiteralPath $download -Destination $asm
    }
    finally {
        if (Test-Path -LiteralPath $download) {
            Remove-Item -LiteralPath $download -Force
        }
    }
}
$sources = @(Get-ChildItem -LiteralPath (Join-Path $projectRoot "src") -Recurse -Filter "*.java" -File |
    ForEach-Object FullName)
& $javac --release 22 -encoding UTF-8 -classpath $asm -d $classes $sources
if ($LASTEXITCODE -ne 0) {
    throw "Localization tool compilation failed."
}
& $jar --create --file $Destination --main-class lpsh.localization.Main -C $classes .
if ($LASTEXITCODE -ne 0) {
    throw "Localization tool packaging failed."
}
$dependencyClasses = Join-Path $projectRoot "build\asm"
if (Test-Path -LiteralPath $dependencyClasses) {
    Remove-Item -LiteralPath $dependencyClasses -Recurse -Force
}
New-Item -ItemType Directory -Path $dependencyClasses -Force | Out-Null
Push-Location $dependencyClasses
try {
    & $jar --extract --file $asm
}
finally {
    Pop-Location
}
Remove-Item -LiteralPath (Join-Path $dependencyClasses "META-INF") -Recurse -Force -ErrorAction SilentlyContinue
& $jar --update --file $Destination -C $dependencyClasses .
if ($LASTEXITCODE -ne 0) {
    throw "Could not embed ASM in the localization tool."
}
Write-Host "Localization tool built: $Destination"
