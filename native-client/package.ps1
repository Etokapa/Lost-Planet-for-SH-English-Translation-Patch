param(
    [Parameter(Mandatory = $true)]
    [string]$JdkRoot
)

$ErrorActionPreference = "Stop"
$clientRoot = $PSScriptRoot
$root = Split-Path -Parent $clientRoot
$jpackage = Join-Path $JdkRoot "bin\jpackage.exe"
$jar = Join-Path $clientRoot "target\lost-planet-native-0.1.0-all.jar"
$server = Join-Path $root "tools\lpsh-server.exe"
$input = Join-Path $clientRoot "target\package-input"
$destination = Join-Path $root "Build\Native"
$staging = Join-Path $destination ("staging-" + [Guid]::NewGuid().ToString("N"))
$legacyTextJavaOption = "-Dfile.encoding=windows-31j"

New-Item -ItemType Directory -Force -Path $input,$destination,$staging | Out-Null
Copy-Item -LiteralPath $jar -Destination (Join-Path $input "lost-planet-native.jar") -Force
if (-not (Test-Path -LiteralPath $server -PathType Leaf)) {
    throw "Direct multiplayer server is missing: $server"
}
Copy-Item -LiteralPath $server -Destination (Join-Path $input "lpsh-server.exe") -Force
$packageDestination = $staging
$arguments = @(
    "--type", "app-image",
    "--name", "Lost Planet SH",
    "--app-version", "0.1.0",
    "--vendor", "Lost Planet SH Preservation Project",
    "--input", $input,
    "--dest", $packageDestination,
    "--main-jar", "lost-planet-native.jar",
    "--main-class", "lpsh.nativeclient.settings.SettingsMain",
    "--java-options", "--enable-native-access=ALL-UNNAMED",
    "--java-options", $legacyTextJavaOption,
    "--java-options", "-Xms64m",
    "--java-options", "-Xmx4096m"
)
& $jpackage @arguments
if ($LASTEXITCODE -ne 0) {
    throw "jpackage failed."
}
$stagedImage = Join-Path $staging "Lost Planet SH"
$finalImage = Join-Path $destination "Lost Planet SH"
$resolvedFinal = [System.IO.Path]::GetFullPath($finalImage)
$resolvedDestination = [System.IO.Path]::GetFullPath($destination).TrimEnd('\') + '\'
if (-not $resolvedFinal.StartsWith($resolvedDestination, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Unsafe app-image output path."
}
if (Test-Path -LiteralPath $resolvedFinal) {
    Remove-Item -LiteralPath $resolvedFinal -Recurse -Force
}
$installed = $false
for ($attempt = 0; $attempt -lt 10; $attempt++) {
    try {
        Move-Item -LiteralPath $stagedImage -Destination $finalImage -ErrorAction Stop
        $installed = $true
        break
    }
    catch {
        # Windows scanners can briefly retain handles after jpackage exits.
        if ($attempt -eq 9) { throw }
        Start-Sleep -Milliseconds 500
    }
}
if (-not $installed) { throw "Could not install the native app image." }
Remove-Item -LiteralPath $staging -Recurse -Force
$launcherConfigs = Get-ChildItem -LiteralPath (Join-Path $finalImage "app") `
    -Filter "*.cfg" -File
foreach ($launcherConfig in $launcherConfigs) {
    if (-not (Select-String -LiteralPath $launcherConfig.FullName `
            -SimpleMatch "java-options=$legacyTextJavaOption" -Quiet)) {
        throw "Native launcher is missing the CP932 option: $($launcherConfig.FullName)"
    }
}
Write-Host "Native package created in $destination"
& (Join-Path $clientRoot "package-test-zip.ps1")
if ($LASTEXITCODE -ne 0) {
    throw "Internal test ZIP creation failed."
}
