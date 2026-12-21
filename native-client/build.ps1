param(
    [string]$Locale = "en-US",
    [switch]$SkipPackage
)

$ErrorActionPreference = "Stop"
$clientRoot = $PSScriptRoot
$root = Split-Path -Parent $clientRoot
$cacheRoot = Join-Path ([Environment]::GetFolderPath("LocalApplicationData")) "LostPlanetSH\build-tools"
$maven = Join-Path $cacheRoot "apache-maven-3.9.11\bin\mvn.cmd"
$jdkRoot = Join-Path $cacheRoot "jdk-25"
$java = Join-Path $jdkRoot "bin\java.exe"
$jpackage = Join-Path $jdkRoot "bin\jpackage.exe"
$jdkArchive = Join-Path $cacheRoot "temurin-jdk25-windows-x64.zip"
$openDoJa = Join-Path $root "tools\opendoja-lpsh-0.2.5.jar"
$openDoJaBuild = Join-Path $root "OpenDoJa\build-pinned.ps1"
$localizationBuild = Join-Path $root "LocalizationTool\build.ps1"
$localizationTool = Join-Path $root "tools\lpsh-localization-tool.jar"
$catalog = Join-Path $root ("Localization\" + $Locale + ".po")
$patchedGameJar = Join-Path $root "The Patch\Lost_Planet.jar"
$gameJar = Join-Path $root "Build\Profiles\Default\Lost_Planet_for_SH_-_SH-03A_Version\bin\Lost_Planet.jar"
$gameSp = Join-Path $root "Build\Profiles\Default\Lost_Planet_for_SH_-_SH-03A_Version\sp\Lost_Planet.sp"
$originalGameSp = Join-Path $root "Original\Lost_Planet_for_SH_-_SH-03A_Version\sp\Lost_Planet.sp"
$gameRepack = Join-Path $root "Edited\Repack.ps1"
$serverBuild = Join-Path $root "server\build.ps1"
$serverExecutable = Join-Path $root "tools\lpsh-server.exe"

if (-not (Test-Path -LiteralPath $java -PathType Leaf)) {
    New-Item -ItemType Directory -Path $cacheRoot -Force | Out-Null
    if (-not (Test-Path -LiteralPath $jdkArchive -PathType Leaf)) {
        Write-Host "Downloading Java 25 LTS private toolchain..."
        $download = $jdkArchive + ".download"
        try {
            & curl.exe --fail --location `
                --output $download `
                "https://api.adoptium.net/v3/binary/latest/25/ga/windows/x64/jdk/hotspot/normal/eclipse"
            if ($LASTEXITCODE -ne 0) { throw "Java 25 download failed." }
            Move-Item -LiteralPath $download -Destination $jdkArchive
        }
        finally {
            if (Test-Path -LiteralPath $download) {
                Remove-Item -LiteralPath $download -Force
            }
        }
    }
    $temporary = Join-Path $cacheRoot ("jdk25-extract-" + [Guid]::NewGuid().ToString("N"))
    New-Item -ItemType Directory -Path $temporary -Force | Out-Null
    try {
        Expand-Archive -LiteralPath $jdkArchive -DestinationPath $temporary
        $extracted = Get-ChildItem -LiteralPath $temporary -Directory | Select-Object -First 1
        if ($null -eq $extracted) { throw "Java 25 archive was empty." }
        Move-Item -LiteralPath $extracted.FullName -Destination $jdkRoot
    }
    finally {
        if (Test-Path -LiteralPath $temporary) {
            Remove-Item -LiteralPath $temporary -Recurse -Force
        }
    }
}

foreach ($required in @($maven, $java, $jpackage, $catalog, $patchedGameJar,
        $gameRepack, $serverBuild)) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) {
        throw "Required build input not found: $required"
    }
}
& powershell.exe -NoProfile -ExecutionPolicy Bypass -File $gameRepack `
    -Mode opendoja-build -Locale $Locale -Profile Default
if ($LASTEXITCODE -ne 0) {
    throw "Could not build the complete converted game for the native host."
}
if (-not (Test-Path -LiteralPath $gameJar -PathType Leaf)) {
    throw "Converted game JAR was not produced: $gameJar"
}
$latestOpenDoJaSource = Get-ChildItem -LiteralPath (Join-Path $root "OpenDoJa\src") -Recurse -File |
    Sort-Object LastWriteTimeUtc -Descending |
    Select-Object -First 1
if (-not (Test-Path -LiteralPath $openDoJa -PathType Leaf) -or
    ($null -ne $latestOpenDoJaSource -and
     $latestOpenDoJaSource.LastWriteTimeUtc -gt (Get-Item -LiteralPath $openDoJa).LastWriteTimeUtc)) {
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $openDoJaBuild -Destination $openDoJa
    if ($LASTEXITCODE -ne 0) { throw "OpenDoJa decoder build failed." }
}
& $localizationBuild
if ($LASTEXITCODE -ne 0) { throw "Localization tool build failed." }

$env:JAVA_HOME = $jdkRoot
$env:PATH = (Join-Path $jdkRoot "bin") + [IO.Path]::PathSeparator + $env:PATH
Push-Location $clientRoot
try {
    & $maven -q install:install-file `
        "-Dfile=$openDoJa" `
        "-DgroupId=dev.opendoja" `
        "-DartifactId=opendoja-lpsh" `
        "-Dversion=0.2.5-lpsh" `
        "-Dpackaging=jar" `
        "-DgeneratePom=true"
    if ($LASTEXITCODE -ne 0) { throw "Could not install the clean-room MLD decoder dependency." }
    & $maven -q clean
    if ($LASTEXITCODE -ne 0) { throw "Native clean failed." }
    $generated = Join-Path $clientRoot "target\generated-resources"
    New-Item -ItemType Directory -Force -Path (Join-Path $generated "locales"),(Join-Path $generated "game") |
        Out-Null
    & $java -jar $localizationTool native `
        --catalog $catalog `
        --output (Join-Path $generated ("locales\" + $Locale + ".properties"))
    if ($LASTEXITCODE -ne 0) { throw "Native locale generation failed." }
    Copy-Item -LiteralPath $gameJar -Destination (Join-Path $generated "game\Lost_Planet.jar") -Force
    Copy-Item -LiteralPath $patchedGameJar `
        -Destination (Join-Path $generated "game\Lost_Planet.assets.jar") -Force
    if (-not (Test-Path -LiteralPath $gameSp -PathType Leaf)) {
        $gameSp = $originalGameSp
    }
    Copy-Item -LiteralPath $gameSp -Destination (Join-Path $generated "game\Lost_Planet.sp") -Force
    @"
