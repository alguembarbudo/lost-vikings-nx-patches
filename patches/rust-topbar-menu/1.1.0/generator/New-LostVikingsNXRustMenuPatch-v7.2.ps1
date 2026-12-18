# LVNX Rust top-bar patch generator v7.2. Pinned to the corrected 1.0.5 source
# manifest; emits a src/**-only patch and never edits the Builder or source package.
[CmdletBinding()]
param(
    [string]$ProjectSourcePath = (Join-Path $env:LOCALAPPDATA 'LostVikingsNXBuilder\source-package-menu-overlay-base-20261217-103757-675'),
    [string]$BuilderRoot = (Join-Path $env:USERPROFILE 'LostVikingsNXBuilder-patches-ui-verify-20261216'),
    [string]$OutputPath = (Join-Path $env:USERPROFILE ('Downloads\lost-vikings-rust-topbar-1.1.0-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '.zip')),
    [string]$ExpectedBaseManifestSha256 = '9FDA289176AD3A88BF0335D16C7DE40E0B518DDED2DCEA68EF1052095C567FE8',
    [string]$CargoPath = ''
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Get-Sha256Hex {
    param([string]$Path)
    (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToUpperInvariant()
}

function Get-StreamSha256Hex {
    param([System.IO.Stream]$Stream)
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try { ([BitConverter]::ToString($sha.ComputeHash($Stream))).Replace('-', '').ToUpperInvariant() }
    finally { $sha.Dispose() }
}

function Get-TextOccurrenceCount {
    param([string]$Text, [string]$Needle)
    if ([string]::IsNullOrEmpty($Needle)) { throw 'Needle vazia.' }
    $count = 0
    $offset = 0
    while ($true) {
        $found = $Text.IndexOf($Needle, $offset, [StringComparison]::Ordinal)
        if ($found -lt 0) { break }
        $count++
        $offset = $found + $Needle.Length
    }
    $count
}

function Replace-ExactOnce {
    param([string]$Text, [string]$Old, [string]$New, [string]$Label)
    $count = Get-TextOccurrenceCount -Text $Text -Needle $Old
    if ($count -ne 1) { throw "Ponto '$Label' deveria aparecer uma vez; encontrado(s): $count." }
    $Text.Replace($Old, $New)
}

function Get-CppFunctionSpan {
    param([string]$Text, [string]$FunctionName)
    $pattern = '(?m)^[\t ]*(?:(?:static|inline|constexpr)[\t ]+)*[A-Za-z_][A-Za-z0-9_:<>]*[\t ]*(?:[*&][\t ]*)?' +
        [regex]::Escape($FunctionName) + '[\t ]*\('
    $candidates = [regex]::Matches($Text, $pattern)
    $definitions = @()
    foreach ($candidate in $candidates) {
        $from = $candidate.Index + $candidate.Length
        $brace = $Text.IndexOf('{', $from)
        $semicolon = $Text.IndexOf(';', $from)
        if ($brace -ge 0 -and ($semicolon -lt 0 -or $brace -lt $semicolon)) { $definitions += $candidate }
    }
    if ($definitions.Count -ne 1) {
        throw "Esperada uma definicao C++ de $FunctionName; encontradas $($definitions.Count)."
    }
    $signature = $definitions[0]
    $openBrace = $Text.IndexOf('{', $signature.Index + $signature.Length)
    $depth = 0
    $state = 'code'
    $quote = [char]0
    for ($i = $openBrace; $i -lt $Text.Length; $i++) {
        $ch = $Text[$i]
        $next = [char]0
        if ($i + 1 -lt $Text.Length) { $next = $Text[$i + 1] }
        if ($state -eq 'code') {
            if ($ch -eq '/' -and $next -eq '/') { $state = 'line'; $i++; continue }
            if ($ch -eq '/' -and $next -eq '*') { $state = 'block'; $i++; continue }
            if ($ch -eq [char]34 -or $ch -eq [char]39) { $quote = $ch; $state = 'quoted'; continue }
            if ($ch -eq '{') { $depth++; continue }
            if ($ch -eq '}') {
                $depth--
                if ($depth -eq 0) {
                    return [pscustomobject]@{ Start = $signature.Index; Length = ($i - $signature.Index + 1) }
                }
            }
        }
        elseif ($state -eq 'line') {
            if ([int]$ch -eq 10) { $state = 'code' }
        }
        elseif ($state -eq 'block') {
            if ($ch -eq '*' -and $next -eq '/') { $state = 'code'; $i++ }
        }
        elseif ($state -eq 'quoted') {
            if ([int]$ch -eq 92) { $i++; continue }
            if ($ch -eq $quote) { $state = 'code'; $quote = [char]0 }
        }
    }
    throw "Fechamento C++ nao encontrado para $FunctionName."
}

function Replace-CppFunction {
    param([string]$WholeText, [string]$FunctionName, [scriptblock]$Transform)
    $span = Get-CppFunctionSpan -Text $WholeText -FunctionName $FunctionName
    $fn = $WholeText.Substring($span.Start, $span.Length)
    $changed = & $Transform $fn
    if ([string]::IsNullOrEmpty($changed)) { throw "Transformacao vazia em $FunctionName." }
    $WholeText.Remove($span.Start, $span.Length).Insert($span.Start, $changed)
}

function Write-Utf8NoBom {
    param([string]$Path, [string]$Text)
    [System.IO.File]::WriteAllText($Path, $Text, [System.Text.UTF8Encoding]::new($false))
}

function Add-ZipFileEntry {
    param([object]$Archive, [string]$EntryName, [string]$FilePath)
    $entry = $Archive.CreateEntry($EntryName, [System.IO.Compression.CompressionLevel]::Optimal)
    $bytes = [System.IO.File]::ReadAllBytes($FilePath)
    $stream = $entry.Open()
    try { if ($bytes.Length -gt 0) { $stream.Write($bytes, 0, $bytes.Length) } }
    finally { $stream.Dispose() }
}

function ConvertTo-WindowsArgument {
    param([string]$Value)
    if ($null -eq $Value) { $Value = '' }
    if ($Value.Length -gt 0 -and $Value -notmatch '[\s"]') { return $Value }

    $builder = New-Object System.Text.StringBuilder
    [void]$builder.Append('"')
    $slashes = 0
    for ($i = 0; $i -lt $Value.Length; $i++) {
        $ch = $Value[$i]
        if ($ch -eq [char]92) {
            $slashes++
            continue
        }
        if ($ch -eq [char]34) {
            for ($j = 0; $j -lt (2 * $slashes + 1); $j++) { [void]$builder.Append([char]92) }
            [void]$builder.Append([char]34)
            $slashes = 0
            continue
        }
        for ($j = 0; $j -lt $slashes; $j++) { [void]$builder.Append([char]92) }
        [void]$builder.Append($ch)
        $slashes = 0
    }
    for ($j = 0; $j -lt (2 * $slashes); $j++) { [void]$builder.Append([char]92) }
    [void]$builder.Append('"')
    $builder.ToString()
}

function Invoke-NativeProcess {
    param(
        [string]$FilePath,
        [string[]]$Arguments,
        [string]$WorkingDirectory,
        [string]$LogPath,
        [string]$Label
    )

    $start = New-Object System.Diagnostics.ProcessStartInfo
    $start.FileName = $FilePath
    $start.Arguments = (($Arguments | ForEach-Object { ConvertTo-WindowsArgument -Value $_ }) -join ' ')
    $start.WorkingDirectory = $WorkingDirectory
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.StandardOutputEncoding = [System.Text.Encoding]::UTF8
    $start.StandardErrorEncoding = [System.Text.Encoding]::UTF8

    $process = New-Object System.Diagnostics.Process
    $process.StartInfo = $start
    try {
        [void]$process.Start()
        # Drain both pipes asynchronously; otherwise a verbose compiler can
        # block when either redirected pipe fills up. Native stderr is data,
        # not a PowerShell ErrorRecord, so PS 5.1 ErrorActionPreference=Stop
        # cannot abort a successful Cargo invocation.
        $stdoutTask = $process.StandardOutput.ReadToEndAsync()
        $stderrTask = $process.StandardError.ReadToEndAsync()
        $process.WaitForExit()
        $stdout = $stdoutTask.GetAwaiter().GetResult()
        $stderr = $stderrTask.GetAwaiter().GetResult()
        $exitCode = $process.ExitCode
    }
    finally {
        $process.Dispose()
    }

    $encoding = New-Object System.Text.UTF8Encoding($false)
    if (-not [string]::IsNullOrEmpty($stdout)) {
        [System.IO.File]::AppendAllText($LogPath, "`r`n=== $Label stdout ===`r`n$stdout`r`n", $encoding)
        foreach ($line in ($stdout -split "`r?`n")) { if ($line.Length -gt 0) { Write-Host $line } }
    }
    if (-not [string]::IsNullOrEmpty($stderr)) {
        [System.IO.File]::AppendAllText($LogPath, "`r`n=== $Label stderr ===`r`n$stderr`r`n", $encoding)
        foreach ($line in ($stderr -split "`r?`n")) { if ($line.Length -gt 0) { Write-Host "[stderr] $line" } }
    }
    return [int]$exitCode
}

function Resolve-CargoExecutable {
    param([string]$PreferredPath)

    # PowerShell launched from the Builder may not inherit the Rust PATH.
    # Prefer an explicit path, then CARGO_HOME, then the standard rustup shim.
    $candidates = @()
    if (-not [string]::IsNullOrWhiteSpace($PreferredPath)) { $candidates += $PreferredPath }
    if (-not [string]::IsNullOrWhiteSpace($env:CARGO_HOME)) {
        $candidates += (Join-Path $env:CARGO_HOME 'bin\cargo.exe')
    }
    if (-not [string]::IsNullOrWhiteSpace($env:USERPROFILE)) {
        $candidates += (Join-Path $env:USERPROFILE '.cargo\bin\cargo.exe')
    }

    $command = Get-Command cargo.exe -CommandType Application -ErrorAction SilentlyContinue
    if (-not $command) { $command = Get-Command cargo -CommandType Application -ErrorAction SilentlyContinue }
    if ($command -and -not [string]::IsNullOrWhiteSpace($command.Source)) {
        $candidates += $command.Source
    }

    foreach ($candidate in ($candidates | Select-Object -Unique)) {
        if (Test-Path -LiteralPath $candidate -PathType Leaf) {
            return (Resolve-Path -LiteralPath $candidate).Path
        }
    }

    $checked = if ($candidates.Count -gt 0) { $candidates -join '; ' } else { '(nenhum caminho candidato)' }
    throw "cargo.exe nao encontrado. Caminhos verificados: $checked. Instale/valide Rustup ou execute novamente passando -CargoPath 'C:\Users\dias\.cargo\bin\cargo.exe'."
}

function Invoke-RustMenuCheck {
    param([string]$ManifestPath, [string]$TargetDirectory, [string]$LogPath)
    Add-Content -LiteralPath $LogPath -Value "`r`n=== Rust staticlib: Switch target ===" -Encoding UTF8
    $oldRustFlags = $env:RUSTFLAGS
    try {
        $env:RUSTFLAGS = '-C relocation-model=pic'
        $cargoExecutable = Resolve-CargoExecutable -PreferredPath $CargoPath
        Write-Host "Cargo localizado: $cargoExecutable"
        $cargoVersionExit = Invoke-NativeProcess -FilePath $cargoExecutable -Arguments @('+nightly', '--version') `
            -WorkingDirectory (Split-Path -Parent $ManifestPath) -LogPath $LogPath `
            -Label 'Verificacao Cargo +nightly'
        if ($cargoVersionExit -ne 0) {
            throw 'Cargo foi localizado, mas o toolchain +nightly nao esta disponivel via Rustup.'
        }
        $arguments = @(
            '+nightly', 'build', '--manifest-path', $ManifestPath, '--release', '--locked',
            '--target', 'aarch64-nintendo-switch-freestanding',
            '-Z', 'build-std=core,compiler_builtins',
            '-Z', 'build-std-features=compiler-builtins-mem',
            '--target-dir', $TargetDirectory
        )
        $exitCode = Invoke-NativeProcess -FilePath $cargoExecutable -Arguments $arguments `
            -WorkingDirectory (Split-Path -Parent $ManifestPath) -LogPath $LogPath `
            -Label 'Rust staticlib Switch target'
    }
    finally { $env:RUSTFLAGS = $oldRustFlags }
    if ($exitCode -ne 0) {
        throw "Compilacao da biblioteca Rust para Switch falhou (exit $exitCode). Consulte: $LogPath"
    }
    $library = Join-Path $TargetDirectory 'aarch64-nintendo-switch-freestanding\release\liblvnx_rust_menu.a'
    if (-not (Test-Path -LiteralPath $library -PathType Leaf)) {
        throw "Cargo terminou sem gerar a biblioteca estatica esperada: $library"
    }
    Add-Content -LiteralPath $LogPath -Value "Rust staticlib: OK ($library)" -Encoding UTF8
}

Write-Host '=== GERADOR RUST TOP-BAR v7.2 ==='
Write-Host "SCRIPT: $PSCommandPath"
Write-Host "ORIGEM-BASE ESPERADA: $ProjectSourcePath"
Write-Host "MANIFEST SHA-256 ESPERADO: $ExpectedBaseManifestSha256"
$source = (Resolve-Path -LiteralPath $ProjectSourcePath).Path
$builder = (Resolve-Path -LiteralPath $BuilderRoot).Path
$manifestPath = Join-Path $source 'source-manifest.json'
$uiPath = Join-Path $source 'src\sdl\v2_ui.cpp'
$makePath = Join-Path $source 'Makefile.switch'
$builderCorePath = Join-Path $builder 'apps\desktop\src-tauri\src\lib.rs'

foreach ($required in @($manifestPath, $uiPath, $makePath, $builderCorePath)) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) { throw "Arquivo obrigatorio ausente: $required" }
}

$manifestHash = Get-Sha256Hex $manifestPath
if (-not $manifestHash.Equals($ExpectedBaseManifestSha256, [StringComparison]::OrdinalIgnoreCase)) {
    throw "Manifesto-base inesperado: $manifestHash. Esperado: $ExpectedBaseManifestSha256. Nada foi alterado."
}
$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
if ($manifest.project_id -ne 'alguembarbudo/lost-vikings-nx' -or $manifest.target -ne 'switch') {
    throw 'A origem nao e um snapshot unificado Lost Vikings NX para Switch.'
}
$uiBaseHash = Get-Sha256Hex $uiPath
$makeBaseHash = Get-Sha256Hex $makePath
if (-not $uiBaseHash.Equals('398F0F0B0667158D8302AC474B9E837E9EA982668C18099AB5C0A414BE09B12D', [StringComparison]::OrdinalIgnoreCase)) {
    throw "v2_ui.cpp nao corresponde ao arquivo confirmado: $uiBaseHash. Nada foi alterado."
}
if (-not $makeBaseHash.Equals('2B98E35AC9A9CAF1599682EA6849698F74D10F92A221D8AD4DB6753FA21F0345', [StringComparison]::OrdinalIgnoreCase)) {
    throw "Makefile.switch nao corresponde ao arquivo confirmado: $makeBaseHash. Nada foi alterado."
}
if (Test-Path -LiteralPath (Join-Path $source 'src\sdl\lvnx-rust-menu.enabled')) {
    throw 'A origem ja contem o marcador do menu Rust; selecione a origem-base limpa.'
}

# Rejeita o script antigo por origem/hashes antes de tocar no Builder.
if (-not $source.EndsWith('source-package-menu-overlay-base-20261217-103757-675', [StringComparison]::OrdinalIgnoreCase)) {
    Write-Warning 'A pasta tem nome diferente da base verificada; o SHA-256 do manifesto ainda precisa corresponder exatamente.'
}

# O Builder permanece intocado nesta etapa. Validamos somente a raiz, identidade e allowlist src/.
$builderTopRaw = (& git -C $builder rev-parse --show-toplevel 2>$null | Out-String).Trim()
if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($builderTopRaw)) {
    throw 'BuilderRoot nao e uma worktree Git valida. Nada foi alterado.'
}
$builderPrefix = (& git -C $builder rev-parse --show-prefix 2>$null | Out-String).Trim()
if ($LASTEXITCODE -ne 0 -or -not [string]::IsNullOrEmpty($builderPrefix)) {
    throw "BuilderRoot nao aponta para a raiz da worktree (prefixo Git: '$builderPrefix'). Nada foi alterado."
}
$builderTop = [System.IO.Path]::GetFullPath($builderTopRaw)
$builderHead = (& git -C $builder rev-parse HEAD 2>$null | Out-String).Trim()
if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($builderHead)) { throw 'Nao foi possivel ler o commit da worktree Builder.' }
$builderBranch = (& git -C $builder rev-parse --abbrev-ref HEAD 2>$null | Out-String).Trim()
if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($builderBranch)) { throw 'Nao foi possivel ler a referencia da worktree Builder.' }
$builderOrigin = (& git -C $builder remote get-url origin 2>$null | Out-String).Trim()
if ($LASTEXITCODE -ne 0 -or $builderOrigin -notmatch '(?i)github\.com[:/]alguembarbudo/LostVikingsNXBuilder(?:\.git)?$') {
    throw "Remote origin inesperado no Builder isolado: '$builderOrigin'. Nada foi alterado."
}
$builderCore = [System.IO.File]::ReadAllText($builderCorePath, [System.Text.Encoding]::UTF8)
if ($builderCore.IndexOf('operation.path.starts_with("src/")', [StringComparison]::Ordinal) -lt 0) {
    throw 'O importador atual do Builder nao apresenta a allowlist src/ esperada. Nada foi alterado.'
}
Write-Host 'Builder validado; nenhum arquivo do Builder sera alterado.'
$zipTarget = [System.IO.Path]::GetFullPath($OutputPath)
if (Test-Path -LiteralPath $zipTarget) { throw "O ZIP de saida ja existe: $zipTarget" }
$zipParent = Split-Path -Parent $zipTarget
if (-not (Test-Path -LiteralPath $zipParent)) { New-Item -ItemType Directory -Path $zipParent -Force | Out-Null }

