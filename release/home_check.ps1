# Developer side only. Keep the reviewed catalog in source control, never
# take an allowlist from the folder that is being checked.
function Assert-HomeRecipe([string]$Folder, [string]$Catalog) {
    if (Test-Path -LiteralPath "$Folder\LOCAL_ONLY.json") { throw 'Private integration fixture, never distribute' }
    $info = Get-Content -LiteralPath $Catalog -Raw -Encoding UTF8 | ConvertFrom-Json
    $recipe = Join-Path $Folder 'home.recipe'
    $permitted = @{}
    foreach ($p in $info.files.PSObject.Properties) {
        if ($p.Value[0] -in 'art','audio','vehicle','authored','motion','sidecar') {
            $permitted[$p.Value[2]] = $true
        }
    }
    foreach ($hash in $info.authoredParts) { $permitted[$hash] = $true }
    $expected = @{}
    $outputs = @{}
    foreach ($line in [IO.File]::ReadLines($recipe)) {
        if ($line -cmatch '^source 0/([a-f0-9]{64})\.bin [1-9][0-9]* \1$') {
            $hash = $Matches[1]
            if (!$permitted[$hash]) { throw "Unreviewed payload $hash" }
            $expected["$hash.bin"] = $hash
        } elseif ($line -cmatch '^source ([123]/\S+) [1-9][0-9]* ([a-f0-9]{64})$') {
            if ($info.sources.($Matches[1]) -cne $Matches[2]) { throw "Unknown source $line" }
        } elseif ($line -cmatch '^file (\S+) [1-9][0-9]* ([a-f0-9]{64})$') {
            $name = $Matches[1]
            $digest = $info.native.$name
            if (!$digest -and $info.files.$name) { $digest = $info.files.$name[2] }
            if ($outputs[$name] -or !$info.files.$name -or $digest -cne $Matches[2]) {
                throw "Unexpected target $name"
            }
            $outputs[$name] = $true
        } elseif ($line -cmatch '^prior (\S+) ([a-f0-9]{64})$') {
            if ($info.prior.($Matches[1]) -cnotcontains $Matches[2]) { throw "Unknown prior file $line" }
        } elseif ($line -cmatch '^gone (\S+)$') {
            if ($info.gone -cnotcontains $Matches[1] -or $info.files.($Matches[1])) { throw "Unexpected removal $line" }
        } elseif ($line -cmatch '^need (trr_city/sea/(?:answer|call|coin|knock|visit|whale)\.ogg|(?:trr_city|trr_films/models|trr_films/sets/[a-z0-9_]+)/[a-z0-9_.]+) [1-9][0-9]* ([a-f0-9]{64})$') {
            if ($info.needs.($Matches[1]) -cne $Matches[2]) { throw "Unreviewed companion file $line" }
        } elseif ($line -cnotmatch '^(TRRH1|done|end|(word|copy|vertices|frames|tile|layer|repeat|rider|grips|pages|objects|rooms|meshes|scene|dds|nav|lighting|estate|first|town|weave|delta)( [0-9]+){1,10})$') {
            throw 'Malformed Home recipe'
        }
    }
    if ($outputs.Count -ne @($info.files.PSObject.Properties).Count) { throw 'Missing Home targets' }
    # Pin the program too. Otherwise even decimal fields could carry a model.
    if (!$info.reviewedRecipe -or (Get-FileHash -LiteralPath $recipe).Hash -ne $info.reviewedRecipe) {
        throw 'No matching reviewed, source-only Home recipe'
    }
    $expected['home.recipe'] = $info.reviewedRecipe
    $files = @(Get-ChildItem -LiteralPath $Folder -Force)
    if ($files.Count -ne $expected.Count) { throw 'Home file count mismatch' }
    foreach ($file in $files) {
        if (!$expected[$file.Name] -or $file.PSIsContainer -or
            ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
            (Get-FileHash -LiteralPath $file.FullName).Hash -ne $expected[$file.Name]) {
            throw "Unexpected Home content $($file.Name)"
        }
    }
}

