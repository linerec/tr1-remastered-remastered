# Makes the TRR release zip in dist\ from build\tomb1.dll and release\. Run build.ps1 -Test first, or pass -Build.
# Nothing in the game folder is touched. The zip holds no scripts or installers: the DLL, the settings file, a
# README with the (three) manual install steps, the changelog and the quest authoring guide.
# -LarasHome <folder>: also the extended Lara's Home, from its builder's build\ and quests\ (laras_home\ in this
# repository: run its build_home.py first, then westborough_build.py for the town, and give that one's folder),
# under LarasHome\1\ in the game folder's own layout: DATA\GYM.* (.CLB = the climbable walls, .DRV = the town's vehicles), SFX\MAIN.SFX,
# TEX\<id>.DDS, ITEM\<name>.TRM, trr_quests\*.quest, trr_sounds\*.sound and *.wav.
param([switch]$Build,
      [string]$LarasHome = '')
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$zipBase = 'TRR'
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
Remove-Item -Recurse -Force $stage -ErrorAction SilentlyContinue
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
    $hb = Join-Path $LarasHome 'build'
    $dst = "$top\LarasHome\1"
    foreach ($d in 'DATA', 'SFX', 'TEX', 'ITEM', 'trr_quests', 'trr_sounds') { New-Item -ItemType Directory -Force "$dst\$d" | Out-Null }
    foreach ($f in 'GYM.PHD', 'GYM.TRG', 'GYM.TEX', 'GYM.PDP', 'GYM.MAP', 'GYM.CLB', 'GYM.BIK') {
        if (-not (Test-Path "$hb\$f")) { throw "Lara's Home: $hb\$f is missing" }
        Copy-Item "$hb\$f" "$dst\DATA\$f"
    }
    # The town's vehicles (laras_home\westborough_build.py): which models can be driven, and how.
    if (Test-Path "$hb\GYM.DRV") { Copy-Item "$hb\GYM.DRV" "$dst\DATA\GYM.DRV" }
    # The game drops the tail of a level picture file past 64 MiB (laras_home\build_home.py asserts it too).
    if ((Get-Item "$dst\DATA\GYM.TRG").Length -ge 64MB) { throw "Lara's Home: GYM.TRG is 64 MiB or more" }
    Copy-Item "$hb\MAIN.SFX" "$dst\SFX\MAIN.SFX"
    Copy-Item "$hb\TEX\*.DDS" "$dst\TEX\"
    Copy-Item "$hb\ITEM\*.TRM" "$dst\ITEM\"
    Copy-Item (Join-Path $LarasHome 'quests\*.quest') "$dst\trr_quests\"
    Copy-Item (Join-Path $LarasHome 'sounds\*.sound') "$dst\trr_sounds\"
    Copy-Item "$hb\SOUND\*.wav" "$dst\trr_sounds\"
    $n = (Get-ChildItem $dst -Recurse -File).Count
    Write-Host "Lara's Home: $n files from $LarasHome"
}
# Text files stay ASCII: nothing in the package depends on a code page.
Get-ChildItem $top -Recurse -File -Include *.txt, *.ini | ForEach-Object {
    if ([IO.File]::ReadAllBytes($_.FullName) | Where-Object { $_ -gt 127 } | Select-Object -First 1) { throw "non-ASCII text in $($_.Name)" }
}
# No script or installer may sneak into the package.
$bad = Get-ChildItem $top -Recurse -File | Where-Object { $_.Extension -in '.bat', '.cmd', '.ps1', '.vbs', '.js', '.exe' }
if ($bad) { throw "scripts or executables in the package: $($bad.Name -join ', ')" }

$zip = "$root\dist\$zipBase-$ver.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
& "$env:SystemRoot\System32\tar.exe" -a -c -f $zip -C $stage $folder
if ($LASTEXITCODE -ne 0) { throw "tar failed ($LASTEXITCODE)" }

$hashed = @($zip, "$top\tomb1.dll")
if ($LarasHome) { $hashed += Get-ChildItem "$top\LarasHome\1\DATA", "$top\LarasHome\1\SFX" -File | ForEach-Object { $_.FullName } }
$sums = foreach ($p in $hashed) { '{0}  {1}' -f (Get-FileHash $p -Algorithm SHA256).Hash, (Split-Path $p -Leaf) }
Set-Content "$root\dist\SHA256SUMS.txt" $sums -Encoding ascii
Write-Host "zip: $zip ($([math]::Round((Get-Item $zip).Length / 1KB)) KB)"
$sums | ForEach-Object { Write-Host $_ }
& "$env:SystemRoot\System32\tar.exe" -t -v -f $zip
