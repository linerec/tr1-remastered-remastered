# Makes the TRR release zip in dist\ from build\tomb1.dll and release\. Run build.ps1 -Test first, or pass -Build.
# -LarasHome accepts only the reviewed home_compile.py output, never an installed level.
param([switch]$Build,
      [string]$LarasHome = '',
      [string]$Game = $env:TR123_GAME,
      [string]$Video = '')
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$zipBase = 'TRR'
. "$root\release\home_check.ps1"
$catalog = "$root\laras_home\home_assets.json"
if ($Video -and !$LarasHome) { throw '-Video needs -LarasHome' }
if ($LarasHome) { Assert-HomeRecipe $LarasHome $catalog }
if ($Build) { & "$root\build.ps1" -Test }

$ver = [regex]::Match((Get-Content "$root\src\common.h" -Raw), '#define TRMOD_VERSION "([^"]+)"').Groups[1].Value
if (-not $ver) { throw 'TRMOD_VERSION not found in src\common.h' }

# The DLL must be built from the current sources and carry this version (menu title, UTF-16).
$dll = "$root\build\tomb1.dll"
if (-not (Test-Path $dll)) { throw 'build\tomb1.dll is missing: run build.ps1 -Test first' }
$newest = Get-ChildItem "$root\src" -File | Sort-Object LastWriteTime -Descending | Select-Object -First 1
if ((Get-Item $dll).LastWriteTime -lt $newest.LastWriteTime) { throw "build\tomb1.dll is older than src\$($newest.Name): rebuild first" }
$bytes = [IO.File]::ReadAllBytes($dll)
$title = "TRR  v$ver"
$u0 = [Text.Encoding]::Unicode.GetString($bytes)
$u1 = [Text.Encoding]::Unicode.GetString($bytes, 1, $bytes.Length - 1)
# Check both UTF-16 alignments and narrow literals before copying the DLL.
foreach ($image in $u0, $u1, ([Text.Encoding]::UTF8.GetString($bytes))) {
    if ($image -match '(?i)[a-z]:[\\/]Users[\\/]' -or
        ($env:USERPROFILE -and $image.IndexOf($env:USERPROFILE, [StringComparison]::OrdinalIgnoreCase) -ge 0)) {
        throw 'Local profile path in the release DLL. Rebuild with release flags.'
    }
}
if (-not ($u0.Contains($title) -or $u1.Contains($title))) { throw "build\tomb1.dll does not contain '$title': rebuild first" }

$utf8 = New-Object Text.UTF8Encoding $false
function Write-Text([string]$path, [string]$text) {
    # CRLF for Notepad; @VERSION@ stamped in.
    $t = ($text -replace "`r?`n", "`r`n").Replace('@VERSION@', $ver)
    [IO.File]::WriteAllText($path, $t, $utf8)
}

$stage = "$root\dist\stage"
$folder = "$zipBase-$ver"
$top = "$stage\$folder"
if ($folder -notmatch '^TRR-[0-9A-Za-z.-]+$') { throw 'Invalid release folder' }
if (Test-Path -LiteralPath $top) {
    $full = (Resolve-Path -LiteralPath $top).Path
    if ($full -ne [IO.Path]::GetFullPath("$root\dist\stage\$folder") -or
        ((Get-Item -LiteralPath $top).Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw "Unsafe stage: $full" }
    Remove-Item -LiteralPath $full -Recurse -Force
}
New-Item -ItemType Directory -Force $top | Out-Null

Copy-Item $dll "$top\tomb1.dll"
# Release settings: the project defaults without the [korean] section (the Korean tools are not shipped).
$ini = [regex]::Replace((Get-Content "$root\trr.ini" -Raw), '(?ms)^\[korean\].*?(?=^\[)', '')
if ($ini -match '(?m)^\[korean\]') { throw 'could not strip [korean] from trr.ini' }
Write-Text "$top\trr.ini" $ini
foreach ($f in 'README.txt', 'CHANGELOG.txt') {
    Write-Text "$top\$f" (Get-Content "$root\release\$f" -Raw)
}
# The quest authoring guide (Markdown, UTF-8: its translation example has Korean in it).
Write-Text "$top\QUESTS.md" (Get-Content "$root\docs\QUESTS.md" -Raw -Encoding UTF8)
Write-Text "$top\SOUNDS.md" (Get-Content "$root\docs\SOUNDS.md" -Raw -Encoding UTF8)
if ($LarasHome) {
    $dst = "$top\LarasHome\1\trr_home"
    New-Item -ItemType Directory -Force $dst | Out-Null
    Get-ChildItem -LiteralPath $LarasHome -File | ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination $dst }
    Assert-HomeRecipe $dst $catalog
    if ($Video) {
        $notices = @{
            'libogg.LICENSE' = '89CE280BCFCEC3F2FC97993DD78C7EE4B274784E630E561C9DDC88DDC1CA75B3'
            'libtheora.LICENSE' = 'DD80D2D8E7A8DC71385912556135DE6FF9C6F0988B939AA0D31BAE1E6F975765'
            'libtheorafile.dll' = 'B4B84AF8479263AFBDAC3DCFBA4D380463A9ECD1686E8C08D9F6108A48541249'
            'libvorbis.LICENSE' = '6011A60D81D2C185281C82B88AF140C6FFFED1DCF2250980500DCEA953EA4442'
            'LICENSE' = 'E44EAAE01F38C2FBCD8195EB58A6A4B98ED3E6516BCC7F5D70477643F3CECEB9'
        }
        $videoDir = "$top\LarasHome\1\trr_video"
        New-Item -ItemType Directory $videoDir | Out-Null
        foreach ($name in $notices.Keys) {
            Copy-Item -LiteralPath "$Video\$name" -Destination $videoDir
            if ((Get-FileHash -LiteralPath "$videoDir\$name").Hash -ne $notices[$name]) { throw "Unreviewed $name" }
        }
    }
    Assert-NoGameFiles $top $Game $catalog
}
# Text files stay ASCII: nothing in the package depends on a code page.
Get-ChildItem $top -Recurse -File -Include *.txt, *.ini | ForEach-Object {
    if ([IO.File]::ReadAllBytes($_.FullName) | Where-Object { $_ -gt 127 } | Select-Object -First 1) { throw "non-ASCII text in $($_.Name)" }
}
# No script or installer may sneak into the package.
$bad = Get-ChildItem $top -Recurse -File | Where-Object { $_.Extension -in '.bat', '.cmd', '.ps1', '.py', '.vbs', '.js', '.exe' }
if ($bad) { throw "scripts or executables in the package: $($bad.Name -join ', ')" }

$zip = "$root\dist\$zipBase-$ver.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
& "$env:SystemRoot\System32\tar.exe" -a -c -f $zip -C $stage $folder
if ($LASTEXITCODE -ne 0) { throw "tar failed ($LASTEXITCODE)" }

$hashed = @($zip, "$top\tomb1.dll")
if ($LarasHome) { $hashed += "$dst\home.recipe" }
$sums = foreach ($p in $hashed) { '{0}  {1}' -f (Get-FileHash $p -Algorithm SHA256).Hash, (Split-Path $p -Leaf) }
Set-Content "$root\dist\SHA256SUMS.txt" $sums -Encoding ascii
Write-Host "zip: $zip ($([math]::Round((Get-Item $zip).Length / 1KB)) KB)"
$sums | ForEach-Object { Write-Host $_ }
& "$env:SystemRoot\System32\tar.exe" -t -v -f $zip
if ($LASTEXITCODE -ne 0) { throw 'Unable to read release zip' }
