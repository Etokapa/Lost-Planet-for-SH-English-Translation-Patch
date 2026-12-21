$ErrorActionPreference = 'Stop'
$expectedHash = 'ACE0AE3C6AF32CF4FC6760FB7F3D409A6C1D48A94E40014C49A850D2950A210F'
$remembered = Join-Path $PSScriptRoot 'OpenDoJa-path.txt'
$localEmulator = Join-Path $PSScriptRoot 'OpenDoJa.jar'
$java = Join-Path $PSScriptRoot 'emulator-runtime/bin/java.exe'
$jam = Join-Path $PSScriptRoot 'bin/Lost_Planet.jam'
try {
    foreach ($required in $java,$jam) {
        if (!(Test-Path -LiteralPath $required -PathType Leaf)) { throw "Missing $required. Keep the full OpenDoJa output folder together." }
    }
    $emulator = $null
    if (Test-Path -LiteralPath $localEmulator -PathType Leaf) {
        $emulator = $localEmulator
    } elseif (Test-Path -LiteralPath $remembered -PathType Leaf) {
        $saved = [IO.File]::ReadAllText($remembered).Trim()
        if ($saved -and (Test-Path -LiteralPath $saved -PathType Leaf)) { $emulator = $saved }
    }
    $picked = !$emulator
    if ($picked) {
        [void][Reflection.Assembly]::Load('System.Windows.Forms, Version=4.0.0.0, Culture=neutral, PublicKeyToken=b77a5c561934e089')
        $dialog = [Windows.Forms.OpenFileDialog]::new()
        try {
            $dialog.Title = 'Select the OpenDoJa v0.2.6 release JAR (not the game JAR)'
            $dialog.Filter = 'Java archive (*.jar)|*.jar'
            $dialog.RestoreDirectory = $true
            if ($dialog.ShowDialog() -ne [Windows.Forms.DialogResult]::OK) { exit 0 }
            $emulator = $dialog.FileName
        } finally { $dialog.Dispose() }
    }
    $sha = [Security.Cryptography.SHA256]::Create()
    $stream = [IO.File]::OpenRead($emulator)
    try { $actualHash = [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-', '') }
    finally { $stream.Dispose(); $sha.Dispose() }
    if ($actualHash -ne $expectedHash) {
        throw 'Select the official OpenDoJa v0.2.6 release JAR. If you saved a different JAR, remove OpenDoJa-path.txt or replace the OpenDoJa.jar beside Play.cmd.'
    }
    if ($picked) { [IO.File]::WriteAllText($remembered, $emulator) }
    Set-Location -LiteralPath $PSScriptRoot
    & $java -jar $emulator --run-jam $jam
    if ($LASTEXITCODE -ne 0) { throw "OpenDoJa exited with code $LASTEXITCODE." }
} catch {
    [Console]::Error.WriteLine($_.Exception.Message)
    exit 1
}
