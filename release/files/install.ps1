# Installs the Tomb Raider I Remastered Remastered mod (run Install.bat, which calls this script).
# In the game's "1" folder it
#   1. checks that tomb1.dll is the game's original file this mod was made for and renames it to
#      tomb1_orig.dll (your backup; the mod loads the game from it),
#   2. copies the mod's tomb1.dll, and trmod.ini (settings) if you have none yet.
# Nothing outside the "1" folder is touched. Uninstall.bat puts the original back.
param(
    [string]$Game = '',   # game folder (the one with tomb123.exe); found automatically when empty
    [switch]$FindOnly     # only show which game folder would be used
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

function Install-Mod {
    $g = Resolve-GameDir $Game $PSScriptRoot (-not $FindOnly)
    if ($FindOnly) { Write-Host "Game folder: $g"; return }
    Assert-GameClosed

    $dir = Join-Path $g '1'
    $dll = Join-Path $dir 'tomb1.dll'
    $orig = Join-Path $dir 'tomb1_orig.dll'
    $ini = Join-Path $dir 'trmod.ini'
    $newDll = Join-Path $PSScriptRoot 'tomb1.dll'
    $newIni = Join-Path $PSScriptRoot 'trmod.ini'
    foreach ($f in $newDll, $newIni) {
        if (-not (Test-Path -LiteralPath $f)) { throw "Missing from the download: $f. Extract the whole archive first." }
    }

    if (Test-Path -LiteralPath $orig) {
        if ((Get-Sha $orig) -ne $KnownOriginal) {
            throw "tomb1_orig.dll in '$dir' is not the game file this mod was made for. Nothing was changed. Run Uninstall.bat, or verify the game files in Steam and delete tomb1_orig.dll, then try again."
        }
        if ((Test-Path -LiteralPath $dll) -and -not (Test-IsMod $dll) -and (Get-Sha $dll) -ne $KnownOriginal) {
            throw "tomb1.dll in '$dir' is a different game version (the game was probably updated). This mod version supports $SupportedBuild only, so nothing was changed. Look for a newer version of the mod."
        }
        Write-Host 'The original is already saved as tomb1_orig.dll (checked). Updating the mod.'
    } else {
        if (-not (Test-Path -LiteralPath $dll)) { throw "tomb1.dll not found in '$dir'. Verify the game files in Steam, then try again." }
        if (Test-IsMod $dll) {
            throw "tomb1.dll is the mod, but the game's original (tomb1_orig.dll) is gone. Verify the game files in Steam (this brings the original tomb1.dll back), then run Install.bat again."
        }
        $h = Get-Sha $dll
        if ($h -ne $KnownOriginal) {
            throw "tomb1.dll is not the game version this mod was made for (sha256 $h). Supported: $SupportedBuild. Nothing was changed."
        }
        Move-Item -LiteralPath $dll -Destination $orig
        Write-Host 'Original tomb1.dll saved as tomb1_orig.dll.'
    }

    Copy-Item -LiteralPath $newDll -Destination $dll -Force
    if (Test-Path -LiteralPath $ini) {
        Copy-Item -LiteralPath $newIni -Destination (Join-Path $dir 'trmod.default.ini') -Force
        Write-Host 'Kept your trmod.ini. The new defaults, with every option explained, are in trmod.default.ini.'
    } else {
        Copy-Item -LiteralPath $newIni -Destination $ini
    }
    Get-ChildItem -LiteralPath $dir -Filter 'trmod*' | Unblock-File
    Unblock-File -LiteralPath $dll

    $key = 'Home'
    $m = [regex]::Match((Get-Content -LiteralPath $ini -Raw), '(?ms)^\[menu\][^\[]*?^[ \t]*key[ \t]*=[ \t]*([^\r\n;]+)')
    if ($m.Success) { $key = $m.Groups[1].Value.Trim() }
    Write-Host ''
    Write-Host "Installed the Tomb Raider I Remastered Remastered mod $ModVersion into $dir" -ForegroundColor Green
    Write-Host "Start Tomb Raider I and press $key to open the mod menu."
    Write-Host "Settings: $ini"
}

try { Install-Mod } catch {
    Write-Host ''
    Write-Host "NOT INSTALLED: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}