$originalUi = [System.IO.File]::ReadAllText($uiPath, [System.Text.Encoding]::UTF8)
$nl = if ($originalUi.Contains("`r`n")) { "`r`n" } else { "`n" }

# 1) Define an independent switch for the Rust menu and include its C ABI only when patched.
$menuMacroBlock = '#ifndef LVNX_MENU_OVERLAY_PATCH' + $nl + '#define LVNX_MENU_OVERLAY_PATCH 0' + $nl + '#endif'
$rustMacroBlock = $menuMacroBlock + $nl + '#ifndef LVNX_RUST_MENU_PATCH' + $nl + '#define LVNX_RUST_MENU_PATCH 0' + $nl + '#endif'
$ui = Replace-ExactOnce -Text $originalUi -Old $menuMacroBlock -New $rustMacroBlock -Label 'macro de menu Rust'
$ui = Replace-ExactOnce -Text $ui -Old $rustMacroBlock -New ($rustMacroBlock + $nl + '#if LVNX_RUST_MENU_PATCH' + $nl + '#include "lvnx_rust_menu_ffi.h"' + $nl + '#endif') -Label 'include da ABI Rust'

# 2) Let the Rust menu use the already-existing pad dispatcher while the old C++ menu stays disabled.
$ui = Replace-CppFunction -WholeText $ui -FunctionName 'v2_ui_handle_pad' -Transform {
    param($fn)
    $old = '#if !LVNX_MENU_OVERLAY_PATCH' + $nl + '    return false;' + $nl + '#endif'
    $new = '#if !LVNX_MENU_OVERLAY_PATCH && !LVNX_RUST_MENU_PATCH' + $nl + '    return false;' + $nl + '#endif'
    Replace-ExactOnce -Text $fn -Old $old -New $new -Label 'gate de input do overlay'
}

