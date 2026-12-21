param([string]$Assets='')
$ErrorActionPreference='Stop'
if(-not $Assets){$Assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'}
$fixture=Join-Path $PSScriptRoot ('build\locale-tests\'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $fixture -Force | Out-Null
$copy=Join-Path $fixture 'assets'
Copy-Item -LiteralPath $Assets -Destination $copy -Recurse
$messages=[ordered]@{
    'GAME START'='ゲーム開始'
    'ONLINE PLAY'='オンライン'
    'OPTIONS'='オプション'
    'HELP'='ヘルプ'
    'EXIT'='終了'
    'Select an area and mission. Complete objectives to unlock the campaign.'='エリアとミッションを選んでください。目標を達成すると次のミッションが開きます。'
    'Campaign'='キャンペーン'
    'Chapter 1'='第1章'
    'Start mission'='開始'
    'Goal: %s'='目標: %s'
    'Settings / Advanced'='設定'
    'Not cleared'='未クリア'
    'Online play and testing: Settings / Advanced.'='オンラインとテストは設定から選択できます。'
}
@{schema=1;locale='ja-fixture';messages=$messages} | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $copy 'native-ui.json') -Encoding utf8
$application=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
foreach($orientation in @('landscape-left','portrait')){
    $resolution=if($orientation -eq 'portrait'){'480x854'}else{'854x480'}
    $data=Join-Path $fixture $orientation
    $arguments=@('--smoke','--smoke-duration=3','--silent','--no-vsync',"--resolution=$resolution","--orientation=$orientation","--assets=$copy","--data=$data","--capture=$data.bmp") | ForEach-Object {'"'+$_+'"'}
    $process=Start-Process -FilePath $application -ArgumentList $arguments -WindowStyle Hidden -Wait -PassThru
    if($process.ExitCode -ne 0){throw "Japanese menu render failed: $orientation"}
    $log=Get-Content -LiteralPath (Join-Path $data 'Player1\engine.log') -Raw
    if($log -notmatch 'UI font: NotoSansCJKjp-Regular.otf' -or $log -notmatch 'SESSION END'){throw 'Bundled Japanese menu font/clean shutdown missing'}
}
@{passed=$true;executableSha256=(Get-FileHash -Algorithm SHA256 -LiteralPath $application).Hash;assetManifestSha256=(Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $Assets 'manifest.json')).Hash;sourceAssetsUntouched=$true;testedUtc=[DateTime]::UtcNow.ToString('O')} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $fixture 'verification.json') -Encoding utf8
Write-Output "Japanese native menu rendered in both layouts with isolated locale assets: $fixture"
