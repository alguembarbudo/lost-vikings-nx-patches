param(
    [string]$OutputDirectory = (Join-Path $PSScriptRoot "dist"),
    [switch]$UpdateCatalog
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$patches = @(
    @{
        Id = "local-multiplayer"
        Version = "1.2.0"
    },
    @{
        Id = "rust-topbar-menu"
        Version = "1.8.1"
    },
    @{
        Id = "title-menu-settings"
        Version = "1.1.2"
    }
)

function Get-Sha256Lower {
    param([Parameter(Mandatory)][string]$Path)
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

function Assert-ValidSha256 {
    param(
        [Parameter(Mandatory)][string]$Value,
        [Parameter(Mandatory)][string]$Label
    )
    if ($Value -notmatch '^[A-Fa-f0-9]{64}$') {
        throw "$Label não contém um SHA-256 válido."
    }
}

New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null
$results = foreach ($item in $patches) {
    $patchRoot = Join-Path $PSScriptRoot "patches\$($item.Id)\$($item.Version)"
    $manifestPath = Join-Path $patchRoot "patch-manifest.json"
    $payloadRoot = Join-Path $patchRoot "files"
    $catalogPath = Join-Path $patchRoot "patch.json"

    if (!(Test-Path -LiteralPath $manifestPath -PathType Leaf)) {
        throw "Manifesto ausente: $manifestPath"
    }
    if (!(Test-Path -LiteralPath $payloadRoot -PathType Container)) {
        throw "Pasta files/ ausente: $payloadRoot"
    }
    if (!(Test-Path -LiteralPath $catalogPath -PathType Leaf)) {
        throw "Registro patch.json ausente: $catalogPath"
    }

    $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    if ([int]$manifest.schema_version -ne 2) {
        throw "$($item.Id) $($item.Version): esperado patch-manifest schema_version 2."
    }
    if ($manifest.patch_id -ne $item.Id -or $manifest.version -ne $item.Version) {
        throw "$($item.Id) $($item.Version): identidade/versão do manifesto não corresponde à pasta."
    }
    if ($manifest.target_project_id -ne "alguembarbudo/lost-vikings-nx" -or
        $manifest.target_variant -ne "unified") {
        throw "$($item.Id) $($item.Version): projeto/variante inesperados."
    }
    if ($manifest.base_port_commit -notmatch '^[A-Fa-f0-9]{40}$') {
        throw "$($item.Id) $($item.Version): base_port_commit inválido."
    }

    foreach ($operation in $manifest.files) {
        Assert-ValidSha256 -Value ([string]$operation.sha256) -Label "$($operation.path) sha256"

        if ($operation.action -eq "replace") {
            Assert-ValidSha256 -Value ([string]$operation.base_sha256) -Label "$($operation.path) base_sha256"
        }
        elseif ($operation.action -ne "add") {
            throw "$($item.Id) $($item.Version): ação desconhecida em $($operation.path)."
        }

        $relative = ([string]$operation.path).Replace("/", [IO.Path]::DirectorySeparatorChar)
        $payloadPath = Join-Path $payloadRoot $relative
        if (!(Test-Path -LiteralPath $payloadPath -PathType Leaf)) {
            throw "Payload ausente: $payloadPath"
        }

        $actualPayloadHash = Get-Sha256Lower -Path $payloadPath
        if ($actualPayloadHash -ne ([string]$operation.sha256).ToLowerInvariant()) {
            throw "Hash do payload não confere: $($item.Id) $($item.Version) $($operation.path)."
        }
    }

    $catalog = Get-Content -LiteralPath $catalogPath -Raw | ConvertFrom-Json
    $zipName = [string]$catalog.archive.filename
    if ([string]::IsNullOrWhiteSpace($zipName)) {
        $zipName = "$($item.Id)-$($item.Version).zip"
    }

    $stage = Join-Path ([IO.Path]::GetTempPath()) ("lvnx-patch-" + [guid]::NewGuid().ToString("N"))
    $verify = "$stage-verify"
    $zipPath = Join-Path $OutputDirectory $zipName

    try {
        New-Item -ItemType Directory -Path $stage -Force | Out-Null
        Copy-Item -LiteralPath $manifestPath -Destination (Join-Path $stage "patch-manifest.json")
        $stageFiles = Join-Path $stage "files"
        New-Item -ItemType Directory -Path $stageFiles -Force | Out-Null
        Get-ChildItem -LiteralPath $payloadRoot -Force |
            Copy-Item -Destination $stageFiles -Recurse -Force

        if (Test-Path -LiteralPath $zipPath) {
            Remove-Item -LiteralPath $zipPath -Force
        }
        Compress-Archive -Path (Join-Path $stage "*") -DestinationPath $zipPath -CompressionLevel Optimal

        Expand-Archive -LiteralPath $zipPath -DestinationPath $verify -Force
        $zippedManifestPath = Join-Path $verify "patch-manifest.json"
        if (!(Test-Path -LiteralPath $zippedManifestPath -PathType Leaf)) {
            throw "ZIP sem patch-manifest.json: $zipPath"
        }

        $zippedManifest = Get-Content -LiteralPath $zippedManifestPath -Raw | ConvertFrom-Json
        if ($zippedManifest.patch_id -ne $item.Id -or $zippedManifest.version -ne $item.Version) {
            throw "Identidade divergente dentro do ZIP: $zipPath"
        }

        foreach ($operation in $zippedManifest.files) {
            $relative = ([string]$operation.path).Replace("/", [IO.Path]::DirectorySeparatorChar)
            $zippedPayload = Join-Path (Join-Path $verify "files") $relative
            if (!(Test-Path -LiteralPath $zippedPayload -PathType Leaf)) {
                throw "Arquivo ausente dentro do ZIP: $($operation.path)"
            }
            $actualZipPayloadHash = Get-Sha256Lower -Path $zippedPayload
            if ($actualZipPayloadHash -ne ([string]$operation.sha256).ToLowerInvariant()) {
                throw "Hash do arquivo dentro do ZIP não confere: $($operation.path)"
            }
        }

        $zipHash = Get-Sha256Lower -Path $zipPath
        $zipSize = (Get-Item -LiteralPath $zipPath).Length

        if ($UpdateCatalog) {
            $catalog.archive.filename = $zipName
            $catalog.archive.sha256 = $zipHash.ToUpperInvariant()
            $catalog.archive.size_bytes = $zipSize
            $catalog.archive.location = "dist"
            $catalog.archive.payload_manifest_verified = $true
            $catalog.archive.refresh_required = $false
            $catalog.status = "schema-v2-file-base-hashes; archive-refreshed"

            $catalogJson = $catalog | ConvertTo-Json -Depth 64
            $utf8NoBom = [System.Text.UTF8Encoding]::new($false)
            [System.IO.File]::WriteAllText($catalogPath, $catalogJson + [Environment]::NewLine, $utf8NoBom)
        }

        [PSCustomObject]@{
            Patch = "$($item.Id) $($item.Version)"
            Zip = $zipPath
            SizeBytes = $zipSize
            SHA256 = $zipHash.ToUpperInvariant()
            PayloadVerified = $true
            CatalogUpdated = [bool]$UpdateCatalog
        }
    }
    finally {
        Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue
        Remove-Item -LiteralPath $verify -Recurse -Force -ErrorAction SilentlyContinue
    }
}

$results | Format-Table -AutoSize