# 3) Rust navigation replaces the old C++ cursor only while the Rust menu is visible.
$ui = Replace-CppFunction -WholeText $ui -FunctionName 'nav_fire' -Transform {
    param($fn)
    $signature = 'void nav_fire(int nav) {'
    $inject = @'
#if LVNX_RUST_MENU_PATCH
    if (v2_ui_menu_open.load(std::memory_order_acquire) && !title_options_mode.load(std::memory_order_acquire)) {
        uint32_t direction = 0xFFFFFFFFu;
        switch (nav) {
        case NAV_UP: direction = 0; break;
        case NAV_DOWN: direction = 1; break;
        case NAV_LEFT: direction = 2; break;
        case NAV_RIGHT: direction = 3; break;
        default: break;
        }
        if (direction != 0xFFFFFFFFu) lvnx_rust_menu_navigate(direction);
        return;
    }
#endif
'@
    $inject = $inject.Replace("`n", $nl)
    Replace-ExactOnce -Text $fn -Old $signature -New ($signature + $nl + $inject.TrimEnd()) -Label 'navegacao D-pad Rust'
}

# 4) START (+) / BACK (-) keep the existing open/close behavior and sync Rust state.
$ui = Replace-CppFunction -WholeText $ui -FunctionName 'menu_toggle' -Transform {
    param($fn)
    $close = $fn.LastIndexOf('}')
    if ($close -lt 0) { throw 'Fechamento de menu_toggle nao encontrado.' }
    $inject = '#if LVNX_RUST_MENU_PATCH' + $nl +
        '    lvnx_rust_menu_set_open(v2_ui_menu_open.load(std::memory_order_acquire) ? 1u : 0u, SDL_GetTicks());' + $nl +
        '#endif' + $nl
    $fn.Insert($close, $inject)
}

