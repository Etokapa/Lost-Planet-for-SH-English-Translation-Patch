param(
    [string]$Destination = ""
)

$ErrorActionPreference = "Stop"
$projectRoot = $PSScriptRoot
$workspaceRoot = Split-Path -Parent $projectRoot
if ([string]::IsNullOrWhiteSpace($Destination)) {
    $Destination = Join-Path $workspaceRoot "tools\opendoja-lpsh-0.2.5.jar"
}

$jdk = Join-Path $workspaceRoot "tools\jdk-26"
$java = Join-Path $jdk "bin\java.exe"
if (-not (Test-Path -LiteralPath $java -PathType Leaf)) {
    throw "JDK not found: $jdk"
}

$mavenVersion = "3.9.11"
$cacheRoot = Join-Path ([Environment]::GetFolderPath("LocalApplicationData")) "LostPlanetSH\build-tools"
$mavenRoot = Join-Path $cacheRoot "apache-maven-$mavenVersion"
$maven = Join-Path $mavenRoot "bin\mvn.cmd"
if (-not (Test-Path -LiteralPath $maven -PathType Leaf)) {
    New-Item -ItemType Directory -Path $cacheRoot -Force | Out-Null
    $archive = Join-Path $cacheRoot "apache-maven-$mavenVersion-bin.zip"
    Invoke-WebRequest `
        -UseBasicParsing `
        -Uri "https://archive.apache.org/dist/maven/maven-3/$mavenVersion/binaries/apache-maven-$mavenVersion-bin.zip" `
        -OutFile $archive
    Expand-Archive -LiteralPath $archive -DestinationPath $cacheRoot -Force
}

$previousJavaHome = $env:JAVA_HOME
$previousPath = $env:Path
try {
    $env:JAVA_HOME = $jdk
    $env:Path = (Join-Path $jdk "bin") + ";" + $env:Path
    Push-Location $projectRoot
    try {
        & $maven -q -DskipTests package
        if ($LASTEXITCODE -ne 0) {
            throw "OpenDoJa Maven build failed with exit code $LASTEXITCODE."
        }
    }
    finally {
        Pop-Location
    }
}
finally {
    $env:JAVA_HOME = $previousJavaHome
    $env:Path = $previousPath
}

$artifact = Join-Path $projectRoot "target\opendoja-0.2.5.jar"
if (-not (Test-Path -LiteralPath $artifact -PathType Leaf)) {
    throw "OpenDoJa artifact was not produced: $artifact"
}
& $java "-Djava.awt.headless=true" -cp $artifact opendoja.probes.Sh03aFontProfileProbe
if ($LASTEXITCODE -ne 0) {
    throw "OpenDoJa SH-03A font regression probe failed."
}
& $java "-Djava.awt.headless=true" -cp $artifact opendoja.probes.UiIndexedTextureColorKeyProbe
if ($LASTEXITCODE -ne 0) {
    throw "OpenDoJa indexed 3D texture color-key regression probe failed."
}
& $java "-Djava.awt.headless=true" -cp $artifact opendoja.probes.LpshTestingPropertyForwardingProbe
if ($LASTEXITCODE -ne 0) {
    throw "OpenDoJa Lost Planet testing-property forwarding probe failed."
}
& $java "-Djava.awt.headless=true" -cp $artifact opendoja.probes.DesktopHttpConnectionProbe
if ($LASTEXITCODE -ne 0) {
    throw "OpenDoJa direct matchmaking regression probe failed."
}
Copy-Item -LiteralPath $artifact -Destination $Destination -Force
Write-Host "Pinned OpenDoJa built: $Destination"
