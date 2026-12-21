#Requires -Version 5.1
<#
.SYNOPSIS
  Gera o ZIP do patch "local-multiplayer" para o Lost Vikings NX.

.DESCRIPTION
  O patch porta o co-op local de 2-3 jogadores para a origem unificada e
  adiciona hot-join de controles. O script:
    1. confere o SHA-256 exato do source-manifest.json da origem;
    2. confere que todos os arquivos patchados existem;
    3. monta patch-manifest.json e o ZIP com entradas em "/".
  A origem nunca e escrita: so e lida.
#>
param(
    [string]$ProjectSourcePath = "$env:LOCALAPPDATA\LostVikingsNXBuilder\source-package-menu-overlay-base-20261217-103757-675",
    [string]$PatchedSourcePath = "$env:LOCALAPPDATA\Temp\lvnx-mp-build",
    [string]$OutputPath = "$env:USERPROFILE\Downloads\lost-vikings-local-multiplayer-1.1.0-20261218.zip"
)

$ErrorActionPreference = 'Stop'

$PatchId = 'local-multiplayer'
$Version = '1.1.0'
$ExpectedSourceManifestSha256 = '9FDA289176AD3A88BF0335D16C7DE40E0B518DDED2DCEA68EF1052095C567FE8'
$Files = @(
    @{ path = 'src/sdl/v2_coop.cpp';             action = 'replace' },
    @{ path = 'src/sdl/v2_coop.h';               action = 'replace' },
    @{ path = 'src/sdl/v2_ui.cpp';               action = 'replace' },
    @{ path = 'src/sdl/v2_ui.h';                 action = 'replace' },
    @{ path = 'src/sdl/v2_vm.cpp';               action = 'replace' },
    @{ path = 'src/sdl/lvnx-multiplayer.enabled'; action = 'add' }
)

function Get-Sha256([string]$Path) {
    (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
}

if (-not (Test-Path -LiteralPath $ProjectSourcePath)) { throw "Origem nao encontrada: $ProjectSourcePath" }
if (-not (Test-Path -LiteralPath $PatchedSourcePath)) { throw "Arvore patchada nao encontrada: $PatchedSourcePath" }
$manifestPath = Join-Path $ProjectSourcePath 'source-manifest.json'
if (-not (Test-Path -LiteralPath $manifestPath)) { throw "source-manifest.json ausente em $ProjectSourcePath" }
$sourceHash = Get-Sha256 $manifestPath
if ($sourceHash -ne $ExpectedSourceManifestSha256) {
    throw "Manifesto da origem inesperado: $sourceHash (esperado $ExpectedSourceManifestSha256)"
}

$entries = foreach ($file in $Files) {
    $from = Join-Path $PatchedSourcePath ($file.path -replace '/', '\')
    if (-not (Test-Path -LiteralPath $from)) { throw "Arquivo do patch ausente: $from" }
    [ordered]@{ path = $file.path; action = $file.action; sha256 = (Get-Sha256 $from).ToLowerInvariant() }
}

$manifest = [ordered]@{
    schema_version             = 1
    patch_id                   = $PatchId
    version                    = $Version
    display_name               = 'Multiplayer local - Co-op 2-3 jogadores + hot-join'
    description                = 'Co-op local 2-3 jogadores com hot-join por input real, split-screen de 2 jogadores e contagem ajustavel durante o jogo.'
    target_project_id          = 'alguembarbudo/lost-vikings-nx'
    target_variant            = 'unified'
    base_source_manifest_sha256 = $ExpectedSourceManifestSha256
    required_capabilities      = @('local_coop_players_3')
    files                      = @($entries)
}
$manifestJson = $manifest | ConvertTo-Json -Depth 8

if (Test-Path -LiteralPath $OutputPath) { Remove-Item -LiteralPath $OutputPath -Force }
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$stream = [System.IO.File]::Create($OutputPath)
try {
    $zip = New-Object System.IO.Compression.ZipArchive($stream, [System.IO.Compression.ZipArchiveMode]::Create)
    try {
        $utf8 = New-Object System.Text.UTF8Encoding($false)
        $entry = $zip.CreateEntry('patch-manifest.json')
        $writer = New-Object System.IO.StreamWriter($entry.Open(), $utf8)
        try { $writer.Write($manifestJson) } finally { $writer.Dispose() }
        foreach ($file in $Files) {
            $from = Join-Path $PatchedSourcePath ($file.path -replace '/', '\')
            $entryName = 'files/' + ($file.path -replace '\\', '/')
            $entry = $zip.CreateEntry($entryName)
            $out = $entry.Open()
            try { $in = [System.IO.File]::OpenRead($from); try { $in.CopyTo($out) } finally { $in.Dispose() } } finally { $out.Dispose() }
        }
    } finally { $zip.Dispose() }
} finally { $stream.Dispose() }

"Patch gerado: $OutputPath"
"Tamanho: $((Get-Item -LiteralPath $OutputPath).Length) bytes"
"ZIP SHA-256: $((Get-Sha256 $OutputPath).ToLowerInvariant())"
"Manifesto do patch:"
$manifestJson