# 5) Add the small C++ bridge for actions that must reach the game VM/options.
$menuSpan = Get-CppFunctionSpan -Text $ui -FunctionName 'menu_toggle'
$menuFnEnd = $menuSpan.Start + $menuSpan.Length
$bridge = @'
#if LVNX_RUST_MENU_PATCH
static void lvnx_rust_menu_close_from_ui() {
    v2_ui_menu_open.store(false, std::memory_order_release);
    v2_ui_game_paused.store(false, std::memory_order_release);
    lvnx_rust_menu_set_open(0u, SDL_GetTicks());
}
static void lvnx_rust_menu_adjust_option(uint32_t id) {
    v2_options_ensure_loaded();
    switch (id) {
    case 1: v2_options.parallax = !v2_options.parallax.load(); break;
    case 2: if (sim_locked()) return; v2_options.scenes = !v2_options.scenes.load(); break;
    case 3: if (sim_locked()) return; v2_options.snes_balance = !v2_options.snes_balance.load(); v2_ui_toast("SNES BALANCE: NEXT LEVEL"); break;
    case 4: if (sim_locked()) return; v2_options.viking_keys = !v2_options.viking_keys.load(); break;
    case 5: {
        if (sim_locked()) return;
        const int n = v2_locale_count();
        if (n > 1) v2_options.language = (v2_options.language.load() + 1) % n;
        else { v2_ui_toast("NO LANGUAGE BANKS FOUND"); return; }
        break;
    }
    case 6: if (sim_locked()) return; v2_options.console_finale = !v2_options.console_finale.load(); v2_ui_toast("FINALE: NEXT LOAD"); break;
    case 7: v2_options.smooth = (v2_options.smooth.load() + 1) % 3; break;
    case 8: v2_options.filter = filter_step(v2_options.filter.load(), 1); break;
    case 9: v2_options.integer_scale = !v2_options.integer_scale.load(); break;
    case 10: v2_options.border = (v2_options.border.load() + 1) % 2; break;
    case 11: if (sim_locked()) return; v2_options.wide = (v2_options.wide.load() + 1) % 3; v2_ui_toast("WIDE: NEXT LEVEL"); break;
    case 12: {
        v2_options.sound_mode = (v2_options.sound_mode.load() + 1) % 4;
        const int m = v2_options.sound_mode.load();
        v2_ui_toast(m == 1 ? "SOUND: SNES (NEXT LEVEL)" : m == 2 ? "SOUND: SC-55" : m == 3 ? "SOUND: MT-32" : "SOUND: PC");
        break;
    }
    case 13: v2_options.music_volume = (v2_options.music_volume.load() + 10) % 110; break;
    case 14: v2_options.sfx_volume = (v2_options.sfx_volume.load() + 10) % 110; break;
    case 15: {
        const int b = v2_options.audio_buffer.load();
        v2_options.audio_buffer = (b == 256) ? 512 : (b == 512) ? 1024 : 256;
        v2_ui_toast("AUDIO BUFFER: NEXT START");
        break;
    }
    case 16: v2_options.pacing = (v2_options.pacing.load() + 1) % 2; break;
    case 17: v2_options.frame_delay = !v2_options.frame_delay.load(); break;
    case 18: v2_options.stats = !v2_options.stats.load(); break;
    case 19: v2_options.ui_language = !v2_options.ui_language.load(); break;
    case 20: v2_options.ui_high_contrast = !v2_options.ui_high_contrast.load(); break;
    case 24: v2_options.split_screen = (v2_options.split_screen.load() + 1) % 4; break;
    default: return;
    }
    v2_options_save();
}
extern "C" uint32_t lvnx_rust_menu_option_text(uint32_t id, uint32_t english, char* output, uint32_t capacity) {
    if (!output || capacity == 0) return 0;
    v2_options_ensure_loaded();
    output[0] = 0;
    const char* on = english ? "ON" : "SIM";
    const char* off = english ? "OFF" : "NAO";
    static const char* const SMOOTH[3] = { "NONE", "AUTO", "ON" };
    static const char* const FILTER[6] = { "NEAREST", "SHARP", "LINEAR", "XBRZ", "HQX", "NONE" };
    static const char* const WIDE[3] = { "OFF", "16:10", "16:9" };
    static const char* const SOUND[4] = { "PC", "SNES", "SC55", "MT32" };
    switch (id) {
    case 1: snprintf(output, capacity, "%s [%s]", english ? "PARALLAX" : "PARALAXE", v2_options.parallax.load() ? on : off); break;
    case 2: snprintf(output, capacity, "%s [%s]", english ? "SCENES" : "CENAS", v2_options.scenes.load() ? on : off); break;
    case 3: snprintf(output, capacity, "SNES BALANCE [%s]", v2_options.snes_balance.load() ? on : off); break;
    case 4: snprintf(output, capacity, "%s 1/2/3 [%s]", english ? "VIKING KEYS" : "TECLAS VIKING", v2_options.viking_keys.load() ? on : off); break;
    case 5: {
        const int n = v2_locale_count();
        const int idx = n > 0 ? (v2_options.language.load() % n) : 0;
        const char* code = n > 0 ? v2_locale_code_at(idx) : "EN";
        snprintf(output, capacity, "%s < %.12s >", english ? "GAME LANGUAGE" : "IDIOMA JOGO", code ? code : "EN");
        break;
    }
    case 6: snprintf(output, capacity, "%s < %s >", english ? "CONSOLE FINALE" : "FINAL CONSOLE", v2_options.console_finale.load() ? "SNES" : "PC"); break;
    case 7: snprintf(output, capacity, "%s < %s >", english ? "SMOOTH" : "SUAVIZACAO", SMOOTH[v2_options.smooth.load() % 3]); break;
    case 8: snprintf(output, capacity, "%s < %s >", english ? "FILTER" : "FILTRO", FILTER[v2_options.filter.load() % 6]); break;
    case 9: snprintf(output, capacity, "%s [%s]", english ? "INTEGER SCALE" : "ESCALA INTEIRA", v2_options.integer_scale.load() ? on : off); break;
    case 10: snprintf(output, capacity, "%s < %s >", english ? "BORDER" : "BORDA", v2_options.border.load() ? (english ? "GLOW" : "BRILHO") : (english ? "BLACK" : "PRETA")); break;
    case 11: snprintf(output, capacity, "%s < %s >", english ? "WIDE SCREEN" : "TELA AMPLA", WIDE[v2_options.wide.load() % 3]); break;
    case 12: snprintf(output, capacity, "%s < %s >", english ? "SOUND" : "SOM", SOUND[v2_options.sound_mode.load() % 4]); break;
    case 13: snprintf(output, capacity, "%s < %3d%% >", english ? "MUSIC VOL" : "VOL MUSICA", v2_options.music_volume.load()); break;
    case 14: snprintf(output, capacity, "%s < %3d%% >", english ? "SFX VOL" : "VOL EFEITOS", v2_options.sfx_volume.load()); break;
    case 15: snprintf(output, capacity, "%s < %d >", english ? "AUDIO BUFFER" : "BUFFER AUDIO", v2_options.audio_buffer.load()); break;
    case 16: snprintf(output, capacity, "PACING < %s >", v2_options.pacing.load() ? "VRR" : "VSYNC"); break;
    case 17: snprintf(output, capacity, "FRAME DELAY [%s]", v2_options.frame_delay.load() ? on : off); break;
    case 18: snprintf(output, capacity, "STATS [%s]", v2_options.stats.load() ? on : off); break;
    case 19: snprintf(output, capacity, "%s < %s >", english ? "UI LANGUAGE" : "IDIOMA MENU", v2_options.ui_language.load() ? "PT-BR" : "EN"); break;
    case 20: snprintf(output, capacity, "%s [%s]", english ? "HIGH CONTRAST" : "ALTO CONTRASTE", v2_options.ui_high_contrast.load() ? on : off); break;
    case 21: snprintf(output, capacity, "%s", english ? "SUBPIXEL - NOT AVAILABLE" : "SUBPIXEL - INDISPONIVEL"); break;
    case 22: snprintf(output, capacity, "%s", english ? "MOTION - NOT AVAILABLE" : "MOVIMENTO - INDISPONIVEL"); break;
    case 23: snprintf(output, capacity, "%s", english ? "CAMERA - REQUIRES SUBPIXEL" : "CAMERA - REQUER SUBPIXEL"); break;
    case 24: {
        static const char* const SPLIT[4] = { "SHARED", "AUTO", "VERTICAL", "HORIZONTAL" };
        static const char* const SPLIT_PT[4] = { "COMPARTILHADA", "AUTO", "VERTICAL", "HORIZONTAL" };
        const int mode = v2_options.split_screen.load() % 4;
        snprintf(output, capacity, "%s < %s >", english ? "SPLIT SCREEN" : "TELA DIVIDIDA", english ? SPLIT[mode] : SPLIT_PT[mode]);
        break;
    }
    default: snprintf(output, capacity, "OPTION UNAVAILABLE"); break;
    }
    return (uint32_t)strlen(output);
}
static void lvnx_rust_menu_run_action(int action) {
    if ((action >= 101 && action <= 120) || action == 124) {
        lvnx_rust_menu_adjust_option((uint32_t)(action - 100));
        return;
    }
    switch (action) {
    case 1: // CONTINUAR
        lvnx_rust_menu_close_from_ui();
        break;
    case 2: // REINICIAR FASE
        if (v2_net_active()) {
            v2_ui_toast("INDISPONIVEL EM JOGO EM REDE");
        } else {
            v2_ui_req_restart.store(true, std::memory_order_release);
            lvnx_rust_menu_close_from_ui();
        }
        break;
    case 20: // EMULADORES
        v2_ui_toast("STATUS DO PATCH EMULADORES");
        break;
    case 21: // MULTIPLAYER
        v2_ui_toast("PATCH MULTIPLAYER INDEPENDENTE");
        break;
    default:
        break;
    }
}
static void lvnx_rust_menu_go_back() {
    if (lvnx_rust_menu_back() != 0) lvnx_rust_menu_close_from_ui();
}
static void lvnx_rust_menu_confirm() {
    const int action = lvnx_rust_menu_activate();
    if (action != 0) lvnx_rust_menu_run_action(action);
}
#endif

