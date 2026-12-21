#Requires -Version 7.2
param([string]$Build, [string]$Output)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (!$Build) { $Build = Join-Path $root 'Build/Windows/Lost Planet SH Windows' }
if (!$Output) { $Output = $root }
$Build = (Resolve-Path -LiteralPath $Build).Path
$Output = (Resolve-Path -LiteralPath $Output).Path
$originals = Join-Path $Output 'Original Textures'
$pack = Join-Path $Output 'Upscaled Textures'
$zip = Join-Path $Output 'Upscaled Textures.zip'
foreach ($path in $originals, $pack, $zip) {
    if (Test-Path -LiteralPath $path) { throw "Will not overwrite: $path" }
}

# The Windows assets are raw straight RGBA. Encode those bytes directly,
# without premultiplication, color conversion, or interpolation.
Add-Type -TypeDefinition @'
using System;
using System.Buffers.Binary;
using System.IO;
using System.IO.Compression;
using System.Text;

public static class LostPlanetTexturePng {
    private static readonly uint[] Crc = BuildCrc();
    private static uint[] BuildCrc() {
        var table = new uint[256];
        for (uint i = 0; i < table.Length; i++) {
            uint n = i;
            for (int bit = 0; bit < 8; bit++) n = (n >> 1) ^ ((n & 1) != 0 ? 0xedb88320u : 0);
            table[i] = n;
        }
        return table;
    }
    private static void WriteInt(Stream file, uint value) {
        Span<byte> bytes = stackalloc byte[4];
        BinaryPrimitives.WriteUInt32BigEndian(bytes, value);
        file.Write(bytes);
    }
    private static void Chunk(Stream file, string type, byte[] bytes) {
        byte[] name = Encoding.ASCII.GetBytes(type);
        uint crc = 0xffffffffu;
        WriteInt(file, (uint)bytes.Length);
        file.Write(name);
        file.Write(bytes);
        foreach (byte b in name) crc = (crc >> 8) ^ Crc[(crc ^ b) & 255];
        foreach (byte b in bytes) crc = (crc >> 8) ^ Crc[(crc ^ b) & 255];
        WriteInt(file, ~crc);
    }
    public static void Write(string path, byte[] source, int width, int height, int scale) {
        if (width <= 0 || height <= 0 || checked(width * height * 4) != source.Length)
            throw new InvalidDataException("Invalid straight RGBA: " + path);
        int outWidth = checked(width * scale), outHeight = checked(height * scale);
        var header = new byte[13];
        BinaryPrimitives.WriteInt32BigEndian(header.AsSpan(0,4), outWidth);
        BinaryPrimitives.WriteInt32BigEndian(header.AsSpan(4,4), outHeight);
        header[8] = 8; header[9] = 6; // 8-bit RGBA
        using var compressed = new MemoryStream();
        using (var zlib = new ZLibStream(compressed, CompressionLevel.SmallestSize, leaveOpen: true)) {
            var row = new byte[checked(1 + outWidth * 4)]; // filter 0
            for (int y = 0; y < height; y++) {
                for (int x = 0; x < width; x++)
                    for (int dx = 0; dx < scale; dx++)
                        Buffer.BlockCopy(source, (y * width + x) * 4, row, 1 + (x * scale + dx) * 4, 4);
                for (int dy = 0; dy < scale; dy++) zlib.Write(row);
            }
        }
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        using var png = new FileStream(path, FileMode.CreateNew);
        png.Write(new byte[]{137,80,78,71,13,10,26,10});
        Chunk(png, "IHDR", header);
        Chunk(png, "IDAT", compressed.ToArray());
        Chunk(png, "IEND", Array.Empty<byte>());
    }
}
'@

$assets = Join-Path $Build 'assets'
$sourceManifest = Get-Content -LiteralPath (Join-Path $assets 'manifest.json') -Raw | ConvertFrom-Json
$buildInfo = Get-Content -LiteralPath (Join-Path $Build 'build.json') -Raw | ConvertFrom-Json
$paths = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$records = foreach ($entry in $sourceManifest.textures) {
    $key = [string]$entry.key
    # Keep the exact game key in the manifest, but use portable PNG file names.
    $target = 'textures/' + [IO.Path]::ChangeExtension($key.Replace('!/', '/'), '.png').Normalize([Text.NormalizationForm]::FormKC)
    if ($target.Contains([char]92) -or $target -notmatch '^textures/([^/:*?"<>|]+/)*[^/:*?"<>|]+[.]png$' -or
        ($target.Split('/') | Where-Object { $_ -in '.', '..' }) -or !$paths.Add($target)) {
        throw "Unsafe or duplicate texture export path: $target"
    }
    $raw = Join-Path $assets $entry.file
    $rgba = [IO.File]::ReadAllBytes($raw)
    [LostPlanetTexturePng]::Write((Join-Path $originals $target), $rgba, $entry.width, $entry.height, 1)
    [LostPlanetTexturePng]::Write((Join-Path $pack $target), $rgba, $entry.width, $entry.height, 2)
    $replacement = [ordered]@{target=$key; source=$target}
    if ($entry.originalSha256) { $replacement.originalSha256 = $entry.originalSha256 }
    $replacement
}

[ordered]@{buildRevision=$buildInfo.buildRevision; textures=@($sourceManifest.textures)} |
    ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $originals 'texture-index.json') -Encoding utf8NoBOM
[ordered]@{id='windows-nearest-2x'; name='Windows Textures - Nearest 2x'; replacements=@($records)} |
    ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $pack 'manifest.json') -Encoding utf8NoBOM
@"
Lost Planet SH Windows r$($buildInfo.buildRevision) - nearest-neighbor 2x texture pack

Extract this folder into texture-packs beside lost-planet-windows.exe.
The path should end in texture-packs/Upscaled Textures/manifest.json.
Open the game, press F1, expand English textures, then rescan if needed.
Enable Windows Textures - Nearest 2x and click Apply packs.

Edit the PNGs in textures/ in place; leave the relative paths unchanged.
Keep sprite sheet layouts, proportions, and transparency. Different image
sizes are supported, but individual tiles must stay in the same relative
positions. The Original Textures folder is the unscaled reference.
Where available, the manifest pins the override to the matching base texture hash.
"@ | Set-Content -LiteralPath (Join-Path $pack 'README.txt') -Encoding utf8NoBOM

& tar.exe -a -cf $zip -C $Output 'Upscaled Textures'
if ($LASTEXITCODE -ne 0) { throw 'Texture pack ZIP creation failed' }
Write-Output "Exported $($records.Count) textures from Windows r$($buildInfo.buildRevision)."
