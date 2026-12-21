param([Parameter(Mandatory=$true)][string]$Archive,[switch]$FilesOnly)
$ErrorActionPreference='Stop'
$archivePath=(Resolve-Path -LiteralPath $Archive).Path
$testRoot=Join-Path $PSScriptRoot ('build\package-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $testRoot -Force | Out-Null
Expand-Archive -LiteralPath $archivePath -DestinationPath $testRoot
$package=Join-Path $testRoot 'Lost Planet SH Windows'
$identity=Get-Content -LiteralPath (Join-Path $package 'build.json') -Raw | ConvertFrom-Json
$files=@{
    'lost-planet-windows.exe'=$identity.executableSha256
    'lpsh-server.exe'=$identity.serverSha256
    'assets\manifest.json'=$identity.assetManifestSha256
    'assets\native-ui.json'=$identity.nativeUiSha256
    'assets\native-game-translations.json'=$identity.nativeTextSha256
    'fonts\NotoSansCJKjp-Regular.otf'=$identity.fontSha256
}
if($identity.originalLogicSha256){$files['original-logic-verification.json']=$identity.originalLogicSha256}
if($identity.verificationFiles){foreach($item in $identity.verificationFiles.PSObject.Properties){
    if($item.Name -notmatch '^[a-z0-9-]+-verification\.json$'){throw 'Invalid packaged verification filename'}
    $files[$item.Name]=$item.Value
}}
foreach($file in $files.GetEnumerator()){
    if((Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $package $file.Key)).Hash -ne $file.Value){throw "Packaged identity mismatch: $($file.Key)"}
}
foreach($required in @('INTERNAL-TEST.txt','licenses\NotoSansCJK-OFL.txt','licenses\server')){
    if(-not(Test-Path -LiteralPath (Join-Path $package $required))){throw "Missing distribution file: $required"}
}
if(Get-ChildItem -LiteralPath $package -Recurse -File | Where-Object {$_.Extension -in @('.jar','.msi') -or $_.Name -in @('java.exe','javaw.exe','star.exe')}){
    throw 'Distribution unexpectedly includes a JVM, phone executable, JAR or MSI'
}
# No --assets override: the extracted EXE must resolve its own bundled resources.
if($identity.binaryVersionReport){
    $versionFile=Join-Path $testRoot 'binary-versions.json'
    $versionProcess=Start-Process -FilePath (Join-Path $package 'lost-planet-windows.exe') -ArgumentList ('"--version-report='+$versionFile+'"') -WorkingDirectory $testRoot -WindowStyle Hidden -Wait -PassThru
    if($versionProcess.ExitCode -ne 0 -or -not(Test-Path -LiteralPath $versionFile)){throw 'Extracted application version report failed'}
    $versions=Get-Content -LiteralPath $versionFile -Raw | ConvertFrom-Json
    foreach($name in @('nativeStateVersion','nativeProtocolVersion','windowsConfigVersion')){if($identity.$name -ne $versions.$name){throw "Packaged binary/version identity mismatch: $name"}}
    if($identity.buildRevision -and $identity.buildRevision -ne $versions.buildRevision){throw 'Packaged build revision differs from the executable'}
}
if(!$FilesOnly){
    $data=Join-Path $testRoot 'isolated-profiles'
    $arguments=@('--smoke','--smoke-duration=3','--silent','--no-vsync',('"--data='+$data+'"'))
    $process=Start-Process -FilePath (Join-Path $package 'lost-planet-windows.exe') -ArgumentList $arguments -WorkingDirectory $testRoot -WindowStyle Hidden -Wait -PassThru
    if($process.ExitCode -ne 0){throw "Clean extracted application failed: $($process.ExitCode)"}
    $log=Get-Content -LiteralPath (Join-Path $data 'Player1\engine.log') -Raw
    if($log -notmatch 'SESSION END'){throw 'Clean extracted application did not shut down cleanly'}
}
$report=[ordered]@{archiveSha256=(Get-FileHash -Algorithm SHA256 -LiteralPath $archivePath).Hash;executableSha256=$identity.executableSha256;passed=$true;bundledAssets=$true;packagedRuntime='C++';gameLaunched=(!$FilesOnly);testedUtc=[DateTime]::UtcNow.ToString('O')}
$report | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $testRoot 'verification.json') -Encoding UTF8
if($FilesOnly){Write-Output "Extracted ZIP identity passed without opening the game: $testRoot"}
else{Write-Output "Clean extracted ZIP launch and package identity passed: $testRoot"}
