# Build the same cast and action identifiers used by the optional companion.
param([Parameter(Mandatory=$true)][string]$OutputDir)
$ErrorActionPreference = 'Stop'
$styles = 'Watch','Trade','Transport','Craft','Visitor','Office','Quiet'
$cast = Get-Content -LiteralPath "$PSScriptRoot\residents.json" -Raw -Encoding UTF8 | ConvertFrom-Json
$rows = foreach ($role in $cast.PSObject.Properties) {
    if ($role.Name -cnotmatch '^[a-z0-9_]{1,47}$') { throw 'Invalid resident ID' }
    if ($role.Value.style -cnotin $styles) { throw "Unknown style for $($role.Name)" }
    $traits = foreach ($key in 'courage','aggression','warmth') {
        $v = $role.Value.$key
        if (($v -isnot [int] -and $v -isnot [long]) -or $v -lt 0 -or $v -gt 100) {
            throw "Invalid $key for $($role.Name)"
        }
        $v
    }
    '    {"' + $role.Name + '", {{' + ($traits -join ',') + '}, daily::' + $role.Value.style + '}},'
}
$topics = Get-Content -LiteralPath "$PSScriptRoot\topics.json" -Raw -Encoding UTF8 | ConvertFrom-Json
$topicRows = foreach ($topic in 'expertise','past','temperament','age','job','recurrence') {
    if (!$topics.$topic.Count) { throw "Missing topic $topic" }
    foreach ($phrase in $topics.$topic) {
        if (!$phrase -or $phrase -match '[\x00-\x1F"\\]') { throw "Check phrase in $topic" }
        '    {TopicId::' + $topic + ', L"' + $phrase + '"},'
    }
}
[IO.File]::WriteAllText("$OutputDir\resident_topics.inc", ($topicRows -join [char]10) + [char]10, [Text.UTF8Encoding]::new($true))
$profiles = @{}
foreach ($file in 'core','streets','neighbours') {
    $part = Get-Content -LiteralPath "$PSScriptRoot\biographies\$file.json" -Raw -Encoding UTF8 | ConvertFrom-Json
    foreach ($entry in $part.PSObject.Properties) {
        if (!$cast.($entry.Name) -or $profiles.ContainsKey($entry.Name)) { throw "Unknown or duplicate biography $($entry.Name)" }
        $profiles[$entry.Name] = $entry.Value
    }
}
$interests = @{duty='Duty'; people='People'; danger='Danger'; conflict='Conflict'; gossip='Gossip'}
$biographies = foreach ($role in $cast.PSObject.Properties) {
    $bio = $profiles[$role.Name]
    if (!$bio -or ($bio.age -isnot [int] -and $bio.age -isnot [long]) -or $bio.age -lt 16 -or $bio.age -gt 105 -or
        $bio.focus -cnotin $interests.Keys) {throw "Check biography for $($role.Name)"}
    $translations = foreach ($lang in 'en','ko') {
        if ($bio.$lang.Count -ne 4) { throw "Expected four $lang biography lines for $($role.Name)" }
        $lines = foreach ($sentence in $bio.$lang) {
            if ($sentence -isnot [string] -or !$sentence.Trim() -or $sentence.Length -gt 92 -or
                $sentence -match '[\x00-\x1F]' -or [Text.Encoding]::UTF8.GetByteCount($sentence) -gt 150) {
                throw "Check $lang biography for $($role.Name)"
            }
            'L"' + $sentence.Replace('\','\\').Replace('"','\"') + '"'
        }
        '{' + ($lines -join ',') + '}'
    }
    $traits = $role.Value
    '    {"' + $role.Name + '", {' + $bio.age + ', {Focus::' + $interests[$bio.focus] + ',' +
        $traits.courage + ',' + $traits.aggression + ',' + $traits.warmth + '}, {' + ($translations -join ',') + '}}},'
}
[IO.File]::WriteAllText("$OutputDir\resident_bios.inc", ($biographies -join [char]10) + [char]10, [Text.UTF8Encoding]::new($true))
$voices = (Get-Content -LiteralPath "$PSScriptRoot\speech.json" -Encoding UTF8 -Raw | ConvertFrom-Json).residents
$addresses = foreach ($role in $cast.PSObject.Properties) {
    $entry = $voices.($role.Name).ko
    if (!$entry.calls) {continue}
    foreach ($pair in $entry.calls.PSObject.Properties) {
        if (!$cast.($pair.Name) -or $pair.Value -match '[\x00-\x1F"\\]') { throw 'Invalid form of address' }
        '    {"' + $role.Name + '/' + $pair.Name + '", L"' + $pair.Value + '"},'
    }
}
[IO.File]::WriteAllText("$OutputDir\resident_calls.inc", ($addresses -join [char]10) + [char]10, [Text.UTF8Encoding]::new($true))
$namesForUI = foreach ($role in $cast.PSObject.Properties) {
    $first = $role.Value.name.Split(' ')[0] -replace "[^a-zA-Z'-]",""
    $ko = $voices.($role.Name).ko.name
    if (!$first -or !$ko -or $ko -match '[\x00-\x1F"\\]') { throw 'Check cast name' }
    '    {"' + $role.Name + '", {"' + $first + '", daily::' + $role.Value.style + ', L"' + $ko + '"}},'
}
[IO.File]::WriteAllText("$OutputDir\resident_names.inc", ($namesForUI -join [char]10) + [char]10, [Text.UTF8Encoding]::new($true))
function Convert-ResidentMoves([string]$Moves) {
    $steps = $Moves.Split(';')
    if ($steps.Count -gt 3) { throw 'Too many beats' }
    $values = foreach ($step in $steps) {
        if ($step -cnotmatch '^([A-Z][a-zA-Z]+) ([1-9][0-9]{1,2})$') { throw "Invalid beat $step" }
        '{street::' + $Matches[1] + ',' + $Matches[2] + '}'
    }
    '{' + ($values -join ',') + '}'
}
$catalog = Get-Content -LiteralPath "$PSScriptRoot\actions.json" -Raw -Encoding UTF8 | ConvertFrom-Json
$exchanges = Get-Content -LiteralPath "$PSScriptRoot\exchanges.json" -Raw -Encoding UTF8 | ConvertFrom-Json
$dialogue = foreach ($a in $catalog) {
    if ($a.when -ne 'Pair') {continue}
    $key = [string]$a.id
    $lines = $exchanges.$key
    if ($lines.Count -ne 3){throw "Missing exchanges for $key"}
    foreach ($pair in $lines) {
        if ($pair.Count -ne 4){throw 'Two bilingual turns required'}
        $words = foreach ($line in $pair) {
            if (!$line -or $line.Length -gt 76 -or $line -match '[\x00-\x1F"\\]'){throw 'Invalid exchange'}
            'L"' + $line + '"'
        }
        '    {' + $key + ',{' + ($words -join ',') + '}},'
    }
}
[IO.File]::WriteAllText("$OutputDir\resident_lines.inc", ($dialogue -join [char]10) + [char]10, [Text.UTF8Encoding]::new($true))
$arms = Get-Content -LiteralPath "$PSScriptRoot\hands.json" -Raw -Encoding UTF8 | ConvertFrom-Json
$limits = @{}
foreach ($key in 'fixed','free7','free10') {
    $chain = @{fixed=0;free7=7;free10=10}[$key]
    foreach ($id in $arms.$key) {
        if ($id -isnot [int] -or $id -le 0 -or $id -ge 256 -or $limits.ContainsKey($id)) { throw "Invalid hand rule $id" }
        $limits[$id] = $chain
    }
}
$cases = foreach ($id in ($limits.Keys | Sort-Object)) { "    case $id`:return " + $limits[$id] + ';' }
[IO.File]::WriteAllText("$OutputDir\resident_arms.inc", ($cases -join [char]10) + [char]10, [Text.Encoding]::ASCII)
$names = @{}
$index = 0
$actions = foreach ($a in $catalog) {
    $index++
    if ($index -gt 64 -or $a.id -isnot [int] -or $a.id -ne $index -or $a.name -cnotmatch '^[a-z_]{2,36}$' -or $names[$a.name]) {
        throw "Invalid or duplicate action $index"
    }
    $names[$a.name] = 1
    $roles = $a.roles.Split(' ')
    foreach ($r in $roles) { if ($r -cnotin $styles) { throw "Unknown style $r" } }
    if ($a.hands -isnot [int] -or $a.hands -notin 0,1,2 -or $a.when -cnotin 'Solo','Meet','Tense','Pair','Seat','Market','Clock','Memorial','Phone','Coast','Purchase','SaleDesk','Telephone' -or
        (($a.when -eq 'Pair') -ne [bool]$a.reply)) { throw "Invalid conditions for $($a.name)" }
    $clip = 'nullptr'
    if ($a.clip) {
        if ($a.clip -cnotmatch '^[a-z][a-z0-9_]{0,39}$') { throw "Invalid clip for $($a.name)" }
        $clip = '"daily.' + $a.clip + '"'
    }
    $lead = Convert-ResidentMoves $a.moves
    $answer = if ($a.reply) { Convert-ResidentMoves $a.reply } else { '{}' }
    '    {' + $index + ',"' + $a.name + '",' + $a.when + ',' + $a.hands + ',' + ($roles -join '|') + ',' + $lead + ',' + $answer + ',' + $clip + '},'
}
if (!$index) { throw 'Empty action library' }
[IO.File]::WriteAllText("$OutputDir\resident_traits.inc", ($rows -join [char]10) + [char]10, [Text.Encoding]::ASCII)
[IO.File]::WriteAllText("$OutputDir\resident_actions.inc", ($actions -join [char]10) + [char]10, [Text.Encoding]::ASCII)