'@
$bridge = $bridge.Replace("`n", $nl)
$ui = $ui.Insert($menuFnEnd, $nl + $bridge + $nl)

# 6) Route L2/R2 and detached Joy-Con SL/SR to Rust; keep A/B/X/Y on gameplay.
$ui = Replace-CppFunction -WholeText $ui -FunctionName 'v2_ui_handle_pad' -Transform {
    param($fn)
    $backPattern = '(?m)^[\t ]*if \(editing_addr\) edit_addr_key\(SDLK_ESCAPE\);' + $nl + '[\t ]*else back_page\(\);'
    $backMatches = [regex]::Matches($fn, $backPattern)
    if ($backMatches.Count -ne 1) { throw "L2/back branch deveria aparecer uma vez; encontrado(s): $($backMatches.Count)." }
    $backReplacement = '#if LVNX_RUST_MENU_PATCH' + $nl + '                        lvnx_rust_menu_go_back();' + $nl + '#else' + $nl +
        '                        if (editing_addr) edit_addr_key(SDLK_ESCAPE);' + $nl + '                        else back_page();' + $nl + '#endif'
    $fn = [regex]::Replace($fn, $backPattern, $backReplacement, 1)

    $confirmPattern = '(?m)^[\t ]*if \(editing_addr\) edit_addr_key\(SDLK_RETURN\);' + $nl + '[\t ]*else activate\(\);'
    $confirmMatches = [regex]::Matches($fn, $confirmPattern)
    if ($confirmMatches.Count -lt 1) { throw 'Nenhum bloco R2/SR de confirmacao foi encontrado.' }
    $confirmReplacement = '#if LVNX_RUST_MENU_PATCH' + $nl +
        '                        if (title_options_mode.load(std::memory_order_acquire)) {' + $nl +
        '                            if (editing_addr) edit_addr_key(SDLK_RETURN);' + $nl +
        '                            else activate();' + $nl +
        '                        } else {' + $nl +
        '                            lvnx_rust_menu_confirm();' + $nl +
        '                        }' + $nl + '#else' + $nl +
        '                        if (editing_addr) edit_addr_key(SDLK_RETURN);' + $nl + '                        else activate();' + $nl + '#endif'
    $fn = [regex]::Replace($fn, $confirmPattern, $confirmReplacement)

    $oldSl = '        if (sl) {' + $nl + '            if (down) back_page();' + $nl + '            return true;' + $nl + '        }'
    $newSl = '        if (sl) {' + $nl + '            if (down) {' + $nl + '#if LVNX_RUST_MENU_PATCH' + $nl +
        '                lvnx_rust_menu_go_back();' + $nl + '#else' + $nl + '                back_page();' + $nl + '#endif' + $nl + '            }' + $nl + '            return true;' + $nl + '        }'
    $fn = Replace-ExactOnce -Text $fn -Old $oldSl -New $newSl -Label 'Joy-Con SL voltar'
    $fn
}

# 7) Draw Rust-generated rectangles/text before the legacy C++ overlay gate, without another SDL window.
$ui = Replace-CppFunction -WholeText $ui -FunctionName 'v2_ui_draw' -Transform {
    param($fn)
    $drawMarker = '    bool drew = false;'
    if ((Get-TextOccurrenceCount $fn $drawMarker) -ne 1) { throw 'Ponto de desenho base em v2_ui_draw deveria aparecer uma vez.' }
    $draw = @'
#if LVNX_RUST_MENU_PATCH
    if (v2_ui_menu_open.load(std::memory_order_acquire) && !title_options_mode.load(std::memory_order_acquire)) {
        uint32_t patch_features = 0;
#if defined(LVNX_ENABLE_EMULATORS)
        patch_features |= 1u;
#endif
#if defined(LVNX_ENABLE_MULTIPLAYER_PATCH)
        patch_features |= 2u;
#endif
        if (v2_options.ui_language.load(std::memory_order_acquire) == 0) patch_features |= 4u;
        if (v2_options.ui_high_contrast.load(std::memory_order_acquire)) patch_features |= 8u;
        lvnx_rust_menu_set_features(patch_features);
        LvnxRustMenuDrawCommand commands[64] = {};
        const uint32_t count = lvnx_rust_menu_render(w, h, SDL_GetTicks(), commands, 64u);
        for (uint32_t i = 0; i < count && i < 64u; ++i) {
            const LvnxRustMenuDrawCommand& command = commands[i];
            if (command.kind == 0u) {
                const uint32_t color = SDL_MapRGBA(fmt, command.r, command.g, command.b, command.a);
                const int x0 = command.x < 0 ? 0 : command.x;
                const int y0 = command.y < 0 ? 0 : command.y;
                const int x1 = command.x + command.w > w ? w : command.x + command.w;
                const int y1 = command.y + command.h > h ? h : command.y + command.h;
                for (int py = y0; py < y1; ++py)
                    for (int px = x0; px < x1; ++px)
                        rgba[py * w + px] = color;
            } else if (command.kind == 1u) {
                const uint32_t color = SDL_MapRGBA(fmt, command.r, command.g, command.b, command.a);
                put_text(rgba, w, h, fmt, command.x, command.y, command.text, color);
            }
        }
        drew = count != 0;
    }
#endif
'@
    $draw = $draw.Replace("`n", $nl)
    $patched = Replace-ExactOnce -Text $fn -Old $drawMarker -New ($drawMarker + $nl + $draw.TrimEnd()) -Label 'render Rust fora do gate do overlay C++'
    $rustDrawAt = $patched.IndexOf('#if LVNX_RUST_MENU_PATCH', [StringComparison]::Ordinal)
    $legacyGateAt = $patched.IndexOf('#if LVNX_MENU_OVERLAY_PATCH', [StringComparison]::Ordinal)
    if ($rustDrawAt -lt 0 -or $legacyGateAt -lt 0 -or $rustDrawAt -ge $legacyGateAt) {
        throw 'O desenho Rust nao ficou antes do gate do overlay C++ legado.'
    }
    $patched
}

# 8) O Makefile.switch corrigido ja esta incorporado na origem-base 1.0.5.
# Este patch altera somente src/** e deixa Makefile.switch intocado.

# 9) Files for a no_std staticlib: Rust owns tabs/state/animation; SDL/C++ owns framebuffer presentation and option persistence.
$ffiHeader = @'
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct LvnxRustMenuDrawCommand {
    uint32_t kind; /* 0 = filled rectangle, 1 = text */
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
    char text[48];
} LvnxRustMenuDrawCommand;

void lvnx_rust_menu_set_open(uint32_t open, uint32_t now_ms);
void lvnx_rust_menu_set_features(uint32_t features);
void lvnx_rust_menu_navigate(uint32_t direction); /* 0 up, 1 down, 2 left, 3 right */
int32_t lvnx_rust_menu_back(void);                /* 1 requests closing the whole overlay */
int32_t lvnx_rust_menu_activate(void);             /* action id, or 0 when no action */
uint32_t lvnx_rust_menu_option_text(uint32_t option_id, uint32_t english, char* output, uint32_t capacity);
uint32_t lvnx_rust_menu_render(int32_t width, int32_t height, uint32_t now_ms,
                                LvnxRustMenuDrawCommand* output, uint32_t capacity);

