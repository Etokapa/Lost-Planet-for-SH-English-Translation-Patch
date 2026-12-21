param([string]$Assets="")
$ErrorActionPreference="Stop"
if(-not $Assets){$Assets=Join-Path (Split-Path -Parent $PSScriptRoot) 'Build\Windows\Lost Planet SH Windows\assets'}
$exe=Join-Path $PSScriptRoot 'build\lost-planet-windows.exe'
$output=Join-Path $PSScriptRoot 'build\texture-tests'
$manifest=Get-Content (Join-Path $Assets 'manifest.json') -Raw|ConvertFrom-Json
$entry=$manifest.textures|Where-Object key -eq 'stage.jar!/stage1-1_01.bmp'|Select-Object -First 1
if(-not $entry){throw 'Original texture missing'}
Add-Type -AssemblyName System.Drawing
$storageWidth=[int]$entry.logicalWidth*3+1;$storageHeight=[int]$entry.logicalHeight*2+3
$records=@()
foreach($case in 'original','hd','corrupt'){
    $data=Join-Path $output $case;$profile=Join-Path $data 'Player1';$pack=Join-Path $profile 'texture-packs\HD-Test'
    New-Item -ItemType Directory -Force -Path $pack|Out-Null
    $settings=@{windowsSchemaVersion=2;mods=@{enabledTexturePacks=@()}}
    if($case -ne 'original'){
        $settings.mods.enabledTexturePacks=@('HD-Test')
        @{id='HD-Test';name='Generated image validation fixture';replacements=@(@{target=$entry.key;source='replacement.bmp'})}|ConvertTo-Json -Depth 5|Set-Content (Join-Path $pack 'manifest.json') -Encoding UTF8
        $file=Join-Path $pack 'replacement.bmp'
        if($case -eq 'hd'){
            $bitmap=[Drawing.Bitmap]::new($storageWidth,$storageHeight,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
            $graphics=[Drawing.Graphics]::FromImage($bitmap);$graphics.Clear([Drawing.Color]::FromArgb(220,70,35))
            $brush=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(30,190,70))
            for($y=0;$y -lt $storageHeight;$y+=32){for($x=0;$x -lt $storageWidth;$x+=32){if((($x/32+$y/32)%2) -eq 0){$graphics.FillRectangle($brush,$x,$y,32,32)}}}
            $bitmap.Save($file,[Drawing.Imaging.ImageFormat]::Bmp);$brush.Dispose();$graphics.Dispose();$bitmap.Dispose()
        }else{[IO.File]::WriteAllBytes($file,[byte[]](1,2,3))}
    }
    $settings|ConvertTo-Json -Depth 5|Set-Content (Join-Path $profile 'config.json') -Encoding UTF8
    $capture=Join-Path $output ($case+'.bmp')
    $arguments=@('--geometry-check','--weather-check','--no-snow','--silent','--no-vsync','--smoke-duration=2','--fps=60','--resolution=854x480',"--assets=$Assets","--data=$data","--capture=$capture")
    $process=Start-Process -FilePath $exe -ArgumentList ($arguments|ForEach-Object{'"'+$_+'"'}) -WindowStyle Hidden -PassThru
    if(-not $process.WaitForExit(30000)){throw "Texture test timeout: $case"}
    if($process.ExitCode -ne 0){throw "Texture test failed: $case"}
    $log=Get-Content (Join-Path $profile 'engine.log') -Raw
    if($log -notmatch 'SESSION END'){throw 'Texture test did not exit cleanly'}
    if($case -eq 'hd' -and $log -notmatch "Texture replacement: stage.jar!/stage1-1_01.bmp logical=$($entry.logicalWidth)x$($entry.logicalHeight) storage=$($storageWidth)x$($storageHeight)"){throw 'HD texture was not uploaded with separate logical/storage dimensions'}
    if($case -eq 'corrupt' -and $log -notmatch 'Texture replacement skipped:'){throw 'Corrupt replacement was not rejected'}
    $records+=@{case=$case;imageSha256=(Get-FileHash $capture).Hash}
}
$a=[Drawing.Bitmap]::new((Join-Path $output 'original.bmp'));$b=[Drawing.Bitmap]::new((Join-Path $output 'hd.bmp'));$c=[Drawing.Bitmap]::new((Join-Path $output 'corrupt.bmp'))
$changed=0;$fallbackDifferences=0
for($y=0;$y -lt $a.Height;$y++){for($x=0;$x -lt $a.Width;$x++){
    $pixel=$a.GetPixel($x,$y).ToArgb();if($pixel -ne $b.GetPixel($x,$y).ToArgb()){$changed++};if($pixel -ne $c.GetPixel($x,$y).ToArgb()){$fallbackDifferences++}
}}
$a.Dispose();$b.Dispose();$c.Dispose()
if($changed -lt 1000){throw "HD image did not visibly replace the scene texture: $changed pixels"}
if($fallbackDifferences -ne 0){throw "Corrupt replacement did not reproduce original fallback: $fallbackDifferences pixels"}
@{executableSha256=(Get-FileHash $exe).Hash;assetManifestSha256=(Get-FileHash (Join-Path $Assets 'manifest.json')).Hash;cases=$records;changedPixels=$changed;fallbackDifferences=$fallbackDifferences;testedUtc=[DateTime]::UtcNow.ToString('O')}|ConvertTo-Json -Depth 5|Set-Content (Join-Path $output 'verification.json') -Encoding UTF8
Write-Host "HD texture GPU upload/coverage verified: $changed changed pixels; corrupt fallback byte-identical."
