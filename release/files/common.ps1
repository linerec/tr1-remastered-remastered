# Shared by install.ps1 and uninstall.ps1 (dot-sourced). ASCII only: Windows PowerShell 5.1 reads BOM-less
# scripts in the ANSI code page.

# sha256 of the game's original 1\tomb1.dll that this mod version was made for (Steam build 25209630).
$KnownOriginal = '979990F9A2DB7474E2B18F204D748CECB5AAE2B72CEC5ED05E0A2353683A1687'
$SupportedBuild = 'Steam build 25209630'
$GameFolderName = 'Tomb Raider I-III Remastered'
$ModVersion = '@VERSION@'

function Test-GameDir([string]$d) {
    return [bool]($d -and (Test-Path -LiteralPath (Join-Path $d 'tomb123.exe')) -and (Test-Path -LiteralPath (Join-Path $d '1')))
}

# The game folder: the one this download was extracted into (if any), else the game in a Steam library.
function Find-GameDir([string]$start) {
    $p = $start
    for ($i = 0; $i -lt 4 -and $p; $i++) {
        if (Test-GameDir $p) { return $p }
        $p = Split-Path $p -Parent
    }
    $steam = $null
    foreach ($k in 'HKCU:\Software\Valve\Steam', 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam', 'HKLM:\SOFTWARE\Valve\Steam') {
        try {
            $v = Get-ItemProperty -Path $k -ErrorAction Stop
            if ($v.SteamPath) { $steam = $v.SteamPath } elseif ($v.InstallPath) { $steam = $v.InstallPath }
        } catch {}
        if ($steam) { break }
    }
    if (-not $steam) { return $null }
    $steam = $steam -replace '/', '\'
    $libs = @($steam)
    $vdf = Join-Path $steam 'steamapps\libraryfolders.vdf'
    if (Test-Path -LiteralPath $vdf) {
        foreach ($m in [regex]::Matches((Get-Content -LiteralPath $vdf -Raw), '"path"\s+"([^"]+)"')) {
            $libs += ($m.Groups[1].Value -replace '\\\\', '\')
        }
    }
    foreach ($l in ($libs | Select-Object -Unique)) {
        $d = Join-Path $l "steamapps\common\$GameFolderName"
        if (Test-GameDir $d) { return $d }
    }
    return $null
}

function Resolve-GameDir([string]$given, [string]$start, [bool]$ask) {
    $g = $given
    if (-not $g) { $g = Find-GameDir $start }
    if (-not $g -and $ask) {
        Write-Host 'Could not find the game automatically.'
        $g = (Read-Host 'Paste the game folder (the one that contains tomb123.exe)').Trim().Trim('"')
    }
    if (-not (Test-GameDir $g)) { throw "Not the game folder (it needs tomb123.exe and a '1' folder): '$g'" }
    return (Resolve-Path -LiteralPath $g).Path
}

function Get-Sha([string]$f) { return (Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash }

# True for this mod's tomb1.dll (it carries its own log text); the game's DLL never contains it.
function Test-IsMod([string]$f) {
    $s = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($f))
    return $s.Contains('trmod proxy starting')
}

function Assert-GameClosed {
    if (Get-Process tomb123 -ErrorAction SilentlyContinue) { throw 'The game is running. Close it first, then try again.' }
}
