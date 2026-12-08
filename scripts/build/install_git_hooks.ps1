[CmdletBinding()]
param([switch]$Uninstall)

# Points this clone's Git hooks at the versioned .githooks directory (pre-commit format check).

$ErrorActionPreference = 'Stop'
$repoRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))

try {
    Push-Location $repoRoot
    try {
        if ($Uninstall) {
            & git config --local --unset core.hooksPath
            if ($LASTEXITCODE -gt 1) { throw 'git config failed.' }
            Write-Host 'Git hooks disabled (core.hooksPath removed).'
            exit 0
        }

        $current = & git config --local --get core.hooksPath
        if ($current -and $current -ne '.githooks') {
            Write-Warning "core.hooksPath was '$current'. It is replaced with '.githooks'."
        }
        & git config --local core.hooksPath .githooks
        if ($LASTEXITCODE -ne 0) { throw 'git config failed.' }
        Write-Host 'Git hooks enabled: .githooks/pre-commit checks staged C/C++ formatting.'
    } finally {
        Pop-Location
    }
} catch {
    Write-Error $_ -ErrorAction Continue
    exit 1
}
