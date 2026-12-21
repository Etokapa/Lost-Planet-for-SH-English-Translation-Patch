param([ValidatePattern('^[A-Za-z]{2,3}(?:-[A-Za-z0-9]{2,8})*$')][string]$Locale='en-US',[Parameter(Mandatory=$true)][string]$OriginalGame,[Parameter(Mandatory=$true)][string]$Output)
$ErrorActionPreference='Stop'
$workspace=Split-Path -Parent $PSScriptRoot
$jdk=Join-Path $env:LOCALAPPDATA 'LostPlanetSH\build-tools\jdk-25'
$java=Join-Path $jdk 'bin\java.exe'
$javac=Join-Path $jdk 'bin\javac.exe'
$converterDependencies=Join-Path $workspace 'tools\lost-planet-native.jar'
$localization=Join-Path $workspace 'tools\lpsh-localization-tool.jar'
$catalog=Join-Path $workspace "Localization\$Locale.po"
$baseline=Join-Path $workspace 'The Patch\Lost_Planet.jar'
$original=Join-Path $OriginalGame 'bin\Lost_Planet.jar'
foreach($inputPath in @($java,$javac,$converterDependencies,$localization,$catalog,$baseline,$original)){
    if(-not (Test-Path -LiteralPath $inputPath -PathType Leaf)){throw "Required build-only input missing: $inputPath"}
}
$buildRoot=Join-Path $PSScriptRoot 'build'
$classes=Join-Path $buildRoot 'asset-classes'
New-Item -ItemType Directory -Force -Path $classes | Out-Null
& $javac --release 25 -encoding UTF-8 -cp $converterDependencies -d $classes (Join-Path $workspace 'native-client\src\main\java\lpsh\nativeclient\assets\WindowsAssetCompiler.java')
if($LASTEXITCODE -ne 0){throw 'Build-only asset converter compilation failed'}
$bundle=Join-Path $buildRoot "assets-$Locale.properties"
# This command emits UTF-8 without the preservation compiler's CP932 checks.
& $java -jar $localization native --catalog $catalog --output $bundle
if($LASTEXITCODE -ne 0){throw 'Native UTF-8 game catalog generation failed'}
$outputPath=[IO.Path]::GetFullPath($Output)
$allowed=[IO.Path]::GetFullPath((Join-Path $workspace 'Build\Windows'))+[IO.Path]::DirectorySeparatorChar
if(-not $outputPath.StartsWith($allowed,[StringComparison]::OrdinalIgnoreCase)){throw 'Asset output must stay inside Build\Windows'}
$staged=Join-Path $buildRoot ('assets-staging-'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $staged | Out-Null
& $java '-Dfile.encoding=windows-31j' -cp ($classes+[IO.Path]::PathSeparator+$converterDependencies) lpsh.nativeclient.assets.WindowsAssetCompiler $baseline (Join-Path $workspace 'Edited') $staged $original $bundle
if($LASTEXITCODE -ne 0){throw "Asset conversion failed; existing output preserved. Staging: $staged"}
if(-not (Test-Path -LiteralPath (Join-Path $staged 'manifest.json'))){throw 'Asset converter did not produce its manifest'}
$verifier=Join-Path $buildRoot 'mission_tests.exe'
if(Test-Path -LiteralPath $verifier){& $verifier $staged;if($LASTEXITCODE -ne 0){throw 'Staged asset validation failed; existing output preserved'}}
$destinationParent=Split-Path -Parent $outputPath
New-Item -ItemType Directory -Force -Path $destinationParent | Out-Null
if(Test-Path -LiteralPath $outputPath){
    $backup=Join-Path (Join-Path $workspace 'Build\Windows') ('assets-backup-'+[Guid]::NewGuid().ToString('N'))
    Move-Item -LiteralPath $outputPath -Destination $backup
    Write-Host "Previous generated assets retained: $backup"
}
Move-Item -LiteralPath $staged -Destination $outputPath
Write-Host "Native assets built without repacking or launching OpenDoJa: $outputPath"
