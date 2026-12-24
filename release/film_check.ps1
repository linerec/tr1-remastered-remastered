# The films of the third archive: only the reviewed files, whole, and each set and model with its origin. Used by package.ps1.
# laras_home/film_release.json is the list: { "files": { "NAME.film": sha256, "sets/NAME/city.trc": sha256, ... },
#                                             "origin": { "sets/NAME": "who made its pictures and with what", ... } }
# pictures/NAME.bc7 are those that several sets and models share (laras_home/films/share.py); their origin is that of whoever wears them.
# What the live level needs of trr_films (the entrance on the hill) is in the archive of Lara's Home and may not be in this one: a later
# version of the films would lay another file over it. Otherwise nothing here has to do with Lara's Home.
function Assert-Films([string]$directory, [string]$list, [string]$catalog = '') {
    $home_ = if ($catalog) { Get-HomeNeeds $catalog } else { @{} }
    if (-not (Test-Path -LiteralPath $list)) { throw 'laras_home\film_release.json is missing' }
    $plan = Get-Content -LiteralPath $list -Raw -Encoding UTF8 | ConvertFrom-Json
    $want = @{}
    foreach ($p in $plan.files.PSObject.Properties) {
        if ($p.Name -cnotmatch '^(?:[a-z0-9_]+\.film|sets/[a-z0-9_]+/(?:city\.trc|city\.tex|marks\.json)|models/[a-z0-9_]+\.(?:fmd|ppl)|pictures/[0-9a-f]{32}\.bc7|sounds/[a-z0-9_]+\.ogg|sounds/sounds\.txt)$' -or
            $p.Value -cnotmatch '^[0-9a-f]{64}$') { throw "Not a file of a film: $($p.Name)" }
        if ($home_["trr_films/$($p.Name)"]) { throw "Belongs to Lara's Home, not to the films: $($p.Name)" }
        $want[$p.Name] = $p.Value
        $of = if ($p.Name -match '^(sets/[^/]+)/') { $Matches[1] } elseif ($p.Name -match '^(models/[^.]+)') { $Matches[1] } elseif ($p.Name -like 'sounds/*') { 'sounds' } else { '' }
        if ($of -and -not ($plan.origin.PSObject.Properties | Where-Object { $_.Name -ceq $of -and $_.Value })) { throw "No origin noted: $of" }
    }
    if (-not @($want.Keys | Where-Object { $_ -like '*.film' })) { throw 'No film in the list' }
    $root = (Resolve-Path -LiteralPath $directory).Path.TrimEnd('\')
    $have = @(Get-ChildItem -LiteralPath $root -Recurse -File)
    foreach ($f in $have) {
        $name = $f.FullName.Substring($root.Length + 1).Replace('\', '/')
        if (-not $want.ContainsKey($name)) { throw "Unreviewed film file: $name" }
        if ((Get-FileHash -LiteralPath $f.FullName).Hash -ne $want[$name]) { throw "Not the reviewed film file: $name" }
        if ($f.Extension -in '.film', '.json', '.txt') {
            $text = [IO.File]::ReadAllText($f.FullName)
            if ($text -match '(?i)\b[a-z]:[\\/]|\bjobs[\\/]|\btrr_(work|big)\b') { throw "A path of the workshop in $name" }
            if ($f.Extension -eq '.film') {
                if ($text -cnotmatch "(?m)^film\s+$([regex]::Escape($f.BaseName))\s*(#.*)?`r?$") { throw "$name is not the film of that name" }
                foreach ($m in [regex]::Matches($text, '(?m)^\s*set\s+(?!(?:home|kingsmere)\b)([a-z0-9_]+)')) {
                    foreach ($part in 'city.trc', 'city.tex') {
                        if (-not $want.ContainsKey("sets/$($m.Groups[1].Value)/$part")) { throw "$name needs the set $($m.Groups[1].Value)" }
                    }
                }
            }
        }
    }
    if ($have.Count -ne $want.Count) { throw "Film files missing: $(($want.Keys | Where-Object { -not (Test-Path -LiteralPath (Join-Path $root $_)) }) -join ', ')" }
}
