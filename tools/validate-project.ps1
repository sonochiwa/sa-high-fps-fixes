$ErrorActionPreference = 'Stop'

$projectRoot = Split-Path $PSScriptRoot -Parent
$configPath = Join-Path $projectRoot 'Config\HighFpsFixes.ini'
# The English INI is embedded directly by HighFpsFixes.rc.
$utf8 = [Text.UTF8Encoding]::new($false, $true)
$english = [IO.File]::ReadAllLines($configPath, $utf8)
$header = $english[0]
if ($header -notmatch '^# High FPS Fixes v(?<version>\d+\.\d+\.\d+)$') {
    throw "Invalid version header in $configPath"
}
$version = $Matches.version

# A physics key controls both the installer and the rate. The
# reference table is indexed by the enum. The INI can group keys independently.
$keys = @{}
$switches = @{}
$overrides = @()
$section = ''
$sections = @{}
for ($i = 0; $i -lt $english.Count; $i++) {
    $line = $english[$i]
    if ($line -match '^\[(\w+)\]$') {
        $section = $Matches[1]
        if ($sections.ContainsKey($section)) { throw "Duplicate INI section $line" }
        $sections[$section] = $true
        if ($i + 1 -ge $english.Count -or $english[$i + 1] -notmatch '^# \w') {
            throw "Missing instructions for $line."
        }
        continue
    }
    if ($line -match '^\s*(#.*)?$') { continue }
    if ($line -notmatch '\s+# \S') { throw "Missing setting description on line $($i + 1)." }
    $line = ($line -split '#', 2)[0].TrimEnd()
    if (!$section -or $line -notmatch '^(\w+) = (true|false|inherit|off|\d+%?)$') { throw "Invalid INI line $line" }
    $key, $value = $Matches[1], $Matches[2]
    $valid = switch ($section) {
        'framerate' { $value -eq 'off' -or ($value -match '^\d+$' -and [int]$value -in 20..1000) }
        'physics' {
            $max = if ($key -eq 'parachuteFlight') { 120 } else { 1000 }
            $value -in 'inherit','off' -or ($value -match '^\d+$' -and [int]$value -in 30..$max)
        }
        'response' { $value -eq 'off' -or ($value -match '^\d+$' -and [int]$value -ge 10 -and [int]$value -le 10000) }
        'tuning' { $value -match '^\d+%$' -and [int]$value.TrimEnd('%') -in 0..100 }
        default {
            if ($section -eq 'general' -and $key -eq 'targetFPS') {
                $value -match '^\d+$' -and [int]$value -in 30..1000
            } else {
                $value -in 'true','false'
            }
        }
    }
    if (!$valid) { throw "Invalid default in [$section] $line" }
    $id = "$section.$key"
    if ($keys.ContainsKey($id)) { throw "Duplicate INI key $id" }
    $keys[$id] = $value
    if ($section -eq 'physics') {
        $overrides += $key
    }
    elseif ($value -in 'false','true') { $switches[$key] = 1 + $switches[$key] }
}

# Translations must preserve the layout, keys and values of the embedded INI.
foreach ($locale in 'ru', 'pt-BR') {
    $localizedPath = Join-Path $projectRoot "Config\locales\$locale\HighFpsFixes.ini"
    $lines = [IO.File]::ReadAllLines($localizedPath, $utf8)
    if ($lines.Count -ne $english.Count) { throw "$locale INI layout differs from English." }
    if ($lines[0] -cne $header) { throw "$locale INI version differs from English." }
    for ($i = 1; $i -lt $lines.Count; $i++) {
        $base = $english[$i] -split '#', 2
        $local = $lines[$i] -split '#', 2
        if ($base[0].TrimEnd() -cne $local[0].TrimEnd() -or
            ($base[1] -and ([string]::IsNullOrWhiteSpace($local[1]) -or
            ($base[1] -notmatch '^ =' -and $base[1] -ceq $local[1])))) {
            throw "$locale INI has a missing translation or different setting on line $($i + 1)."
        }
    }
}

$installers = [IO.File]::ReadAllText((Join-Path $projectRoot 'src\HighFpsFixes.cpp'))
foreach ($key in $overrides) {
    if ($switches.ContainsKey($key) -or !$installers.Contains('{"physics", "' + $key + '",')) {
        throw "Missing physics installer or redundant switch for $key."
    }
}
$list = [IO.File]::ReadAllText((Join-Path $projectRoot 'src\core\mechanics.inc'))
$names = @([regex]::Matches($list, '(?m)^HFF_MECHANIC\((\w+)\)') | ForEach-Object { $_.Groups[1].Value })
if (!$overrides.Count -or (Compare-Object $names $overrides -CaseSensitive)) {
    throw 'The [physics] keys and list of mechanics must match.'
}

# All direct settings and fix registration entries must belong to the INI.
$used = @{}
foreach ($file in Get-ChildItem (Join-Path $projectRoot 'src') -Filter *.cpp -Recurse) {
    $text = [IO.File]::ReadAllText($file.FullName)
    $pattern = '(?:Read(?:Number|Setting)\(\s*|^\s*\{\s*)"(\w+)",\s*"(\w+)"'
    foreach ($match in [regex]::Matches($text, "(?m)$pattern")) {
        $used[$match.Groups[1].Value + '.' + $match.Groups[2].Value] = $true
    }
    foreach ($match in [regex]::Matches($text, 'ReadStrength\("(\w+)"')) {
        $used['tuning.' + $match.Groups[1].Value] = $true
    }
}
foreach ($id in $used.Keys) { if (!$keys.ContainsKey($id)) { throw "Unknown setting referenced in source $id." } }
foreach ($id in $keys.Keys) { if (!$used.ContainsKey($id)) { throw "Unused setting $id." } }

$versionHeader = [IO.File]::ReadAllText((Join-Path $projectRoot 'src\version.h'))
if (-not $versionHeader.Contains("#define PLUGIN_VERSION `"$version`"")) {
    throw 'src\version.h does not match the canonical INI version.'
}

$changelog = Get-Content -LiteralPath (Join-Path $projectRoot 'CHANGELOG.md')
if (-not ($changelog -contains "## $version")) {
    throw "CHANGELOG.md has no section for $version."
}

$projectPath = Join-Path $projectRoot 'src\HighFpsFixes.vcxproj'
[xml]$project = Get-Content -LiteralPath $projectPath -Raw
$listed = @{}
foreach ($node in $project.SelectNodes("//*[local-name()='ClCompile' or local-name()='ClInclude']")) {
    if ($node.Include) {
        $listed[$node.Include.ToLowerInvariant()] = $true
    }
}

$sourceRoot = Join-Path $projectRoot 'src'
foreach ($file in Get-ChildItem -LiteralPath $sourceRoot -File -Recurse | Where-Object { $_.Extension -in '.cpp', '.h' }) {
    $relative = $file.FullName.Substring($sourceRoot.Length + 1)
    if (-not $listed.ContainsKey($relative.ToLowerInvariant())) {
        throw "$relative is not listed in HighFpsFixes.vcxproj."
    }
    $lineCount = ([IO.File]::ReadAllLines($file.FullName)).Length
    $limit = if ($file.Extension -eq '.h') { 300 } else { 500 }
    if ($lineCount -gt $limit) {
        throw "$relative has grown to $lineCount lines; split it."
    }
}

Write-Host "Project structure is valid for High FPS Fixes v$version."
