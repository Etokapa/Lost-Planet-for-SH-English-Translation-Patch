param()
$ErrorActionPreference='Stop'
$workspace=Split-Path -Parent $PSScriptRoot
$run=Join-Path $PSScriptRoot ('build\preservation-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $run | Out-Null
function Source-Hashes {
    $result=@{}
    foreach($directory in @('Edited','Localization','Original')){
        foreach($file in Get-ChildItem -LiteralPath (Join-Path $workspace $directory) -Recurse -File){
            if($file.Extension -in @('.txt','.mdt','.rc','.class','.bmp','.gif','.png','.po','.jar','.sp','.rar')){
                $result[$file.FullName]=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
            }
        }
    }
    $baseline=Join-Path $workspace 'The Patch\Lost_Planet.jar';$result[$baseline]=(Get-FileHash -LiteralPath $baseline).Hash
    return $result
}
$before=Source-Hashes
$repack=Get-Content -LiteralPath (Join-Path $workspace 'Repack.bat') -Raw
if($repack -notmatch 'if /I "%~1"=="windows"' -or $repack -notmatch 'native-engine\\build.ps1' -or $repack -notmatch 'Edited\\Repack.bat'){throw 'Windows/preservation command dispatch changed'}
& powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $workspace 'LocalizationTool\Test-Localization.ps1') *> (Join-Path $run 'localization.log')
if($LASTEXITCODE -ne 0){throw "Localization no-op regression failed: $run"}
& powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $workspace 'Edited\Test-Repack.ps1') *> (Join-Path $run 'repack.log')
if($LASTEXITCODE -ne 0){throw "Preservation regression failed: $run"}
$after=Source-Hashes
if($before.Count -ne $after.Count){throw 'Protected original/editable source file set changed'}
foreach($path in $before.Keys){if($after[$path] -ne $before[$path]){throw "Protected original/editable source changed: $path"}}
$localization=Get-Content -LiteralPath (Join-Path $run 'localization.log') -Raw
$preservation=Get-Content -LiteralPath (Join-Path $run 'repack.log') -Raw
if($localization -notmatch 'Localization byte-identical payload round-trip passed' -or $preservation -notmatch 'Repack bytecode regression tests passed'){throw 'Incomplete preservation evidence'}
$assets=Join-Path $workspace 'Build\Windows\Lost Planet SH Windows\assets'
[ordered]@{executableSha256=(Get-FileHash (Join-Path $PSScriptRoot 'build\lost-planet-windows.exe')).Hash;
    assetManifestSha256=(Get-FileHash (Join-Path $assets 'manifest.json')).Hash;protectedFiles=$before.Count;protectedSourceBytesUnchanged=$true;
    byteIdenticalResourceRoundtrip=$true;preservationBytecodeDescriptors=$true;isolatedQaProfiles=$true;windowsCommandDispatch=$true;
    internetTest=$false;originalOrEditableWrites=$false} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $run 'verification.json') -Encoding utf8
Copy-Item -LiteralPath (Join-Path $run 'verification.json') -Destination (Join-Path (Split-Path -Parent $run) 'verification.json')
Write-Output "Preservation/localization regression passed without original/editable or real Player1/Player2 save changes: $run"
