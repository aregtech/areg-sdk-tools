# sm-check.ps1 - compact build verdict.
# Builds the target and prints a short PASS/FAIL summary instead of full Ninja/MSVC output.
# Usage:
#   pwsh -NoProfile -File tools/intern/sm-check.ps1
#   ... -Target lusan -BuildDir build/debug -Lint     (-Lint: also check changed files for non-ASCII)
# Without -BuildDir the newest configured folder under build/ is used. The full log is written there.
# Exit code: 0 = build ok, 1 = build failed, 2 = build ok but lint findings.

param(
    [string]$Target   = "lusan",
    [string]$BuildDir = "",
    [int]$Jobs        = 20,
    [int]$MaxErrors   = 15,
    [int]$MaxWarnings = 10,
    [switch]$Lint
)

$ErrorActionPreference = "Continue"
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
Set-Location $repo

if ([string]::IsNullOrEmpty($BuildDir))
{
    $cache = Get-ChildItem -Path (Join-Path $repo "build") -Filter CMakeCache.txt -Recurse -Depth 1 -File -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if (-not $cache)
    {
        Write-Output "BUILD: FAIL | no configured build folder under build/, pass -BuildDir"
        exit 1
    }
    $BuildDir = $cache.DirectoryName
}
$log = Join-Path $BuildDir "sm-check-last.log"

# The first Python 3 that runs. A name on PATH may be a stub that only offers to install Python.
$python = $null
foreach ($candidate in @("python3", "python", "py"))
{
    if (Get-Command $candidate -ErrorAction SilentlyContinue)
    {
        & $candidate --version *> $null
        if ($LASTEXITCODE -eq 0) { $python = $candidate; break }
    }
}

# The rule numbers are decided in sources\lusan\res\schema\rules.xml and the constants are
# generated from it. Run before the compile so the sources being built already agree with the
# registry. A stale generated file is regenerated and reported; only a structural fault -- a rule
# reported under a bare number, a row that understates the documents it reaches -- stops the run.
$rulesTool = Join-Path $PSScriptRoot 'rules/rules.py'
$rulesLine = ''
if ($python -and (Test-Path $rulesTool))
{
    $rulesOut = & $python $rulesTool 2>&1
    $rulesExit = $LASTEXITCODE
    if ($rulesExit -ne 0)
    {
        $rulesOut | ForEach-Object { Write-Output $_ }
        Write-Output 'BUILD: FAIL | the rule registry and the sources disagree'
        exit 1
    }

    @($rulesOut | Where-Object { $_ -match '^(SKIPPED|CHANGED|COVERAGE|ORPHAN|LITERAL|DOCUMENTS|MISMATCH):' }) |
        ForEach-Object { Write-Output $_ }

    $rulesLine = ' | ' + (@($rulesOut | Where-Object { $_ -match '^RULES:' }) | Select-Object -Last 1)
}

