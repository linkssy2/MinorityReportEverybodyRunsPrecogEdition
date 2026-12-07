$ErrorActionPreference = 'Stop'
$project = Split-Path $PSScriptRoot -Parent
$source = Join-Path $project 'assets/shelle3.gz'
$destination = Join-Path $project 'generated/private/menu_skin_data.h'
$expected = '2C866308BF564B7221C85A2B293A79E8BA8C9EBF1EBCCA985E9246CA16918610'
if ((Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -ne $expected) { throw 'The original shell archive does not match this title release.' }
$inputStream = [IO.File]::OpenRead($source)
$gzip = [IO.Compression.GZipStream]::new($inputStream, [IO.Compression.CompressionMode]::Decompress)
$unpacked = [IO.MemoryStream]::new()
try { $gzip.CopyTo($unpacked); $bytes = $unpacked.ToArray() } finally { $gzip.Dispose(); $inputStream.Dispose(); $unpacked.Dispose() }
function U32([int]$at) {
    if ($at -lt 0 -or $at + 4 -gt $bytes.Length) { throw 'Truncated shell archive.' }
    [BitConverter]::ToUInt32($bytes, $at)
}
if ([Text.Encoding]::ASCII.GetString($bytes, 0, 4) -ne 'KAPF' -or (U32 28) -ne 33) { throw 'Unexpected shell archive table.' }
$at = 32; $entries = @()
for ($i = 0; $i -lt 33; $i++) {
    $length = U32 $at; $at += 4
    if ($length -lt 1 -or $length -gt 128 -or $at + $length + 4 -gt $bytes.Length) { throw 'Invalid archive name.' }
    $name = [Text.Encoding]::ASCII.GetString($bytes, $at, $length).TrimEnd([char]0); $at += $length
    $size = U32 $at; $at += 4
    $entries += @{ Name = $name; Size = $size }
}
$files = @{}
foreach ($entry in $entries) {
    if ($at + $entry.Size -gt $bytes.Length) { throw 'Truncated archive entry.' }
    $files[$entry.Name] = [byte[]]$bytes[$at..($at + $entry.Size - 1)]
    $at = ($at + $entry.Size + 3) -band -4
}
if ($at -ne $bytes.Length) { throw 'Unexpected archive tail.' }
$text = [Text.StringBuilder]::new()
[void]$text.AppendLine('// Private data derived only from the local original shelle3.gz; do not distribute.')
[void]$text.AppendLine('#pragma once')
[void]$text.AppendLine('#include <cstdint>')
[void]$text.AppendLine('namespace menu_skin::data {')
[void]$text.AppendLine('struct Glyph { int code, x, y, advance, offset_x, offset_y, width, height; };')
[void]$text.AppendLine('inline constexpr Glyph glyphs[] = {')
$font = [Text.Encoding]::ASCII.GetString($files['eurostib.fdf'])
if ($font -notmatch 'cellheight 21 ascent 17' -or $font -notmatch 'firstglyph 31 numglyphs 96') { throw 'Unexpected font metrics.' }
$glyphs = [regex]::Matches($font, '(?m)^\s*(\d+) x (\d+) y (\d+) w (\d+) gx (-?\d+) gy (-?\d+) gw (\d+) gh (\d+)\s*$')
if ($glyphs.Count -ne 96) { throw 'Incomplete font metrics.' }
for ($i = 0; $i -lt $glyphs.Count; $i++) {
    $values = @($glyphs[$i].Groups | Select-Object -Skip 1 | ForEach-Object { [int]$_.Value })
    # The retail '~' rectangle extends two pixels beyond the atlas; the loader bounds it.
    if ($values[0] -ne $i + 31 -or $values[1] -ge 256 -or $values[2] -ge 256 -or $values[1] + $values[6] -gt 260 -or $values[2] + $values[7] -gt 260) { throw 'Invalid glyph rectangle.' }
    [void]$text.AppendLine('    {' + ($values -join ', ') + '},')
}
[void]$text.AppendLine('};')
foreach ($item in @(@('font', 'eurostib.xpr', 256, 256), @('arrow', 'arrow.xpr', 64, 64), @('strip', 'topstrip.xpr', 256, 128), @('slider', 'sliderbars.xpr', 128, 32), @('coin', 'logocoin.xpr', 64, 64))) {
    $resource = $files[$item[1]]
    if (!$resource -or [Text.Encoding]::ASCII.GetString($resource, 0, 4) -ne 'XPR0') { throw 'Invalid XPR resource.' }
    $header = [BitConverter]::ToUInt32($resource, 8); $format = [BitConverter]::ToUInt32($resource, 24)
    $width = 1 -shl (($format -shr 20) -band 15); $height = 1 -shl (($format -shr 24) -band 15)
    if ((($format -shr 8) -band 255) -ne 12 -or $width -ne $item[2] -or $height -ne $item[3] -or $header + $width * $height / 2 -ne $resource.Length) { throw 'Unexpected original DXT1 texture.' }
    [void]$text.AppendLine("inline constexpr int $($item[0])_width = $width, $($item[0])_height = $height;")
    [void]$text.AppendLine("inline constexpr uint8_t $($item[0])_dxt1[] = {")
    for ($offset = $header; $offset -lt $resource.Length; $offset += 32) {
        $end = [Math]::Min($offset + 31, $resource.Length - 1)
        [void]$text.AppendLine('    ' + (($resource[$offset..$end] | ForEach-Object { '0x{0:x2}' -f $_ }) -join ',') + ',')
    }
    [void]$text.AppendLine('};')
}
foreach ($name in 'sgun','pcrf','mach','smfl','gren','hbat') {
    $resource = $files["ui_icon_$name.xpr"]
    if (!$resource -or [Text.Encoding]::ASCII.GetString($resource,0,4) -ne 'XPR0') { throw 'Invalid weapon icon.' }
    $header=[BitConverter]::ToUInt32($resource,8); $format=[BitConverter]::ToUInt32($resource,24)
    $kind=($format -shr 8) -band 255
    if ((($format -shr 20) -band 15) -ne 7 -or (($format -shr 24) -band 15) -ne 7 -or $kind -notin 14,15 -or $header+16384 -ne $resource.Length) { throw 'Unexpected weapon icon format.' }
    [void]$text.AppendLine("inline constexpr int $($name)_format = $kind;")
    [void]$text.AppendLine("inline constexpr uint8_t $($name)_dxt[] = {")
    for ($offset=$header; $offset -lt $resource.Length; $offset+=32) {
        [void]$text.AppendLine('    '+(($resource[$offset..($offset+31)] | ForEach-Object { '0x{0:x2}' -f $_ }) -join ',')+',')
    }
    [void]$text.AppendLine('};')
}
[void]$text.AppendLine('}')
$result = $text.ToString()
if (!(Test-Path -LiteralPath $destination) -or [IO.File]::ReadAllText($destination) -cne $result) {
    [void][IO.Directory]::CreateDirectory((Split-Path $destination -Parent))
    [IO.File]::WriteAllText($destination, $result, [Text.UTF8Encoding]::new($false))
}
Write-Output 'Prepared original Eurostile bitmap font, selector coin, arrow, strip and slider art from the verified local shell archive.'
