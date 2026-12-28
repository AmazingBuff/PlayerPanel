[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateSet('n0', 'genctx')]
    [string]$Mode,
    [string]$InstallDir = 'E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins',
    [string]$TemplateDir = $PSScriptRoot
)

$ErrorActionPreference = 'Stop'

if (Get-Process -Name 'SkyrimSE' -ErrorAction SilentlyContinue) {
    throw 'SkyrimSE.exe is running. Exit the game completely before switching CharacterPanel.ini.'
}

function Get-Sha256Hex {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Path
    )

    $sha = [System.Security.Cryptography.SHA256]::Create()
    try {
        $stream = [System.IO.File]::OpenRead($Path)
        try {
            $bytes = $sha.ComputeHash($stream)
        } finally {
            $stream.Dispose()
        }
        return ([System.BitConverter]::ToString($bytes)).Replace('-', '')
    } finally {
        $sha.Dispose()
    }
}

function Get-CanonicalTemplateLines {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Path,
        [Parameter(Mandatory = $true)]
        [ValidateSet('n0', 'genctx')]
        [string]$TemplateMode
    )

    $utf8 = [System.Text.UTF8Encoding]::new($false)
    $text = [System.IO.File]::ReadAllText($Path, $utf8)
    $withoutCrLf = $text.Replace("`r`n", '')
    if ($withoutCrLf.Contains("`n") -or $withoutCrLf.Contains("`r")) {
        throw "Template must use CRLF line endings exclusively: $Path"
    }

    $expected = [System.Collections.Generic.Dictionary[string, string]]::new([System.StringComparer]::Ordinal)
    $expected['NativeQueryPredictionProbe'] = if ($TemplateMode -eq 'n0') { 'false' } else { 'true' }
    $expected['NativeQueryPredictionTrials'] = if ($TemplateMode -eq 'n0') { '1' } else { '3' }
    $expected['NativeQueryGenericContextProbe'] = if ($TemplateMode -eq 'n0') { 'false' } else { 'true' }

    $seen = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::Ordinal)
    $canonical = [System.Collections.Generic.List[string]]::new()
    $section = ''
    foreach ($line in ($text -split "`r`n")) {
        if ($line -match '^\[([^\]]+)\]$') {
            $section = $Matches[1]
            [void]$canonical.Add($line)
            continue
        }

        $eq = $line.IndexOf([char]'=')
        if ($eq -gt 0) {
            $key = $line.Substring(0, $eq)
            if ($expected.ContainsKey($key)) {
                if (-not $seen.Add($key)) {
                    throw "Duplicate key '$key' in template: $Path"
                }
                if ($section -ine 'Experiment') {
                    throw "Key '$key' must be under [Experiment]: $Path"
                }
                $expectedLine = "$key=$($expected[$key])"
                if ($line -cne $expectedLine) {
                    throw "Template $Path has '$line'; expected '$expectedLine' for mode $TemplateMode"
                }
                [void]$canonical.Add("$key=<MODE>")
                continue
            }
        }
        [void]$canonical.Add($line)
    }

    foreach ($key in $expected.Keys) {
        if (-not $seen.Contains($key)) {
            throw "Missing required key '$key' in template: $Path"
        }
    }
    return $canonical.ToArray()
}

function Assert-TemplatePair {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Root
    )

    $n0Path = Join-Path $Root 'CharacterPanel-n0.ini'
    $genctxPath = Join-Path $Root 'CharacterPanel-genctx.ini'
    if (-not (Test-Path -LiteralPath $n0Path -PathType Leaf)) {
        throw "Template INI not found: $n0Path"
    }
    if (-not (Test-Path -LiteralPath $genctxPath -PathType Leaf)) {
        throw "Template INI not found: $genctxPath"
    }

    [string[]]$n0Lines = @(Get-CanonicalTemplateLines -Path $n0Path -TemplateMode 'n0')
    [string[]]$genctxLines = @(Get-CanonicalTemplateLines -Path $genctxPath -TemplateMode 'genctx')
    if ($n0Lines.Count -ne $genctxLines.Count) {
        throw 'Template pair differs outside the allowed 3 keys (line count mismatch).'
    }
    for ($i = 0; $i -lt $n0Lines.Count; $i++) {
        if ($n0Lines[$i] -cne $genctxLines[$i]) {
            throw "Template pair differs outside the allowed 3 keys at line $($i + 1)."
        }
    }
}