#ifdef __cplusplus
}
#endif
'@

$cargoToml = @'
[package]
name = "lvnx-rust-menu"
version = "1.1.0"
edition = "2021"
publish = false

[lib]
crate-type = ["staticlib"]

[profile.release]
panic = "abort"
codegen-units = 1
lto = true
opt-level = "s"
'@
$cargoLock = @'
# This file is automatically @generated by Cargo.
# It is not intended for manual editing.
version = 4

[[package]]
name = "lvnx-rust-menu"
version = "1.1.0"
'@
$rustLib = @'
#![no_std]

use core::cmp::min;
use core::panic::PanicInfo;
use core::ptr;
use core::sync::atomic::{AtomicBool, AtomicU32, Ordering};

const FEATURE_EMULATORS: u32 = 1;
const FEATURE_MULTIPLAYER: u32 = 2;
const FEATURE_ENGLISH: u32 = 4;
const FEATURE_HIGH_CONTRAST: u32 = 8;
const KIND_RECT: u32 = 0;
const KIND_TEXT: u32 = 1;
const MAX_COMMANDS: usize = 64;
const TEXT_CAPACITY: usize = 48;
const TAB_COUNT: u32 = 5;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct LvnxRustMenuDrawCommand {
    pub kind: u32,
    pub x: i32,
    pub y: i32,
    pub w: i32,
    pub h: i32,
    pub r: u8,
    pub g: u8,
    pub b: u8,
    pub a: u8,
    pub text: [u8; TEXT_CAPACITY],
}

impl LvnxRustMenuDrawCommand {
    const EMPTY: Self = Self {
        kind: 0, x: 0, y: 0, w: 0, h: 0,
        r: 0, g: 0, b: 0, a: 0, text: [0; TEXT_CAPACITY],
    };
}

extern "C" {
    fn lvnx_rust_menu_option_text(id: u32, english: u32, output: *mut u8, capacity: u32) -> u32;
}

static OPEN: AtomicBool = AtomicBool::new(false);
static EXPANDED: AtomicBool = AtomicBool::new(true);
static TAB: AtomicU32 = AtomicU32::new(0);
static SELECTED: AtomicU32 = AtomicU32::new(0);
static FEATURES: AtomicU32 = AtomicU32::new(0);
static OPEN_AT: AtomicU32 = AtomicU32::new(0);

#[panic_handler]
fn panic(_info: &PanicInfo) -> ! {
    loop { core::hint::spin_loop(); }
}

fn item_count(tab: u32, features: u32) -> u32 {
    match tab {
        0 => 8, // Continue, restart, and six game settings.
        1 => 9, // Six video settings plus three explicit Switch limitations.
        2 => 4, // Sound mode, music/SFX volume, audio buffer.
        3 => 5, // Pacing, frame delay, stats, UI language, contrast.
        4 => {
            let mut count = 1;
            if features & FEATURE_EMULATORS != 0 { count += 1; }
            if features & FEATURE_MULTIPLAYER != 0 { count += 1; }
            count
        }
        _ => 1,
    }
}

fn option_id(tab: u32, row: u32) -> u32 {
    match (tab, row) {
        (0, 2) => 1,  // Parallax
        (0, 3) => 2,  // Scenes
        (0, 4) => 3,  // SNES balance
        (0, 5) => 4,  // Viking keys
        (0, 6) => 5,  // Game language
        (0, 7) => 6,  // Console finale
        (1, 0) => 7,  // Smooth
        (1, 1) => 8,  // Filter
        (1, 2) => 9,  // Integer scale
        (1, 3) => 10, // Border
        (1, 4) => 11, // Wide
        (1, 5) => 24, // Split screen
        (1, 6) => 21, // Subpixel: disabled on Switch
        (1, 7) => 22, // Motion: disabled with Switch subpixel path
        (1, 8) => 23, // Camera: requires subpixel
        (2, 0) => 12, // Sound
        (2, 1) => 13, // Music volume
        (2, 2) => 14, // SFX volume
        (2, 3) => 15, // Audio buffer
        (3, 0) => 16, // Pacing
        (3, 1) => 17, // Frame delay
        (3, 2) => 18, // Stats
        (3, 3) => 19, // UI language
        (3, 4) => 20, // High contrast
        _ => 0,
    }
}

fn action_for(tab: u32, row: u32, features: u32) -> i32 {
    match (tab, row) {
        (0, 0) => 1, // Continue
        (0, 1) => 2, // Restart level
        (4, 1) if features & FEATURE_EMULATORS != 0 => 20,
        (4, 1) if features & FEATURE_MULTIPLAYER != 0 => 21,
        (4, 2) if features & FEATURE_MULTIPLAYER != 0 => 21,
        _ => {
            let id = option_id(tab, row);
            if (id >= 1 && id <= 20) || id == 24 { 100 + id as i32 } else { 0 }
        }
    }
}

#[no_mangle]
pub extern "C" fn lvnx_rust_menu_set_open(open: u32, now_ms: u32) {
    let is_open = open != 0;
    OPEN.store(is_open, Ordering::Release);
    if is_open {
        TAB.store(0, Ordering::Relaxed);
        SELECTED.store(0, Ordering::Relaxed);
        EXPANDED.store(true, Ordering::Release);
        OPEN_AT.store(now_ms, Ordering::Release);
    }
}

#[no_mangle]
pub extern "C" fn lvnx_rust_menu_set_features(features: u32) {
    FEATURES.store(features, Ordering::Release);
}

#[no_mangle]
pub extern "C" fn lvnx_rust_menu_navigate(direction: u32) {
    if !OPEN.load(Ordering::Acquire) { return; }
    if direction == 2 || direction == 3 {
        let old = TAB.load(Ordering::Relaxed);
        let next = if direction == 2 { (old + TAB_COUNT - 1) % TAB_COUNT } else { (old + 1) % TAB_COUNT };
        TAB.store(next, Ordering::Relaxed);
        SELECTED.store(0, Ordering::Relaxed);
        return;
    }
    if !EXPANDED.load(Ordering::Acquire) { return; }
    let tab = TAB.load(Ordering::Relaxed).min(TAB_COUNT - 1);
    let features = FEATURES.load(Ordering::Acquire);
    let count = item_count(tab, features);
    let old = SELECTED.load(Ordering::Relaxed);
    let next = if direction == 0 {
        if old == 0 { count - 1 } else { old - 1 }
    } else if direction == 1 {
        (old + 1) % count
    } else { old };
    SELECTED.store(next, Ordering::Relaxed);
}

#[no_mangle]
pub extern "C" fn lvnx_rust_menu_back() -> i32 {
    if !OPEN.load(Ordering::Acquire) { return 1; }
    if EXPANDED.swap(false, Ordering::AcqRel) { 0 } else { 1 }
}

#[no_mangle]
pub extern "C" fn lvnx_rust_menu_activate() -> i32 {
    if !OPEN.load(Ordering::Acquire) { return 0; }
    if !EXPANDED.swap(true, Ordering::AcqRel) { return 0; }
    let tab = TAB.load(Ordering::Relaxed);
    let selected = SELECTED.load(Ordering::Relaxed);
    let features = FEATURES.load(Ordering::Acquire);
    action_for(tab, selected, features)
}

fn push_rect(commands: &mut [LvnxRustMenuDrawCommand; MAX_COMMANDS], count: &mut usize,
             x: i32, y: i32, w: i32, h: i32, color: (u8, u8, u8, u8)) {
    if *count >= MAX_COMMANDS { return; }
    commands[*count] = LvnxRustMenuDrawCommand {
        kind: KIND_RECT, x, y, w, h,
        r: color.0, g: color.1, b: color.2, a: color.3,
        text: [0; TEXT_CAPACITY],
    };
    *count += 1;
}

