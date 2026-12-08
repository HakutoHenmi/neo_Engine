[CmdletBinding()]
param([string]$ToolPath)

# Checks the staged (index) contents of first-party C/C++ files with clang-format.
# Used by .githooks/pre-commit so that the CI "Check formatting" step does not fail later.

$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/code_quality_common.ps1"

$tempRoot = $null
try {
    Push-Location $script:CodeQualityRoot
    try {
        $staged = @(& git -c core.quotepath=false diff --cached --name-only --diff-filter=ACMR --)
        if ($LASTEXITCODE -ne 0) { throw 'git diff --cached failed.' }
    } finally {
        Pop-Location
    }

    # Same selection rule as Get-CodeQualityFiles (format_code.ps1).
    $targets = @($staged | Where-Object {
            $_ -match '^(Engine|Game|tests)/.+\.(c|cc|cpp|cxx|h|hpp|hxx|inl)$' -and $_ -notmatch '^Engine/ThirdParty/'
        } | Sort-Object -Unique)
    if ($targets.Count -eq 0) { exit 0 }

    $formatter = Find-CodeQualityTool -Name 'clang-format.exe' -ToolPath $ToolPath
    $styleFile = Join-Path $script:CodeQualityRoot '.clang-format'

    # Export the staged versions, not the working tree, so partially staged files are checked correctly.
    $tempRoot = Join-Path ([IO.Path]::GetTempPath()) ("neo-precommit-" + [Guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Force $tempRoot | Out-Null
    $prefix = ($tempRoot -replace '\\', '/') + '/'
    Push-Location $script:CodeQualityRoot
    try {
        & git checkout-index "--prefix=$prefix" -- @targets
        if ($LASTEXITCODE -ne 0) { throw 'git checkout-index failed.' }
    } finally {
        Pop-Location
    }

    $failedFiles = @()
    foreach ($relative in $targets) {
        $exported = Join-Path $tempRoot $relative
        # Windows PowerShell turns redirected native stderr into errors; collect it as text instead.
        $ErrorActionPreference = 'Continue'
        $output = & $formatter "--style=file:$styleFile" --fallback-style=none --dry-run --Werror --ferror-limit=3 $exported 2>&1 |
            ForEach-Object { "$_" }
        $exitCode = $LASTEXITCODE
        $ErrorActionPreference = 'Stop'
        if ($exitCode -ne 0) {
            $failedFiles += $relative
            foreach ($line in $output) {
                Write-Host ("$line".Replace($exported, $relative).Replace(($exported -replace '\\', '/'), $relative))
            }
        }
    }

    if ($failedFiles.Count -gt 0) {
        $version = (& $formatter --version) -join ' '
        Write-Host ''
        Write-Host "[pre-commit] clang-format check failed: $($failedFiles.Count) file(s) ($version)" -ForegroundColor Red
        foreach ($file in $failedFiles) { Write-Host "  $file" }
        Write-Host ''
        Write-Host 'Format and stage again:'
        Write-Host "  .\scripts\build\format_code.ps1 -Files $($failedFiles -join ',')"
        Write-Host "  git add $($failedFiles -join ' ')"
        Write-Host 'To skip once: git commit --no-verify (CI "Check formatting" will still fail).'
        exit 1
    }
    exit 0
} catch {
    Write-Error $_ -ErrorAction Continue
    exit 1
} finally {
    if ($tempRoot -and (Test-Path -LiteralPath $tempRoot)) {
        Remove-Item -LiteralPath $tempRoot -Recurse -Force -ErrorAction SilentlyContinue
    }
}
