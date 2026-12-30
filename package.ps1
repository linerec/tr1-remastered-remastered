# Makes the TRR release zips in dist\ from build\tomb1.dll and release\. Run build.ps1 -Test first, or pass -Build.
# TRR-<version>.zip is the mod: the DLL, the settings and the texts. With -LarasHome a second one, TRR-<version>-LarasHome.zip,
# holds the optional Lara's Home: the recipe (only the reviewed output of home_compile.py and home_update.py, never an
# installed level), Kingsmere's files (-City) and the video player (-Video). A new DLL alone is then a small download.
# -Gate: a trr_films folder with the entrance on the hill, which belongs to the level and so to this archive.
# TRR-<version>-GitHub.zip is the mod with the DLL that may ask GitHub for updates; it is not for other sites.
# With -Films a third one, TRR-<version>-Films.zip: the reviewed films, sets and models (laras_home/film_release.json).
param([switch]$Build,
      [string]$LarasHome = '',
      [string]$City = '',
      [string]$Game = $env:TR123_GAME,
      [string]$Video = '',
      [string]$Gate = '',
      [string]$Films = '',
      [string]$Previous = '',
      [string]$Note = '')
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$zipBase = 'TRR'
. "$root\release\home_check.ps1"
. "$root\release\film_check.ps1"
$catalog = "$root\laras_home\home_assets.json"
if ($Video -and !$LarasHome) { throw '-Video needs -LarasHome' }
if ([bool]$City -ne [bool]$LarasHome) { throw '-LarasHome and -City belong together' }
if ($LarasHome) {
    if (!$Gate) { throw '-LarasHome needs -Gate TRR_FILMS for the six entrance files' }
    & python -B -I "$root\tools\release_list.py" --pack $LarasHome --data $City --gate $Gate
    if ($LASTEXITCODE -ne 0) { throw 'Home inventory refused. See tools/release_list.py and docs/DEVELOPMENT.md.' }
    Assert-HomeRecipe $LarasHome $catalog
}
if ($Films) { Assert-Films $Films "$root\laras_home\film_release.json" $catalog }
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
foreach ($f in 'README.txt', 'CHANGELOG.txt', 'THIRD_PARTY.txt') {
    Write-Text "$top\$f" (Get-Content "$root\release\$f" -Raw)
}
# The quest authoring guide (Markdown, UTF-8: its translation example has Korean in it).
Write-Text "$top\QUESTS.md" (Get-Content "$root\docs\QUESTS.md" -Raw -Encoding UTF8)
Write-Text "$top\SOUNDS.md" (Get-Content "$root\docs\SOUNDS.md" -Raw -Encoding UTF8)
$homeTop = "$stage\$folder-LarasHome"
if (Test-Path -LiteralPath $homeTop) {
    if ((Get-Item -LiteralPath $homeTop).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Unsafe stage: $homeTop" }
    Remove-Item -LiteralPath $homeTop -Recurse -Force
}
if ($LarasHome) {
    $dst = "$homeTop\LarasHome\1\trr_home"
    New-Item -ItemType Directory -Force $dst | Out-Null
    Get-ChildItem -LiteralPath $LarasHome -File | ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination $dst }
    Assert-HomeRecipe $dst $catalog
    $cityDir = "$homeTop\LarasHome\1\trr_city"
    foreach ($name in (Get-HomeNeeds $catalog).Keys) {
        $from, $rest = $name -split '/', 2
        $source = if ($from -eq 'trr_city') { $City } elseif ($Gate) { $Gate } else { throw "$name is needed: pass -Gate TRR_FILMS" }
        New-Item -ItemType Directory -Force (Split-Path "$homeTop\LarasHome\1\$name") | Out-Null
        Copy-Item -LiteralPath "$source\$rest" -Destination "$homeTop\LarasHome\1\$name"
    }
    Assert-HomeNeeds "$homeTop\LarasHome\1" $catalog
    Write-Text "$cityDir\LICENSE.txt" (Get-Content "$root\laras_home\city\ROCKETBOX-LICENSE.txt" -Raw)
    foreach ($f in 'README.txt', 'THIRD_PARTY.txt') { Copy-Item "$top\$f" "$homeTop\$f" }
    if ($Video) {
        $notices = @{
            'libogg.LICENSE' = '89CE280BCFCEC3F2FC97993DD78C7EE4B274784E630E561C9DDC88DDC1CA75B3'
            'libtheora.LICENSE' = 'DD80D2D8E7A8DC71385912556135DE6FF9C6F0988B939AA0D31BAE1E6F975765'
            'libtheorafile.dll' = 'B4B84AF8479263AFBDAC3DCFBA4D380463A9ECD1686E8C08D9F6108A48541249'
            'libvorbis.LICENSE' = '6011A60D81D2C185281C82B88AF140C6FFFED1DCF2250980500DCEA953EA4442'
            'LICENSE' = 'E44EAAE01F38C2FBCD8195EB58A6A4B98ED3E6516BCC7F5D70477643F3CECEB9'
        }
        $videoDir = "$homeTop\LarasHome\1\trr_video"
        New-Item -ItemType Directory $videoDir | Out-Null
        foreach ($name in $notices.Keys) {
            Copy-Item -LiteralPath "$Video\$name" -Destination $videoDir
            if ((Get-FileHash -LiteralPath "$videoDir\$name").Hash -ne $notices[$name]) { throw "Unreviewed $name" }
        }
    }
    Assert-NoGameFiles $homeTop $Game $catalog
}
$filmTop = "$stage\$folder-Films"
if (Test-Path -LiteralPath $filmTop) {
    if ((Get-Item -LiteralPath $filmTop).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Unsafe stage: $filmTop" }
    Remove-Item -LiteralPath $filmTop -Recurse -Force
}
if ($Films) {
    New-Item -ItemType Directory -Force "$filmTop\Films\1" | Out-Null
    Copy-Item -LiteralPath $Films -Destination "$filmTop\Films\1\trr_films" -Recurse
    Assert-Films "$filmTop\Films\1\trr_films" "$root\laras_home\film_release.json" $catalog
    foreach ($f in 'README.txt', 'THIRD_PARTY.txt') { Copy-Item "$top\$f" "$filmTop\$f" }
}
# The same mod with the DLL that may ask GitHub for a newer version: for the GitHub release only (docs/UPDATES.md).
$gitTop = "$stage\$folder-GitHub"
if (Test-Path -LiteralPath $gitTop) {
    if ((Get-Item -LiteralPath $gitTop).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Unsafe stage: $gitTop" }
    Remove-Item -LiteralPath $gitTop -Recurse -Force
}
Copy-Item -LiteralPath $top -Destination $gitTop -Recurse
Copy-Item "$root\build\online\tomb1.dll" "$gitTop\tomb1.dll" -Force
if ([Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$top\tomb1.dll")) -match '(?i)winhttp') { throw 'The DLL for download sites can go online' }
$tops = @($top, $gitTop) + @(if ($LarasHome) { $homeTop }) + @(if ($Films) { $filmTop })
# Text files stay ASCII: nothing in the package depends on a code page.
Get-ChildItem $tops -Recurse -File -Include *.txt, *.ini | ForEach-Object {
    if ([IO.File]::ReadAllBytes($_.FullName) | Where-Object { $_ -gt 127 } | Select-Object -First 1) { throw "non-ASCII text in $($_.Name)" }
}
# No script or installer may sneak into the package.
$bad = Get-ChildItem $tops -Recurse -File | Where-Object { $_.Extension -in '.bat', '.cmd', '.ps1', '.py', '.vbs', '.js', '.exe' }
if ($bad) { throw "scripts or executables in the package: $($bad.Name -join ', ')" }

$zips = foreach ($t in $tops) {
    $zip = "$root\dist\$(Split-Path $t -Leaf).zip"
    Remove-Item $zip -ErrorAction SilentlyContinue
    & "$env:SystemRoot\System32\tar.exe" -a -c -f $zip -C $stage (Split-Path $t -Leaf)
    if ($LASTEXITCODE -ne 0) { throw "tar failed ($LASTEXITCODE)" }
    $zip
}

# -Previous: the list of the last release (release\update). Makes the update from it: dist\update.
if ($Previous) {
    if (!$LarasHome -or !$Films) { throw '-Previous needs all three archives' }
    & python -B -I "$root\tools\update_pack.py" --version $ver --mod $top --home $homeTop --films $filmTop --online "$gitTop\tomb1.dll" --previous $Previous --note $Note --out "$root\dist\update"
    if ($LASTEXITCODE -ne 0) { throw 'update_pack.py failed' }
    $zips = @($zips) + "$root\dist\update\TRR-$ver-Update.zip" + "$root\dist\update\TRR-$ver.pack" + "$root\dist\update\trr-update.txt"
}
$hashed = @($zips) + "$top\tomb1.dll"
if ($LarasHome) { $hashed += "$dst\home.recipe" }
$sums = foreach ($p in $hashed) { '{0}  {1}' -f (Get-FileHash $p -Algorithm SHA256).Hash, (Split-Path $p -Leaf) }
Set-Content "$root\dist\SHA256SUMS.txt" $sums -Encoding ascii
$sums | ForEach-Object { Write-Host $_ }
foreach ($zip in $zips | Where-Object { $_ -like '*.zip' }) {
    Write-Host "zip: $zip ($([math]::Round((Get-Item $zip).Length / 1KB)) KB)"
    & "$env:SystemRoot\System32\tar.exe" -t -v -f $zip
    if ($LASTEXITCODE -ne 0) { throw 'Unable to read release zip' }
}