fn push_text(commands: &mut [LvnxRustMenuDrawCommand; MAX_COMMANDS], count: &mut usize,
             x: i32, y: i32, text: &str, color: (u8, u8, u8, u8)) {
    if *count >= MAX_COMMANDS { return; }
    let mut command = LvnxRustMenuDrawCommand {
        kind: KIND_TEXT, x, y, w: 0, h: 8,
        r: color.0, g: color.1, b: color.2, a: color.3,
        text: [0; TEXT_CAPACITY],
    };
    let bytes = text.as_bytes();
    let length = min(bytes.len(), TEXT_CAPACITY - 1);
    command.text[..length].copy_from_slice(&bytes[..length]);
    commands[*count] = command;
    *count += 1;
}

fn static_item_text(tab: u32, row: u32, features: u32) -> &'static str {
    let english = features & FEATURE_ENGLISH != 0;
    match (tab, row) {
        (0, 0) if english => "CONTINUE",
        (0, 0) => "CONTINUAR",
        (0, 1) if english => "RESTART LEVEL",
        (0, 1) => "REINICIAR FASE",
        (4, 0) if english => "RUST MENU - ACTIVE",
        (4, 0) => "MENU RUST - ATIVO",
        (4, 1) if features & FEATURE_EMULATORS != 0 => "SAMEBOY + MGBA",
        (4, 1) if features & FEATURE_MULTIPLAYER != 0 => "MULTIPLAYER - INSTALLED",
        (4, 2) if features & FEATURE_MULTIPLAYER != 0 => "MULTIPLAYER - INSTALLED",
        _ => "OPTION",
    }
}

fn tab_text(tab: u32, features: u32) -> &'static str {
    if features & FEATURE_ENGLISH != 0 {
        match tab { 0 => "GAME", 1 => "VIDEO", 2 => "AUDIO", 3 => "SYSTEM", _ => "PATCH" }
    } else {
        match tab { 0 => "JOGO", 1 => "VIDEO", 2 => "AUDIO", 3 => "SIST", _ => "PATCH" }
    }
}

fn option_text<'a>(id: u32, english: bool, buffer: &'a mut [u8; TEXT_CAPACITY]) -> &'a str {
    let len = unsafe { lvnx_rust_menu_option_text(id, if english { 1 } else { 0 }, buffer.as_mut_ptr(), TEXT_CAPACITY as u32) } as usize;
    let len = min(len, TEXT_CAPACITY - 1);
    core::str::from_utf8(&buffer[..len]).unwrap_or("OPTION")
}

#[no_mangle]
pub extern "C" fn lvnx_rust_menu_render(width: i32, height: i32, now_ms: u32,
    output: *mut LvnxRustMenuDrawCommand, capacity: u32) -> u32 {
    if !OPEN.load(Ordering::Acquire) || output.is_null() || capacity == 0 || width < 80 || height < 60 {
        return 0;
    }
    let mut commands = [LvnxRustMenuDrawCommand::EMPTY; MAX_COMMANDS];
    let mut count = 0usize;
    let tab = TAB.load(Ordering::Relaxed).min(TAB_COUNT - 1);
    let selected = SELECTED.load(Ordering::Relaxed);
    let expanded = EXPANDED.load(Ordering::Acquire);
    let features = FEATURES.load(Ordering::Acquire);
    let english = features & FEATURE_ENGLISH != 0;
    let high_contrast = features & FEATURE_HIGH_CONTRAST != 0;
    let tab_x = 8;
    let tab_y = 8;
    let tab_w = width - 16;
    let cell_w = tab_w / TAB_COUNT as i32;
    let panel_w = min(width - 16, 280);
    let panel_x = (width - panel_w) / 2;
    let elapsed = now_ms.wrapping_sub(OPEN_AT.load(Ordering::Acquire));
    let drop_px = min((elapsed.saturating_mul(16) / 160) as i32, 16);

    let bar_color = if high_contrast { (0, 0, 0, 250) } else { (7, 15, 26, 220) };
    let active_tab_color = if high_contrast { (245, 245, 245, 255) } else { (27, 92, 117, 255) };
    let selected_text_color = if high_contrast { (0, 0, 0, 255) } else { (255, 239, 151, 255) };
    let normal_text_color = if high_contrast { (255, 255, 255, 255) } else { (211, 224, 235, 255) };
    push_rect(&mut commands, &mut count, tab_x, tab_y, tab_w, 23, bar_color);
    let active_x = tab_x + tab as i32 * cell_w;
    push_rect(&mut commands, &mut count, active_x + 2, tab_y + 2, cell_w - 4, 19, active_tab_color);

    for index in 0..TAB_COUNT {
        let label = tab_text(index, features);
        let label_width = label.len() as i32 * 6;
        let x = tab_x + index as i32 * cell_w + (cell_w - label_width) / 2;
        let active_color = if high_contrast { (0, 0, 0, 255) } else { (238, 245, 250, 255) };
        push_text(&mut commands, &mut count, x, tab_y + 8, label,
                  if index == tab { active_color } else { (238, 245, 250, 255) });
    }

    if expanded {
        let rows = item_count(tab, features);
        let panel_y = 35 - 16 + drop_px;
        let panel_h = 12 + rows as i32 * 18 + 16;
        let panel_color = if high_contrast { (0, 0, 0, 250) } else { (8, 17, 29, 208) };
        let selected_bg = if high_contrast { (245, 245, 245, 255) } else { (29, 70, 91, 224) };
        push_rect(&mut commands, &mut count, panel_x, panel_y, panel_w, panel_h, panel_color);
        push_rect(&mut commands, &mut count, panel_x, panel_y, panel_w, 2, (57, 167, 189, 255));
        for row in 0..rows {
            let y = panel_y + 8 + row as i32 * 18;
            if row == selected {
                push_rect(&mut commands, &mut count, panel_x + 5, y - 3, panel_w - 10, 15, selected_bg);
            }
            let color = if row == selected { selected_text_color } else { normal_text_color };
            let mut line = [0u8; TEXT_CAPACITY];
            let id = option_id(tab, row);
            let label = if id != 0 {
                option_text(id, english, &mut line)
            } else {
                static_item_text(tab, row, features)
            };
            push_text(&mut commands, &mut count, panel_x + 12, y, label, color);
        }
        let footer = if english { "D-PAD CHANGE TAB/MOVE  R2 SELECT  L2 BACK" } else { "D-PAD TROCA ABA/MOVE  R2 ALTERA  L2 VOLTA" };
        push_text(&mut commands, &mut count, panel_x + 8, panel_y + panel_h - 11,
                  footer, if high_contrast { (255, 255, 255, 255) } else { (137, 170, 188, 255) });
    } else {
        let collapsed = if english { "R2 OPEN  L2 CLOSE" } else { "R2 ABRIR  L2 FECHAR" };
        push_text(&mut commands, &mut count, panel_x + 8, 42, collapsed, normal_text_color);
    }

    let copy_count = min(count, min(capacity as usize, MAX_COMMANDS));
    unsafe { ptr::copy_nonoverlapping(commands.as_ptr(), output, copy_count); }
    copy_count as u32
}
'@