# A shell started outside a Visual Studio prompt -- a WSL session, for instance -- carries no
# INCLUDE, and every compile then fails on <type_traits>. Import the toolchain in that case.
$vswhere = if (${env:ProgramFiles(x86)}) { Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe" } else { "" }
if ([string]::IsNullOrEmpty($env:INCLUDE) -and $vswhere -and (Test-Path $vswhere))
{
    $vsDir  = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $vcvars = if ($vsDir) { Join-Path $vsDir "VC\Auxiliary\Build\vcvars64.bat" } else { "" }
    if ($vcvars -and (Test-Path $vcvars))
    {
        cmd /c "`"$vcvars`" >nul 2>&1 && set" | ForEach-Object {
            if ($_ -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($matches[1], $matches[2]) }
        }
    }
}

$sw = [System.Diagnostics.Stopwatch]::StartNew()
cmake --build $BuildDir --target $Target -j $Jobs 2>&1 | Out-File -FilePath $log -Encoding utf8
$buildExit = $LASTEXITCODE
$sw.Stop()

$lines    = Get-Content $log
$errRx    = '(?:\berror\b\s+(?:C\d+|LNK\d+|MSB\d+))|(?:^FAILED:)|(?:\bfatal error\b)|(?:CMake Error)'
$warnRx   = '\bwarning\b\s+(?:C\d+|LNK\d+|MSB\d+)'
$errors   = @($lines | Select-String -Pattern $errRx  | ForEach-Object { $_.Line.Trim() } | Select-Object -Unique)
$warnings = @($lines | Select-String -Pattern $warnRx | ForEach-Object { $_.Line.Trim() } | Select-Object -Unique)

$verdict = if ($buildExit -eq 0) { "PASS" } else { "FAIL" }
Write-Output "BUILD: $verdict | target=$Target | errors=$($errors.Count) warnings=$($warnings.Count) | $([int]$sw.Elapsed.TotalSeconds)s$rulesLine"

if ($errors.Count -gt 0) {
    Write-Output "--- errors (first $MaxErrors) ---"
    $errors | Select-Object -First $MaxErrors | ForEach-Object { Write-Output $_ }
    if ($errors.Count -gt $MaxErrors) { Write-Output "... +$($errors.Count - $MaxErrors) more, see $log" }
}
if ($warnings.Count -gt 0) {
    Write-Output "--- warnings (first $MaxWarnings) ---"
    $warnings | Select-Object -First $MaxWarnings | ForEach-Object { Write-Output $_ }
    if ($warnings.Count -gt $MaxWarnings) { Write-Output "... +$($warnings.Count - $MaxWarnings) more, see $log" }
}
Write-Output "full log: $log"

$lintFindings = 0
if ($Lint) {
    Write-Output "--- lint ---"
    # ASCII-only rule: scan code files changed or added in the git working tree.
    # Legacy files with pre-existing non-ASCII are out of scope until an explicit cleanup.
    $codeExt = @(".cpp",".hpp",".h",".c",".ps1",".py",".sh",".bat",".cmake",".json",".yaml",".yml",".qss",".txt")
    $changed = @(git -C $repo diff --name-only HEAD 2>$null) + @(git -C $repo ls-files --others --exclude-standard 2>$null) | Select-Object -Unique
    foreach ($relPath in $changed) {
        if ([string]::IsNullOrWhiteSpace($relPath)) { continue }
        $ext = [IO.Path]::GetExtension($relPath).ToLower()
        $name = [IO.Path]::GetFileName($relPath)
        if (($codeExt -notcontains $ext) -and ($name -ne "CMakeLists.txt")) { continue }
        if ($ext -eq ".txt" -and $name -ne "CMakeLists.txt") { continue }
        $full = Join-Path $repo $relPath
        if (-not (Test-Path $full -PathType Leaf)) { continue }
        # A string the user reads may carry any symbol; a comment or an identifier may not.
        # A tr() / translate() literal is therefore skipped, and so is the byte order mark
        # that MSVC needs in order to read such a literal as UTF-8.
        $raw = [System.IO.File]::ReadAllText($full)
        $lines = $raw -split "`n"
        $badCount = 0
        $codes = @()
        for ($i = 0; $i -lt $lines.Count; $i++) {
            $line = $lines[$i]
            if ($i -eq 0) { $line = $line -replace "^$([char]0xFEFF)", "" }
            if ($line -match 'tr\s*\(|translate\s*\(') { $line = $line -replace '"[^"]*"', '""' }
            # Units and signs of values are allowed in a comment and in a string:
            # degree, micro, ohm, square, cubic, per mille, plus-minus, times, divided, dot, minus,
            # comparison signs, root, infinity, sum, delta and the fractions.
            $line = [regex]::Replace($line, '"[^"]*"|//.*$|^\s*/?\*.*$|^\s*#.*$', { param($m) $m.Value -replace '[\u00B0\u00B5\u03BC\u03A9\u2126\u00B2\u00B3\u2030\u00B1\u00D7\u00F7\u00B7\u2212\u2264\u2265\u2260\u2248\u221A\u221E\u03A3\u0394\u00BC\u00BD\u00BE]', '' })
            $hits = [regex]::Matches($line, "[^\x00-\x7F]")
            if ($hits.Count -gt 0) {
                $badCount += $hits.Count
                $codes += ($hits | ForEach-Object { "U+{0:X4}" -f [int][char]$_.Value })
            }
        }
        if ($badCount -gt 0) {
            $codeList = ($codes | Select-Object -Unique) -join ","
            Write-Output "LINT: non-ASCII outside a user visible string in $relPath ($badCount chars: $codeList) - ASCII-only rule"
            $lintFindings++
        }
    }
    if ($lintFindings -eq 0) { Write-Output "LINT: ok" }
}

if ($buildExit -ne 0) { exit 1 }
if ($lintFindings -gt 0) { exit 2 }
exit 0
