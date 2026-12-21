param([string]$Assets = "", [switch]$Capture)
$ErrorActionPreference = "Stop"
$engineRoot = $PSScriptRoot
$workspace = Split-Path -Parent $engineRoot
if (-not $Assets) { $Assets = Join-Path $workspace "Build\Windows\Lost Planet SH Windows\assets" }
$exe = Join-Path $engineRoot "build\lost-planet-windows.exe"
$diagnostics = Join-Path $engineRoot "build\runtime-tests"
$weatherPixels = $null
New-Item -ItemType Directory -Force -Path $diagnostics | Out-Null
$cases = @(
    @{ Name="campaign-menu-landscape"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="menu" },
    @{ Name="campaign-menu-portrait"; Fps="30"; Size="480x854"; Orientation="portrait"; Mode="menu" },
    @{ Name="landscape-30"; Fps="30"; Size="854x480"; Orientation="landscape-left" },
    @{ Name="landscape-60"; Fps="60"; Size="1280x720"; Orientation="landscape-left" },
    @{ Name="portrait-60"; Fps="60"; Size="480x854"; Orientation="portrait" },
    @{ Name="landscape-right-uncapped"; Fps="uncapped"; Size="1920x1080"; Orientation="landscape-right" },
    @{ Name="building-topology"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="geometry" },
    @{ Name="mission-boundary"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="boundary" },
    @{ Name="weather-reference"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="weather"; NoSnow=$true },
    @{ Name="weather-original"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="weather" },
    @{ Name="world-effects"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="effects" },
    @{ Name="moving-reload-landscape"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="reload" },
    @{ Name="moving-reload-portrait"; Fps="30"; Size="480x854"; Orientation="portrait"; Mode="reload" },
    @{ Name="combat-landscape"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="combat" },
    @{ Name="combat-portrait"; Fps="30"; Size="480x854"; Orientation="portrait"; Mode="combat" },
    @{ Name="mission2-landscape"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="posts" },
    @{ Name="mission2-portrait"; Fps="30"; Size="480x854"; Orientation="portrait"; Mode="posts" },
    @{ Name="grenade-animation"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="grenade" },
    @{ Name="anchor-landscape"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="anchor" },
    @{ Name="anchor-portrait"; Fps="30"; Size="480x854"; Orientation="portrait"; Mode="anchor" },
    @{ Name="original-weapon-pickup"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="equipment" },
    @{ Name="original-vital-suit"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="vehicle" },
    @{ Name="mission3-generators"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="chapter"; Mission=3 },
    @{ Name="mission4-boss"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="chapter"; Mission=4 },
    @{ Name="mission4-portrait"; Fps="30"; Size="480x854"; Orientation="portrait"; Mode="chapter"; Mission=4 },
    @{ Name="coop-revive-landscape"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="revive" },
    @{ Name="coop-revive-portrait"; Fps="30"; Size="480x854"; Orientation="portrait"; Mode="revive" },
    @{ Name="audio-loop-combat"; Fps="60"; Size="854x480"; Orientation="landscape-left"; Mode="audio" }
)
foreach ($case in $cases) {
    $testData = Join-Path $diagnostics $case.Name
    $mode = if ($case.Mode -eq "geometry") { "--geometry-check" } elseif ($case.Mode -eq "boundary") { "--boundary-check" } elseif ($case.Mode -eq "reload") { "--reload-check" } elseif ($case.Mode -eq "weather") { "--weather-check" } elseif ($case.Mode -eq "effects") { "--effects-check" } elseif ($case.Mode -eq "posts") { "--mission2-smoke" } elseif ($case.Mode -eq "grenade") { "--grenade-check" } elseif ($case.Mode -eq "chapter") { "--chapter-smoke" } elseif ($case.Mode -in @("combat","audio")) { "--combat-smoke" } else { "--scene-smoke" }
    $seconds = if ($case.Mode -eq "audio") {35} elseif ($case.Mode -eq "posts") {15} elseif ($case.Mode -eq "chapter") {14} elseif ($case.Mode -eq "combat") {12} else {5}
    if ($case.Mode -eq "equipment") { $mode = "--equipment-check" }
    if ($case.Mode -eq "vehicle") { $mode = "--vehicle-check" }
    if ($case.Mode -eq "menu") { $mode = "--smoke" }
    if ($case.Mode -eq "revive") { $mode = "--coop-revive-check" }
    if ($case.Mode -eq "anchor") { $mode = "--anchor-check" }
    $arguments = @($mode, "--smoke-duration=$seconds", "--no-vsync", "--assets=$Assets", "--data=$testData",
        "--fps=$($case.Fps)", "--resolution=$($case.Size)", "--orientation=$($case.Orientation)")
    if ($case.Mode -eq "audio") { $arguments += "--audio-smoke" }
    if ($case.Mission) { $arguments += "--mission$($case.Mission)" }
    if ($case.NoSnow) { $arguments += "--no-snow" }
    if ($Capture -and $case.Mode -in @("combat","audio","posts")) { $arguments += "--capture-results" }
    if ($Capture) { $arguments += "--capture=$(Join-Path $diagnostics ($case.Name + '.bmp'))" }
    $quoted = $arguments | ForEach-Object { '"' + $_ + '"' }
    if ($case.Mode -eq "audio") {
        $start = [Diagnostics.ProcessStartInfo]::new($exe, ($quoted -join ' '))
        $start.UseShellExecute=$false; $start.CreateNoWindow=$true; $start.WindowStyle=[Diagnostics.ProcessWindowStyle]::Hidden
        $start.EnvironmentVariables['SDL_AUDIODRIVER']='dummy'
        $process=[Diagnostics.Process]::Start($start); $process.WaitForExit()
    } else {
        $process = Start-Process -FilePath $exe -ArgumentList $quoted -WindowStyle Hidden -Wait -PassThru
    }
    if ($process.ExitCode -ne 0) { throw "Scene runtime test failed: $($case.Name)" }
    $log = Join-Path $testData "Player1\engine.log"
    if (-not (Select-String -LiteralPath $log -SimpleMatch "SESSION END" -Quiet)) {
        throw "Scene did not exit cleanly: $($case.Name)"
    }
    $text = Get-Content -LiteralPath $log -Raw
    # Weather comparison deliberately freezes the simulation at one timestamp.
    # Its paused clock discards stalled wall time by design; test actual drawing
    # throughput here instead of incorrectly calling it active simulation Hz.
    $measurement=if($case.Mode -eq 'weather'){'measuredFPS'}else{'clockHz'}
    $rate = [regex]::Match($text, ($measurement+'=([\d.]+)'))
    if (-not $rate.Success -or [double]::Parse($rate.Groups[1].Value, [Globalization.CultureInfo]::InvariantCulture) -lt 29) {
        throw "$measurement below 29: $($case.Name)"
    }
    Write-Host $case.Name
    Get-Content -LiteralPath $log
}
if ($Capture) {
    if (-not ('LpshWeatherPixels' -as [type])) { Add-Type -TypeDefinition @'
public static class LpshWeatherPixels {
    public static int[] Compare(string original, string snowfall) {
        var a=System.IO.File.ReadAllBytes(original);var b=System.IO.File.ReadAllBytes(snowfall);
        int width=System.BitConverter.ToInt32(a,18),height=System.Math.Abs(System.BitConverter.ToInt32(a,22));
        int bits=System.BitConverter.ToUInt16(a,28), bytes=bits/8;
        if(a[0]!=66 || a[1]!=77 || b[0]!=66 || b[1]!=77 || (bits!=24 && bits!=32) ||
            width!=System.BitConverter.ToInt32(b,18) || height!=System.Math.Abs(System.BitConverter.ToInt32(b,22)) || bits!=System.BitConverter.ToUInt16(b,28))
            throw new System.Exception("Capture BMP formats differ");
        int stride=(width*bytes+3)&~3, offsetA=System.BitConverter.ToInt32(a,10),offsetB=System.BitConverter.ToInt32(b,10);
        int brighter=0,darker=0;
        for(int y=0;y<height;y++) for(int x=0;x<width;x++) {
            int p=offsetA+y*stride+x*bytes,q=offsetB+y*stride+x*bytes;
            int delta=b[q]+b[q+1]+b[q+2]-a[p]-a[p+1]-a[p+2];
            if(delta>3)brighter++;if(delta < -3)darker++;
        }
        return new int[]{brighter,darker};
    }
}
'@
    }
    $pixels=[LpshWeatherPixels]::Compare((Join-Path $diagnostics 'weather-reference.bmp'),(Join-Path $diagnostics 'weather-original.bmp'))
    if ($pixels[0] -lt 100 -or $pixels[1] -ne 0) { throw "Snow additive blend regression: brighter=$($pixels[0]), darker=$($pixels[1])" }
    "Snow additive pixels: brighter=$($pixels[0]), darker=$($pixels[1])" | Tee-Object -FilePath (Join-Path $diagnostics 'weather-verification.txt')
    $weatherPixels = @{ brighter=$pixels[0]; darker=$pixels[1] }
}
Write-Host "Snow/effects, split-body reload, handedness, topology, boundary, combat, results and audio-loop checks passed. Diagnostic logs: $diagnostics"
@{ executableSha256=(Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash;
   assetManifestSha256=(Get-FileHash -LiteralPath (Join-Path $Assets 'manifest.json') -Algorithm SHA256).Hash;
   testedUtc=[DateTime]::UtcNow.ToString("O"); cases=@($cases | ForEach-Object { $_.Name }); weatherPixels=$weatherPixels } |
    ConvertTo-Json | Set-Content -LiteralPath (Join-Path $diagnostics "verification.json") -Encoding UTF8