# 9) Build the patch payload in a temporary directory; do not write into the source package.
$tempRoot = Join-Path ([System.IO.Path]::GetTempPath()) ('LVNX-RustMenuPatch-' + [guid]::NewGuid().ToString('N'))
$filesRoot = Join-Path $tempRoot 'files'
$runLog = Join-Path (Split-Path -Parent $zipTarget) ('lvnx-rust-menu-patch-1.1.0-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '.log')
$buildLog = Join-Path (Split-Path -Parent $zipTarget) ('lvnx-rust-menu-rust-build-1.1.0-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '.log')
Start-Transcript -LiteralPath $runLog
try {
    $paths = @(
        'src/sdl/v2_ui.cpp',
        'src/sdl/lvnx_rust_menu_ffi.h',
        'src/sdl/lvnx-rust-menu.enabled',
        'src/lvnx_rust_menu/Cargo.toml',
        'src/lvnx_rust_menu/Cargo.lock',
        'src/lvnx_rust_menu/src/lib.rs'
    )
    foreach ($path in $paths) {
        $full = Join-Path $filesRoot ($path.Replace('/', [System.IO.Path]::DirectorySeparatorChar))
        New-Item -ItemType Directory -Path (Split-Path -Parent $full) -Force | Out-Null
    }

    Write-Utf8NoBom -Path (Join-Path $filesRoot 'src\sdl\v2_ui.cpp') -Text $ui
    Write-Utf8NoBom -Path (Join-Path $filesRoot 'src\sdl\lvnx_rust_menu_ffi.h') -Text $ffiHeader
    Write-Utf8NoBom -Path (Join-Path $filesRoot 'src\sdl\lvnx-rust-menu.enabled') -Text "LVNX Rust top-bar menu patch v1.1.0$nl"
    Write-Utf8NoBom -Path (Join-Path $filesRoot 'src\lvnx_rust_menu\Cargo.toml') -Text $cargoToml
    Write-Utf8NoBom -Path (Join-Path $filesRoot 'src\lvnx_rust_menu\Cargo.lock') -Text $cargoLock
    Write-Utf8NoBom -Path (Join-Path $filesRoot 'src\lvnx_rust_menu\src\lib.rs') -Text $rustLib

    $operations = @()
    foreach ($path in $paths) {
        $filePath = Join-Path $filesRoot ($path.Replace('/', [System.IO.Path]::DirectorySeparatorChar))
        $action = if ($path -eq 'src/sdl/v2_ui.cpp') { 'replace' } else { 'add' }
        $operations += [ordered]@{ path = $path; action = $action; sha256 = (Get-Sha256Hex $filePath).ToLowerInvariant() }
    }
    $patchManifest = [ordered]@{
        schema_version = 1
        patch_id = 'rust-topbar-menu'
        version = '1.1.0'
        display_name = 'Menu Rust · Jogo, Video, Audio e Sistema'
        description = 'Expande o overlay Rust com as configuracoes existentes de jogo, video, audio e sistema; mantem Patches. Co-op e depuracao ficam para a proxima etapa.'
        target_project_id = 'alguembarbudo/lost-vikings-nx'
        target_variant = 'unified'
        base_source_manifest_sha256 = $manifestHash
        required_capabilities = @()
        files = $operations
    }
    $patchManifestPath = Join-Path $tempRoot 'patch-manifest.json'
    Write-Utf8NoBom -Path $patchManifestPath -Text ($patchManifest | ConvertTo-Json -Depth 8)

    # Compile the exact Rust static library before producing the ZIP.
    Invoke-RustMenuCheck -ManifestPath (Join-Path $filesRoot 'src\lvnx_rust_menu\Cargo.toml') `
        -TargetDirectory (Join-Path $tempRoot 'rust-target') -LogPath $buildLog

    # Create canonical ZIP entries (forward slashes); the base Makefile is not part of this patch.
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = [System.IO.Compression.ZipFile]::Open($zipTarget, [System.IO.Compression.ZipArchiveMode]::Create)
    try {
        Add-ZipFileEntry -Archive $archive -EntryName 'patch-manifest.json' -FilePath $patchManifestPath
        foreach ($path in $paths) {
            $filePath = Join-Path $filesRoot ($path.Replace('/', [System.IO.Path]::DirectorySeparatorChar))
            Add-ZipFileEntry -Archive $archive -EntryName ('files/' + $path) -FilePath $filePath
        }
    }
    finally { $archive.Dispose() }

    # Verify ZIP entries and hashes against the manifest before reporting success.
    $verify = [System.IO.Compression.ZipFile]::OpenRead($zipTarget)
    try {
        $entryNames = @($verify.Entries | ForEach-Object { $_.FullName })
        if ($entryNames.Count -ne ($paths.Count + 1) -or $entryNames -notcontains 'patch-manifest.json') {
            throw 'Verificacao das entradas ZIP falhou.'
        }
        $manifestEntry = $verify.GetEntry('patch-manifest.json')
        $manifestReader = New-Object System.IO.StreamReader($manifestEntry.Open(), [System.Text.Encoding]::UTF8)
        try { $zipManifest = $manifestReader.ReadToEnd() | ConvertFrom-Json }
        finally { $manifestReader.Dispose() }
        $manifestBaseMatches = [string]::Equals([string]$zipManifest.base_source_manifest_sha256,
            [string]$manifestHash, [StringComparison]::OrdinalIgnoreCase)
        if ($zipManifest.version -ne '1.1.0' -or $zipManifest.patch_id -ne 'rust-topbar-menu' -or
            -not $manifestBaseMatches -or $zipManifest.files.Count -ne $operations.Count) {
            throw 'Manifesto interno do ZIP nao corresponde a versao/origem/opcoes esperadas.'
        }
        foreach ($operation in $operations) {
            $entryName = 'files/' + $operation.path
            $entry = $verify.GetEntry($entryName)
            if (-not $entry) { throw "Entrada ZIP ausente: $($operation.path)" }
            $entryStream = $entry.Open()
            try { $entryHash = Get-StreamSha256Hex -Stream $entryStream }
            finally { $entryStream.Dispose() }
            if (-not [string]::Equals([string]$entryHash, [string]$operation.sha256, [StringComparison]::OrdinalIgnoreCase)) {
                throw "SHA-256 da entrada ZIP nao confere: $($operation.path) ($entryHash)."
            }
        }
    }
    finally { $verify.Dispose() }

    $report = @(
        'PATCH MENU RUST TOP-BAR v1.1.0 GERADO E VERIFICADO',
        "Origem-base (somente leitura): $source",
        "source-manifest SHA-256: $manifestHash",
        "v2_ui.cpp base SHA-256: $uiBaseHash",
        "Makefile.switch base SHA-256 (preservado, nao incluido no patch): $makeBaseHash",
        "Builder commit validado (somente leitura): $builderHead ($builderBranch)",
        "Builder root reportado pelo Git: $builderTop",
        "Builder root informado ao PowerShell: $builder",
        "Patch ZIP: $zipTarget",
        "Patch ZIP SHA-256: $(Get-Sha256Hex $zipTarget)",
        "Log completo: $runLog",
        "Arquivos no patch: $($paths.Count)",
        "Builder: validado e intocado (somente arquivos src/ no patch)",
        "Rust staticlib Switch: OK (log: $buildLog)",
        'Controles: START/+ ou - abre/fecha; D-pad navega; L2 volta; R2 altera/confirma.',
        'A/B/X/Y e analógicos continuam no gameplay; nenhum teclado/atalho de teclado é usado.',
        'Opcoes recuperadas: jogo, video, tela dividida, audio e sistema; Co-op/depuracao ficam para a proxima etapa; Patches continua informativo.',
        'A origem-base, o Builder e o checkout original do port nao foram modificados.',
        'Ainda falta importar o ZIP, compilar NRO e testar as alteracoes no Eden; a biblioteca Rust compilada nao prova runtime do jogo.'
    ) -join [Environment]::NewLine
    Write-Output $report
    Set-Clipboard -Value $report
}
catch {
    if (Test-Path -LiteralPath $zipTarget) { Remove-Item -LiteralPath $zipTarget -Force }
    throw
}
finally {
    if (Test-Path -LiteralPath $tempRoot) { Remove-Item -LiteralPath $tempRoot -Recurse -Force }
    try { Stop-Transcript | Out-Null } catch {}
}
