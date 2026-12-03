# Removes the Tomb Raider I Remastered Remastered mod (run Uninstall.bat, which calls this script): puts the
# game's original tomb1.dll back from tomb1_orig.dll and deletes the mod's log and state files. Your trmod.ini
# is kept.
param([string]$Game = '')
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

function Uninstall-Mod {
    $g = Resolve-GameDir $Game $PSScriptRoot $true
    Assert-GameClosed
    $dir = Join-Path $g '1'
    $dll = Join-Path $dir 'tomb1.dll'
    $orig = Join-Path $dir 'tomb1_orig.dll'

    if (-not (Test-Path -LiteralPath $orig)) {
        if ((Test-Path -LiteralPath $dll) -and (Test-IsMod $dll)) {
            throw "tomb1.dll is the mod but the original (tomb1_orig.dll) is gone. Verify the game files in Steam; that restores the original tomb1.dll."
        }
        Write-Host "The mod is not installed in '$dir' (no tomb1_orig.dll). Nothing to restore."
    } elseif ((Get-Sha $orig) -ne $KnownOriginal) {
        throw "tomb1_orig.dll is not the game file this mod was made for; leaving the files alone. Verify the game files in Steam instead."
    } elseif ((Test-Path -LiteralPath $dll) -and -not (Test-IsMod $dll) -and (Get-Sha $dll) -ne $KnownOriginal) {
        Write-Host 'tomb1.dll is not the mod any more (Steam probably updated the game), so it stays.'
        Write-Host "The old backup '$orig' is not needed now; you can delete it."
    } else {
        Move-Item -LiteralPath $orig -Destination $dll -Force
        Write-Host 'Original tomb1.dll restored.' -ForegroundColor Green
    }
    foreach ($f in 'trmod.log', 'trmod_state.ini', 'trmod.default.ini') {
        Remove-Item -LiteralPath (Join-Path $dir $f) -ErrorAction SilentlyContinue
    }
    if (Test-Path -LiteralPath (Join-Path $dir 'trmod.ini')) {
        Write-Host "Your settings file was kept: $(Join-Path $dir 'trmod.ini') (delete it if you will not reinstall)."
    }
}

try { Uninstall-Mod } catch {
    Write-Host ''
    Write-Host "NOT UNINSTALLED: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}
