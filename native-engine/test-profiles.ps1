param([string]$Assets='',[switch]$Tabs)
$ErrorActionPreference='Stop'
if(-not $Assets){$Assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'}
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$category=if($Tabs){'profile-tab-tests'}else{'profile-tests'}
$directory=Join-Path $PSScriptRoot ('build\'+$category+'\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $directory | Out-Null
if($Tabs){
    foreach($number in @(1,2)){
        $profile=New-Item -ItemType Directory -Path (Join-Path $directory "Player$number")
        @{windowsSchemaVersion=3;playerId="P${number}TABCHECK0$number";unknown=111*$number;
            display=@{width=854;height=480;fullscreen=$false;orientation='landscape-left';fps=60;vsync=$false;msaa=0;renderScale=1;fieldOfView=$(if($number -eq 1){56}else{78})};
            windowsInput=@{device='keyboard';controlScheme=$(if($number -eq 1){'A'}else{'B'})}}|ConvertTo-Json -Depth 6|
            Set-Content (Join-Path $profile.FullName 'config.json') -Encoding utf8
    }
    $digest=(Get-FileHash $application).Hash
    $arguments=@('--profile-tabs-check','--silent','--no-vsync','--fps=60','--msaa=0','--render-scale=1',
        ('"--assets='+$Assets+'"'),('"--data='+$directory+'"'),('"--capture='+$directory+'\tabs.bmp"'))
    $process=Start-Process $application -ArgumentList $arguments -WindowStyle Hidden -PassThru
    if(-not $process.WaitForExit(20000)){Stop-Process -Id $process.Id;throw 'Owned profile-tab fixture timed out'}
    if($process.ExitCode -ne 0){Get-Content (Join-Path $directory 'Player1\engine.log') -Tail 8;throw 'Actual profile-tab/save fixture failed'}
    $report=Get-Content (Join-Path $directory 'Player1\profile-tabs-verification.json') -Raw|ConvertFrom-Json
    if(-not $report.passed -or $report.tabClicks -ne 4 -or $report.saveClicks -ne 2 -or $report.engineSha256 -ne $digest){throw 'Profile tab input/identity evidence failed'}
    foreach($number in @(1,2)){
        $saved=Get-Content (Join-Path $directory "Player$number\config.json") -Raw|ConvertFrom-Json
        if($saved.unknown -ne 111*$number -or $saved.playerId -ne "P${number}TABCHECK0$number" -or $saved.display.fullscreen -or
            $saved.display.fieldOfView -ne $(if($number -eq 1){58}else{80}) -or $saved.windowsInput.controlScheme -ne $(if($number -eq 1){'A'}else{'B'})){throw 'Profile tabs mixed settings, identity or unknown fields'}
    }
    if((Get-FileHash $application).Hash -ne $digest){throw 'Application changed during profile-tab check'}
    [ordered]@{passed=$true;executableSha256=$digest;assetManifestSha256=(Get-FileHash (Join-Path $Assets 'manifest.json')).Hash;
        actualTabClicks=4;actualSaveClicks=2;independentSettings=$true;unknownFieldsPreserved=$true;windowedOnly=$true;desktopPointerMoved=$false;fieldSetup='Two synthetic known-ID profiles; FOV edits are supplied by the fixture, saved through actual buttons and reloaded through actual tabs'}|
        ConvertTo-Json|Set-Content (Join-Path $directory 'verification.json') -Encoding utf8
    Copy-Item (Join-Path $directory 'verification.json') (Join-Path $PSScriptRoot 'build\profile-tab-tests\verification.json')
    Write-Output "Actual Player1/Player2 tab/save/reload and independent settings passed: $directory"
    return
}
& (Join-Path $PSScriptRoot 'build\profile_tests.exe') --fixture $directory
if($LASTEXITCODE -ne 0){throw 'Profile fixture creation failed'}
$hash=(Get-FileHash -LiteralPath $application).Hash
$expected=Get-Content -LiteralPath (Join-Path $directory 'expected.json') -Raw | ConvertFrom-Json
foreach($profile in @('Player1','Player2','Player1')){
    $arguments=@('--startup-check','--silent','--no-vsync',"--profile=$profile","--data=$(Join-Path $directory 'native')","--assets=$Assets")
    $start=[Diagnostics.ProcessStartInfo]::new($application, (($arguments | ForEach-Object {'"'+$_+'"'}) -join ' '))
    $start.UseShellExecute=$false;$start.CreateNoWindow=$true;$start.WindowStyle=[Diagnostics.ProcessWindowStyle]::Hidden
    # Only the exact child sees this synthetic legacy AppData tree.
    $start.EnvironmentVariables['APPDATA']=Join-Path $directory 'legacy'
    $child=[Diagnostics.Process]::Start($start)
    try{if(-not $child.WaitForExit(20000)){throw "Profile startup timed out: $profile"};if($child.ExitCode -ne 0){throw "Profile startup failed: $profile"}}
    finally{if(-not $child.HasExited){Stop-Process -Id $child.Id -ErrorAction SilentlyContinue}}
    $folder=Join-Path $directory "native\$profile"
    $config=Get-Content -LiteralPath (Join-Path $folder 'config.json') -Raw | ConvertFrom-Json
    $progress=Get-Content -LiteralPath (Join-Path $folder 'progress.json') -Raw | ConvertFrom-Json
    $original=Join-Path $directory "legacy\LostPlanetSH\native-runtime\$profile\sp\Lost_Planet.sp"
    if($config.playerId -notmatch '^[A-Za-z0-9]{12}$' -or $config.display.fullscreen -or $progress.importVersion -ne 1 -or $progress.sourceSaveSha256 -ne $expected.$profile){throw 'Actual startup failed profile import/identity/windowed validation'}
    if((Get-FileHash -LiteralPath $original).Hash.ToLowerInvariant() -ne $expected.$profile -or (Get-FileHash -LiteralPath (Join-Path $folder 'original-save.sp')).Hash.ToLowerInvariant() -ne $expected.$profile){throw 'Actual startup changed original/snapshot bytes'}
    $log=Get-Content -LiteralPath (Join-Path $folder 'engine.log') -Raw
    if($log -notmatch 'SESSION END' -or $log -notmatch 'BOOT profile='){throw 'Profile startup did not exit cleanly'}
}
$one=Get-Content -LiteralPath (Join-Path $directory 'native\Player1\config.json') -Raw | ConvertFrom-Json
$two=Get-Content -LiteralPath (Join-Path $directory 'native\Player2\config.json') -Raw | ConvertFrom-Json
if($one.playerId -eq $two.playerId -or $one.unknown -ne 123 -or $two.unknown -ne 456 -or $one.display.orientation -ne 'portrait'){throw 'Actual profile isolation or settings preservation failed'}
if((Get-FileHash -LiteralPath $application).Hash -ne $hash){throw 'Profile executable changed during verification'}
$summary=Join-Path $PSScriptRoot 'build\profile-tests\verification.json'
@{executableSha256=$hash;assetManifestSha256=(Get-FileHash -LiteralPath (Join-Path $Assets 'manifest.json')).Hash;testedUtc=[DateTime]::UtcNow.ToString('O');
    actualApplicationStarts=3;rawAndWrappedSave=$true;independentIdentities=$true;sourceBytesPreserved=$true;unknownFieldsPreserved=$true;windowedOnly=$true;internetTest=$false} |
    ConvertTo-Json | Set-Content -LiteralPath $summary -Encoding utf8
Write-Output "Actual two-profile startup/import, independent IDs, restart and original-byte preservation passed: $directory"