PackageURL = Lost_Planet.jar
AppSize = $((Get-Item -LiteralPath $gameJar).Length)
AppMainTitle = icon160.gif
AppName = Lost Planet SH
LaunchByApp = deny
TargetDevice = SH03A
AppVer = 1.00.00
AppParam = 10000
DrawArea = 480x854
AppClass = AppMain
SPsize = 92160
UseBrowser = launch
UseNetwork = yes
AppType = FullApp
AppIcon = 48x48.gif,96x96.gif
"@ | Set-Content -LiteralPath (Join-Path $generated "game\Lost_Planet.jam") -Encoding ascii
    & $maven package
    if ($LASTEXITCODE -ne 0) { throw "Native Maven build failed." }
}
finally {
    Pop-Location
}

$shaded = Join-Path $clientRoot "target\lost-planet-native-0.1.0-all.jar"
$toolJar = Join-Path $root "tools\lost-planet-native.jar"
Copy-Item -LiteralPath $shaded -Destination $toolJar -Force
Write-Host "Native client built: $toolJar"

if (-not $SkipPackage) {
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $serverBuild
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $serverExecutable -PathType Leaf)) {
        throw "Direct multiplayer server build failed."
    }
    & (Join-Path $clientRoot "package.ps1") -JdkRoot $jdkRoot
    if ($LASTEXITCODE -ne 0) { throw "Native app-image packaging failed." }
}