# What lies beside the recipe: Kingsmere's files (trr_city/NAME) and the entrance on the hill (trr_films/...), names and hashes as the
# recipe asks for them.
function Get-HomeNeeds([string]$Catalog) {
    $info = Get-Content -LiteralPath $Catalog -Raw -Encoding UTF8 | ConvertFrom-Json
    $needs = @{}
    foreach ($p in $info.needs.PSObject.Properties) { $needs[$p.Name] = $p.Value }
    return $needs
}
# $Stage: the folder 1 of the archive. Nothing else may lie in its trr_city and trr_films.
function Assert-HomeNeeds([string]$Stage, [string]$Catalog) {
    $needs = Get-HomeNeeds $Catalog
    if (!($needs.Keys | Where-Object { $_ -like 'trr_city/*' })) { throw 'The catalog names no files of Kingsmere' }
    $root = (Resolve-Path -LiteralPath $Stage).Path.TrimEnd('\')
    foreach ($folder in 'trr_city', 'trr_films') {
        if (!(Test-Path -LiteralPath "$root\$folder")) { continue }
        foreach ($file in Get-ChildItem -LiteralPath "$root\$folder" -Recurse -File -Force) {
            $name = $file.FullName.Substring($root.Length + 1).Replace('\', '/')
            if (!$needs[$name] -or (Get-FileHash -LiteralPath $file.FullName).Hash -ne $needs[$name]) { throw "Unreviewed file beside the recipe: $name" }
            $needs.Remove($name)
        }
    }
    if ($needs.Count) { throw "Missing files beside the recipe: $($needs.Keys -join ', ')" }
}

function Assert-NoGameFiles([string]$Stage, [string]$Game, [string]$Catalog) {
    $info = Get-Content -LiteralPath $Catalog -Raw -Encoding UTF8 | ConvertFrom-Json
    $gameHashes = @{}
    $authored = @{}
    foreach ($p in $info.sources.PSObject.Properties) { $gameHashes[$p.Value] = $p.Name }
    foreach ($p in $info.files.PSObject.Properties) {
        if ($p.Value[0] -in 'copy','model','mix','derived') { $gameHashes[$p.Value[2]] = $p.Name }
        if ($p.Value[0] -in 'art','audio','vehicle','authored','motion','sidecar') {
            $authored[$p.Name] = $p.Value[2]
        }
    }
    foreach ($p in $info.native.PSObject.Properties) { $gameHashes[$p.Value] = $p.Name }
    $sizes = @{}
    $staged = @{}
    foreach ($file in Get-ChildItem -LiteralPath $Stage -File -Force -Recurse) {
        $hash = (Get-FileHash -LiteralPath $file.FullName).Hash
        if ($gameHashes[$hash]) { throw "Game asset or derived file in stage: $($gameHashes[$hash])" }
        $sizes[$file.Length] = $true
        $staged[$hash] = $file.Name
    }
    if (!$Game) { throw 'Set TR123_GAME or pass -Game for the stock content check' }
    foreach ($number in 1,2,3) {
        foreach ($dir in 'DATA','ITEM','TEX','SFX','TRACKS','FMV','PIX','TEXT','CUTS','') {
            $base = "$Game\$number\$dir"
            if (!(Test-Path -LiteralPath $base)) {
                if ($dir -in 'DATA','ITEM','TEX','SFX') { throw "Missing game folder $number\$dir" }
                continue
            }
            foreach ($file in Get-ChildItem -LiteralPath $base -File) {
                if (!$sizes.ContainsKey($file.Length) -or $file.Extension -in '.pfx','.key','.pem','.ini') { continue }
                if (!$dir -and $file.Name -notmatch '^tomb[123](_orig)?\.dll$') { continue }
                if ($number -eq 1 -and !$dir -and $file.Name -eq 'tomb1.dll' -and
                    (Test-Path -LiteralPath "$base\tomb1_orig.dll")) { continue }
                $hash = (Get-FileHash -LiteralPath $file.FullName).Hash
                # A developer may still have the tested TRR artwork installed.
                # Skip only its registered TR1 output path and exact reviewed hash.
                if ($number -eq 1 -and $authored["$dir/$($file.Name)"] -eq $hash) { continue }
                if ($staged[$hash]) { throw "Matches installed game content: $number/$dir/$($file.Name) ($($staged[$hash]))" }
            }
        }
    }
}