function Read-ExperimentModeValues {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Path
    )

    $utf8 = [System.Text.UTF8Encoding]::new($false)
    $text = [System.IO.File]::ReadAllText($Path, $utf8)
    $section = ''
    $seenProbe = $false
    $seenTrials = $false
    $seenGeneric = $false
    $predictionProbe = $null
    $predictionTrials = $null
    $genericContextProbe = $null

    foreach ($line in ($text -split "`r`n")) {
        if ($line -match '^\[([^\]]+)\]$') {
            $section = $Matches[1]
            continue
        }
        if ($section -ine 'Experiment') {
            continue
        }

        $eq = $line.IndexOf([char]'=')
        if ($eq -le 0) {
            continue
        }
        $key = $line.Substring(0, $eq)
        $value = $line.Substring($eq + 1)
        if ($key -ceq 'NativeQueryPredictionProbe') {
            if ($seenProbe) {
                throw "Duplicate key 'NativeQueryPredictionProbe' under [Experiment]: $Path"
            }
            $seenProbe = $true
            $predictionProbe = $value
        } elseif ($key -ceq 'NativeQueryPredictionTrials') {
            if ($seenTrials) {
                throw "Duplicate key 'NativeQueryPredictionTrials' under [Experiment]: $Path"
            }
            $seenTrials = $true
            $predictionTrials = $value
        } elseif ($key -ceq 'NativeQueryGenericContextProbe') {
            if ($seenGeneric) {
                throw "Duplicate key 'NativeQueryGenericContextProbe' under [Experiment]: $Path"
            }
            $seenGeneric = $true
            $genericContextProbe = $value
        }
    }

    if (-not $seenProbe) {
        throw "Missing key 'NativeQueryPredictionProbe' under [Experiment]: $Path"
    }
    if (-not $seenTrials) {
        throw "Missing key 'NativeQueryPredictionTrials' under [Experiment]: $Path"
    }
    if (-not $seenGeneric) {
        throw "Missing key 'NativeQueryGenericContextProbe' under [Experiment]: $Path"
    }

    return [pscustomobject]@{
        PredictionProbe = $predictionProbe
        PredictionTrials = $predictionTrials
        GenericContextProbe = $genericContextProbe
    }
}

if ([string]::IsNullOrWhiteSpace($TemplateDir)) {
    $TemplateDir = $PSScriptRoot
}
if ([string]::IsNullOrWhiteSpace($TemplateDir)) {
    throw 'TemplateDir must not be empty.'
}
if ([string]::IsNullOrWhiteSpace($InstallDir)) {
    throw 'InstallDir must not be empty.'
}

Assert-TemplatePair -Root $TemplateDir

$templateName = "CharacterPanel-$Mode.ini"
$src = Join-Path $TemplateDir $templateName
$dst = Join-Path $InstallDir 'CharacterPanel.ini'

if (-not (Test-Path -LiteralPath $src -PathType Leaf)) {
    throw "Template INI not found: $src"
}
if (-not (Test-Path -LiteralPath $InstallDir -PathType Container)) {
    throw "Install directory not found: $InstallDir"
}
if (Test-Path -LiteralPath $dst -PathType Container) {
    throw "Target INI path is a directory: $dst"
}

$templateHash = Get-Sha256Hex -Path $src
$targetExisted = Test-Path -LiteralPath $dst -PathType Leaf
$beforeHash = if ($targetExisted) { Get-Sha256Hex -Path $dst } else { $null }

if (Get-Process -Name 'SkyrimSE' -ErrorAction SilentlyContinue) {
    throw 'SkyrimSE.exe started running before the copy. INI was not changed.'
}

Copy-Item -LiteralPath $src -Destination $dst -Force

$afterHash = Get-Sha256Hex -Path $dst
if ($afterHash -cne $templateHash) {
    throw "Post-copy SHA256 mismatch: template=$templateHash target=$afterHash"
}

$values = Read-ExperimentModeValues -Path $dst
$expectedProbe = if ($Mode -eq 'n0') { 'false' } else { 'true' }
$expectedTrials = if ($Mode -eq 'n0') { '1' } else { '3' }
if ($values.PredictionProbe -cne $expectedProbe -or
    $values.PredictionTrials -cne $expectedTrials -or
    $values.GenericContextProbe -cne $expectedProbe) {
    throw "Copied INI keys do not match mode $Mode."
}

Write-Output "Mode=$Mode"
Write-Output "Template=$src"
Write-Output "TemplateSHA256=$templateHash"
Write-Output "Target=$dst"
if ($targetExisted) {
    Write-Output "TargetBeforeSHA256=$beforeHash"
}
Write-Output "TargetAfterSHA256=$afterHash"
Write-Output "NativeQueryPredictionProbe=$($values.PredictionProbe)"
Write-Output "NativeQueryPredictionTrials=$($values.PredictionTrials)"
Write-Output "NativeQueryGenericContextProbe=$($values.GenericContextProbe)"
