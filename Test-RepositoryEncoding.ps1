param([string]$Repository = $PSScriptRoot)

$ErrorActionPreference = "Stop"
$Utf8 = New-Object System.Text.UTF8Encoding($false, $true)
$Errors = 0
$Warnings = 0
$Checked = 0

Write-Host "=== AUDITOR UTF-8 V2 ===" -ForegroundColor Cyan

$GitFiles = @(
    git -C $Repository ls-files --cached --others --exclude-standard
)

if ($LASTEXITCODE -ne 0) {
    throw "Git file enumeration failed."
}

$GitFiles = $GitFiles | Sort-Object -Unique

foreach ($Relative in $GitFiles) {
    $Path = Join-Path $Repository $Relative

    if (!(Test-Path -LiteralPath $Path -PathType Leaf)) {
        continue
    }

    $Extension = [IO.Path]::GetExtension($Path).ToLowerInvariant()

    if ($Extension -notin @(".json", ".md", ".cpp", ".h", ".rs", ".ps1")) {
        continue
    }

    $Checked++
    $Bytes = [IO.File]::ReadAllBytes($Path)
    $HasBom = $Bytes.Length -ge 3 -and
        $Bytes[0] -eq 0xEF -and
        $Bytes[1] -eq 0xBB -and
        $Bytes[2] -eq 0xBF

    try {
        if ($HasBom -and $Extension -ne ".ps1") {
            Write-Host "ERROR BOM: $Relative" -ForegroundColor Red
            $Errors++
        }

        if ($Extension -eq ".ps1" -and !$HasBom) {
            Write-Host "ERROR MISSING BOM: $Relative" -ForegroundColor Red
            $Errors++
        }

        $Offset = if ($HasBom) { 3 } else { 0 }
        $Text = $Utf8.GetString($Bytes, $Offset, $Bytes.Length - $Offset)

        if ($Text.Contains("`r")) {
            Write-Host "ERROR CRLF/CR: $Relative" -ForegroundColor Red
            $Errors++
        }

        if ($Text -match '(?m)[ \t]+$') {
            Write-Host "ERROR TRAILING WHITESPACE: $Relative" -ForegroundColor Red
            $Errors++
        }

        if ($Extension -eq ".json") {
            try {
                $null = $Text | ConvertFrom-Json
            }
            catch {
                Write-Host "ERROR INVALID JSON: $Relative" -ForegroundColor Red
                $Errors++
            }
        }

        $BadSequences = @(
            ([string][char]0x00C3 + '[\x80-\xBF]'),
            ([string][char]0x00C2 + '[\x80-\xBF]'),
            ([string][char]0x00E2 + '[\x80-\xBF]{2}'),
            [string][char]0xFFFD
        )

        foreach ($Pattern in $BadSequences) {
            if ($Text -match $Pattern) {
                Write-Host "WARNING POSSIBLE MOJIBAKE: $Relative" -ForegroundColor Yellow
                $Warnings++
                break
            }
        }

        Write-Host "OK: $Relative" -ForegroundColor Green
    }
    catch {
        Write-Host "ERROR INVALID UTF-8: $Relative" -ForegroundColor Red
        $Errors++
    }
}

Write-Host ""
Write-Host "Files checked: $Checked"
Write-Host "Errors: $Errors"
Write-Host "Warnings: $Warnings"

if ($Errors -gt 0) {
    Write-Host "RESULT: FAILED" -ForegroundColor Red
    exit 1
}

Write-Host "RESULT: PASSED" -ForegroundColor Green
exit 0
