[CmdletBinding()]
param(
    [string]$Version = "",
    [string]$SourceRoot = (Join-Path $PSScriptRoot "../.."),
    [string]$GameBuild = (Join-Path $SourceRoot "Build/ZEQ2-Lite - 1536 - BLAZED VERSION"),
    [string]$OutputRoot = "",
    [switch]$StageOnly,
    [switch]$Force
)

$ErrorActionPreference = "Stop"
if ([string]::IsNullOrWhiteSpace($Version)) {
    $versionHeader = Join-Path $SourceRoot "Shared\q_shared.h"
    $versionLine = Select-String -LiteralPath $versionHeader -Pattern '^#define\s+ASCENDANT_VERSION\s+"([^"]+)"' | Select-Object -First 1
    if (-not $versionLine) { throw "No se encontro ASCENDANT_VERSION en $versionHeader" }
    $Version = $versionLine.Matches[0].Groups[1].Value
}
$packageName = "ZEQ2-Ascendant-v$Version-Windows-x86"
$sourceName = "ZEQ2-Ascendant-v$Version-Source"
$releaseRoot = if ($OutputRoot) { [IO.Path]::GetFullPath($OutputRoot) } else { Join-Path $SourceRoot "Build\Releases" }
$stage = Join-Path $releaseRoot $packageName
$sourceStage = Join-Path $releaseRoot $sourceName
$zipPath = Join-Path $releaseRoot "$packageName.zip"
$sourceZipPath = Join-Path $releaseRoot "$sourceName.zip"

function Assert-ChildPath([string]$Path, [string]$Parent) {
    $resolvedParent = [IO.Path]::GetFullPath($Parent).TrimEnd('\') + '\'
    $resolvedPath = [IO.Path]::GetFullPath($Path)
    if (-not $resolvedPath.StartsWith($resolvedParent, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Ruta de salida insegura: $resolvedPath"
    }
}

function Reset-Output([string]$Path) {
    Assert-ChildPath $Path $releaseRoot
    if (Test-Path -LiteralPath $Path) {
        if (-not $Force) { throw "Ya existe $Path. Usa -Force para regenerarlo." }
        Remove-Item -LiteralPath $Path -Recurse -Force
    }
}

function Copy-RequiredFile([string]$RelativePath, [string]$DestinationRoot) {
    $source = Join-Path $GameBuild $RelativePath
    if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { throw "Falta archivo obligatorio: $source" }
    $destination = Join-Path $DestinationRoot $RelativePath
    New-Item -ItemType Directory -Path (Split-Path -Parent $destination) -Force | Out-Null
    Copy-Item -LiteralPath $source -Destination $destination -Force
}

function Invoke-Robocopy([string]$From, [string]$To, [string[]]$Arguments) {
    New-Item -ItemType Directory -Path $To -Force | Out-Null
    & robocopy $From $To @Arguments /R:1 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "Robocopy fallo ($LASTEXITCODE): $From" }
}

function Get-ControlBindings([string]$Path) {
    $binds = @{}
    foreach ($line in Get-Content -LiteralPath $Path) {
        if ($line -match '^bind\s+(\S+)\s+"([^"]*)"\s*$') {
            $binds[$Matches[1]] = $Matches[2]
        }
    }
    return $binds
}

function Assert-AscendantControlPresets {
    $defaultPath = Join-Path $GameBuild 'ZEQ2\default.cfg'
    $default = Get-ControlBindings $defaultPath
    $preset = Get-ControlBindings (Join-Path $GameBuild 'ZEQ2\ascendant_controls.cfg')
    $split = Get-ControlBindings (Join-Path $GameBuild 'Tools\AscendantSplitScreen\split_gamepad.cfg')
    if ($default.Count -ne $preset.Count -or $default['TAB'] -ne '+button7' -or
        $default['JOY1'] -ne '+asc_flight' -or $default['JOY3'] -ne '+attack' -or
        $default['JOY16'] -ne '+button9') {
        throw 'La configuracion de fabrica no usa los controles Ascendant.'
    }
    foreach ($key in $preset.Keys) {
        if ($default[$key] -cne $preset[$key]) { throw "Binding de fabrica incoherente: $key" }
    }
    $padKeys = @($preset.Keys | Where-Object { $_ -match '^JOY\d+$' })
    if ($split.Count -ne $padKeys.Count) { throw 'Faltan controles en el preset de pantalla dividida.' }
    foreach ($key in $padKeys) {
        if ($split[$key] -cne $preset[$key]) { throw "Binding de pantalla dividida incoherente: $key" }
    }
    $raw = Get-Content -LiteralPath $defaultPath -Raw
    foreach ($setting in 'in_joystick','in_xinput','cg_ascendantBindsVersion') {
        $expected = if ($setting -eq 'cg_ascendantBindsVersion') { '(?:[7-9]|[1-9]\d+)' } else { '1' }
        if ($raw -notmatch ('(?m)^seta\s+' + $setting + '\s+"' + $expected + '"\s*$')) {
            throw "Ajuste de fabrica ausente: $setting"
        }
    }
}

if (-not (Test-Path -LiteralPath $GameBuild -PathType Container)) { throw "No existe la compilacion: $GameBuild" }
Assert-AscendantControlPresets
New-Item -ItemType Directory -Path $releaseRoot -Force | Out-Null
Reset-Output $stage
Reset-Output $sourceStage
foreach ($archive in @($zipPath, $sourceZipPath, "$zipPath.sha256", "$sourceZipPath.sha256")) {
    Assert-ChildPath $archive $releaseRoot
    if (Test-Path -LiteralPath $archive) {
        if (-not $Force) { throw "Ya existe $archive. Usa -Force para regenerarlo." }
        Remove-Item -LiteralPath $archive -Force
    }
}

New-Item -ItemType Directory -Path $stage -Force | Out-Null

$runtimeFiles = @(
    "ZEQ2-Ascendant.exe",
    "Import-AscendantMod.ps1",
    "ZEQ2AscendantDedicated.exe",
    "ZEQ2 Ascendant Server Creator.exe",
    "SDL.dll", "OpenAL32.dll", "wrap_oal.dll",
    "libcurl-3.dll", "libogg.dll", "libvorbis.dll", "libvorbisfile.dll"
)
foreach ($file in $runtimeFiles) { Copy-RequiredFile $file $stage }
if (Test-Path -LiteralPath (Join-Path $GameBuild "Ascendant_Controller_Guide_ES_EN.pdf")) {
    Copy-RequiredFile "Ascendant_Controller_Guide_ES_EN.pdf" $stage
}

$assetArgs = @(
    "/E",
    "/XD", ".svn", ".git", "userhome", "backups", "screenshots", "demos", "vm", "BigMap_BR_TEST", "iqm_test", "texold", "energyballnegativeold",
    "/XF", "asc_mod_*.pk3", "ascendant_dev_maps.cfg", "*.psd", "*.blend", "*.blend1", "*.max", "*.obj", "*.prt", "*.srf", "*.xcf", "*.sfk", "*.backup", "*.grfx2", "*.phys2", "*.mtl", "*.rar", "*.7z", "*.zip", "*.lock", "*.db", "*.log", "*.lnk", "*.shs", "*.map", "*.lin", "*.ase", "*.md", "*.ms3d", "*.mm3d", "*.zmesh", "*.bak", "*.tmp", "*.svn-base",
    "zeq2config.cfg", "zeq2config_server.cfg", "zeq2config - copia.cfg", "ascendant_server_creator.cfg", "ZEQ2_server.cfg",
    "ascendant_menu-server.cfg", "zeq2history", "zeq_ai_social_memory.dat", "ascendant_gamepad_test.txt", "serverbans.dat", "stderr.txt"
)
Invoke-Robocopy (Join-Path $GameBuild "ZEQ2") (Join-Path $stage "ZEQ2") $assetArgs

foreach ($qvm in @("cgame.qvm", "game.qvm", "ui.qvm")) {
    Copy-RequiredFile ("ZEQ2\vm\" + $qvm) $stage
}

if (Test-Path -LiteralPath (Join-Path $GameBuild "Tools\AscendantSplitScreen")) {
    Invoke-Robocopy (Join-Path $GameBuild "Tools\AscendantSplitScreen") (Join-Path $stage "Tools\AscendantSplitScreen") @("/E", "/XD", ".svn", "/XF", "*.tmp", "*.bak")
}

$bridgeSource = Join-Path $SourceRoot "Tools\AscendantLLMBridge"
if (Test-Path -LiteralPath $bridgeSource) {
    Invoke-Robocopy $bridgeSource (Join-Path $stage "Tools\AscendantLLMBridge") @(
        "/E", "/XD", ".svn", "__pycache__", "/XF", "config.json", "zeq2.txt", "*.pyc", "*.tmp", "*.bak"
    )
    $publicConfig = @'
{
  "log_path": "../../stderr.txt",
  "mock": true,
  "provider": "mock",
  "reply_delay_ms": 900,
  "rcon_host": "127.0.0.1",
  "rcon_port": 27960,
  "rcon_timeout_seconds": 2.0,
  "rcon_password_env": "ASCENDANT_RCON_PASSWORD",
  "api_url": "https://api.openai.com/v1/responses",
  "api_key_env": "OPENAI_API_KEY",
  "model": "gpt-5.6-luna",
  "reasoning_effort": "none",
  "max_output_tokens": 80,
  "store_responses": false,
  "api_timeout_seconds": 4,
  "local_api_url": "http://127.0.0.1:11434/api/chat",
  "local_model": "qwen3:4b-instruct",
  "local_timeout_seconds": 10,
  "local_startup_timeout_seconds": 180,
  "local_keep_alive": "30m",
  "local_num_predict": 32,
  "local_context_tokens": 2048,
  "local_history_turns": 3,
  "local_temperature": 0.35,
  "local_top_p": 0.85,
  "local_repeat_penalty": 1.15
}
'@
    Set-Content -LiteralPath (Join-Path $stage "Tools\AscendantLLMBridge\config.example.json") -Value $publicConfig -Encoding UTF8
}

$readmeEs = @"
ZEQ2: ASCENDANT v$Version - VERSION ESTABLE PARA WINDOWS
======================================================

ZEQ2: Ascendant es una modificacion comunitaria, gratuita y no oficial.

INICIO RAPIDO
1. Extrae todo el ZIP en una carpeta normal; no ejecutes el juego dentro del ZIP.
2. Abre ZEQ2-Ascendant.exe.
3. Para crear un servidor, abre ZEQ2 Ascendant Server Creator.exe.
4. Para pantalla dividida, abre uno de los lanzadores de Tools\AscendantSplitScreen y conecta los mandos antes de iniciarlo.

CONTROLES
La configuracion oficial de teclado, raton y mando XInput ya viene activa en una instalacion nueva. Tus cambios personales se guardan aparte en zeq2config.cfg. Para restaurar el preset oficial, usa Restaurar en Controles y en Ajustes de mando.

MODOS INCLUIDOS
- Struggle
- Team Rounds
- Battle Royale Solos
- Battle Royale Duos
- Team Duel (Shared Lives)
- Tournament
- Tournament of Power

IA Y DIALOGOS
Los bots funcionan sin un LLM externo. La IA generativa es opcional. Consulta Tools\AscendantLLMBridge\README.md para usar Ollama local gratuitamente o una API pagada. Nunca publiques una clave API ni una clave RCON dentro de un archivo CFG.

REQUISITOS MINIMOS PROVISIONALES
- Windows 10 de 64 bits
- Procesador de dos nucleos a 2.5 GHz (Intel Core i3 de 4.a generacion o AMD FX-6300 aproximado)
- 4 GB de RAM para una instancia; 8 GB para pantalla dividida
- GPU compatible con OpenGL 2.0, 1 GB de VRAM (GTX 750 Ti, R7 260X o Intel HD 530 aproximada)
- 6 GB libres
- Resolucion 1280x720

REQUISITOS RECOMENDADOS PROVISIONALES
- Windows 10/11 de 64 bits
- Procesador de cuatro nucleos a 3.0 GHz (Intel Core i5 de 6.a generacion o Ryzen 3 aproximado)
- 8 GB de RAM para una instancia; 16 GB para pantalla dividida
- GTX 1050 Ti/GTX 1650/RX 570 o superior, 4 GB de VRAM
- SSD con 6 GB libres
- Resolucion 1920x1080
- Mando XInput; dos mandos XInput para pantalla dividida

Estos requisitos son una primera estimacion y se ajustaran con telemetria voluntaria y reportes de jugadores. El ejecutable actual es de 32 bits.

SOPORTE
Al reportar un error incluye: version, modo, mapa, numero de jugadores/bots, pasos para reproducirlo y el archivo stderr.txt si existe. Elimina contrasenas o claves antes de enviarlo.

AVISO
Dragon Ball y sus personajes pertenecen a sus respectivos titulares. Este proyecto no esta afiliado, patrocinado ni aprobado por ellos. Consulta CREDITS_AND_LICENSES.txt y COPYING.txt.
"@

$readmeEn = @"
ZEQ2: ASCENDANT v$Version - WINDOWS RELEASE
================================================

ZEQ2: Ascendant is a free, unofficial community modification.

QUICK START
1. Extract the entire ZIP to a normal folder; do not run the game from inside the ZIP.
2. Open ZEQ2-Ascendant.exe.
3. To host a server, open ZEQ2 Ascendant Server Creator.exe.
4. For split screen, open a launcher under Tools\AscendantSplitScreen and connect both controllers before starting it.

CONTROLS
The official keyboard, mouse and XInput controller setup is enabled on a fresh installation. Personal changes are saved separately in zeq2config.cfg. To restore the official preset, use Defaults in Controls and in Controller Settings.

INCLUDED MODES
- Struggle
- Team Rounds
- Battle Royale Solos
- Battle Royale Duos
- Team Duel (Shared Lives)
- Tournament
- Tournament of Power

AI AND DIALOGUE
Bots work without an external LLM. Generative AI is optional. Read Tools\AscendantLLMBridge\README.md to use free local Ollama or a paid API. Never publish an API key or RCON password in a CFG file.

PROVISIONAL MINIMUM REQUIREMENTS
- 64-bit Windows 10
- 2-core 2.5 GHz CPU (roughly Intel Core i3 4th gen or AMD FX-6300)
- 4 GB RAM for one instance; 8 GB for split screen
- OpenGL 2.0 GPU with 1 GB VRAM (roughly GTX 750 Ti, R7 260X or Intel HD 530)
- 6 GB free storage
- 1280x720 display

PROVISIONAL RECOMMENDED REQUIREMENTS
- 64-bit Windows 10/11
- 4-core 3.0 GHz CPU (roughly Intel Core i5 6th gen or Ryzen 3)
- 8 GB RAM for one instance; 16 GB for split screen
- GTX 1050 Ti/GTX 1650/RX 570 or better with 4 GB VRAM
- SSD with 6 GB free storage
- 1920x1080 display
- XInput controller; two XInput controllers for split screen

These requirements are an initial estimate and will be refined from voluntary player reports. The current executable is 32-bit.

SUPPORT
When reporting a bug include the version, mode, map, player/bot count, reproduction steps and stderr.txt when available. Remove passwords and keys before sharing it.

NOTICE
Dragon Ball and its characters belong to their respective rights holders. This project is not affiliated with, sponsored or endorsed by them. See CREDITS_AND_LICENSES.txt and COPYING.txt.
"@

$changelog = @"
ZEQ2: ASCENDANT v$Version
=========================

Actualización jugable / Playable update

- Seven modes including Tournament, Tournament of Power and Team Duel.
- Updated close combat, tournament brackets, aura effects and character portraits.
- Battle Royale elimination, spectator flow, results and team panels.
- Random bot autofill with human-player priority and duo assignment.
- Expanded autonomous bot dialogue in Spanish and English.
- Optional local or paid LLM bridge with local dialogue fallback.
- Bot awareness of player orders, other bots and match events.
- Interactive power-struggle input system.
- Improved controller navigation and visible selection focus.
- Two-instance split-screen launcher with separate controller routing.
- Graphical dedicated-server creator with vote, RCON, MOTD, map and mode settings.
"@

$knownIssues = @"
KNOWN ISSUES / PROBLEMAS CONOCIDOS - v$Version
==============================================

- This is a 32-bit build. Large custom maps, unusually heavy characters or more than 16 clients can exhaust address space.
- Hardware requirements are provisional and need broader testing.
- Local LLM quality and response time depend heavily on the selected model and hardware; normal local bot dialogue remains available.
- Split screen runs two game processes and therefore uses substantially more CPU, RAM and VRAM.
- Connect both XInput controllers before launching split screen. Unusual controller drivers may enumerate devices in a different order.
- Community character and map packs can vary greatly in memory use and stability.

- Esta es una version de 32 bits. Mapas personalizados grandes, personajes especialmente pesados o mas de 16 clientes pueden agotar la memoria disponible.
- Los requisitos de hardware son provisionales y requieren pruebas mas amplias.
- La calidad y demora del LLM local dependen del modelo y el equipo; el dialogo local normal de los bots sigue disponible.
- La pantalla dividida ejecuta dos procesos del juego y consume bastante mas CPU, RAM y VRAM.
- Conecta ambos mandos XInput antes de iniciar la pantalla dividida. Algunos controladores pueden enumerarlos en otro orden.
"@

$credits = @"
ZEQ2: ASCENDANT - CREDITS, LICENSES AND NOTICE
==============================================

ZEQ2: Ascendant is based on ZEQ2-Lite and the id Tech 3 / Quake III Arena source-code lineage.
Engine and game code covered by the GNU General Public License version 2 or later is distributed under those terms. The complete GPL text is included as COPYING.txt. Corresponding source for this exact build is supplied in the separate $sourceName.zip archive.

Ogg Vorbis components are covered by the Xiph.Org BSD-style license included in licenses\Xiph-BSD.txt.
Inter-Quake Model components include their license in licenses\LICENSE_IQM.txt.

Dragon Ball and all related names, characters and imagery belong to their respective rights holders. This is an unofficial, non-commercial fan project and is not affiliated with, sponsored or endorsed by those rights holders.

Before a wider publication, the project owner should complete an asset-by-asset credits audit for models, textures, music, sounds, maps and artwork. A free release and a disclaimer do not replace permission from a copyright holder.
"@

$sourceNotice = @"
SOURCE CODE / CODIGO FUENTE
===========================

The corresponding engine, game, UI and included tool source for ZEQ2: Ascendant v$Version is distributed separately as:
$sourceName.zip

Keep the binary archive, source archive and their SHA-256 files together on every download page. The source package excludes generated builds, personal configuration, backups and third-party compiler binaries.

El codigo fuente correspondiente del motor, juego, interfaz y herramientas incluidas se distribuye por separado en:
$sourceName.zip

Publica juntos el ZIP del juego, el ZIP del codigo fuente y sus archivos SHA-256.
"@

$serverGuide = @"
SERVER QUICK GUIDE / GUIA RAPIDA DE SERVIDOR
=============================================

Open / Abre: ZEQ2 Ascendant Server Creator.exe

Configure the public name, mode, map, maximum clients, MOTD, vote policy and a private RCON password. Start the server from the creator and join it from the game browser.

Configura el nombre publico, modo, mapa, maximo de clientes, MOTD, politica de votos y una clave RCON privada. Inicia el servidor desde el creador y entra desde el buscador del juego.

SECURITY / SEGURIDAD
- Never publish or send your RCON password.
- Do not reuse a personal password.
- Only admins authenticated with RCON should manage bots.
- If you share stderr.txt or a CFG, remove passwords and API keys first.
"@

Set-Content -LiteralPath (Join-Path $stage "README_ES.txt") -Value $readmeEs -Encoding UTF8
Set-Content -LiteralPath (Join-Path $stage "README_EN.txt") -Value $readmeEn -Encoding UTF8
Set-Content -LiteralPath (Join-Path $stage "CHANGELOG.txt") -Value $changelog -Encoding UTF8
Set-Content -LiteralPath (Join-Path $stage "KNOWN_ISSUES.txt") -Value $knownIssues -Encoding UTF8
Set-Content -LiteralPath (Join-Path $stage "CREDITS_AND_LICENSES.txt") -Value $credits -Encoding UTF8
Set-Content -LiteralPath (Join-Path $stage "SOURCE_CODE.txt") -Value $sourceNotice -Encoding UTF8
Set-Content -LiteralPath (Join-Path $stage "SERVER_GUIDE_ES_EN.txt") -Value $serverGuide -Encoding UTF8
Set-Content -LiteralPath (Join-Path $stage "VERSION.txt") -Value "ZEQ2: Ascendant v$Version`r`nWindows x86" -Encoding UTF8
Copy-Item -LiteralPath (Join-Path $SourceRoot "COPYING.txt") -Destination (Join-Path $stage "COPYING.txt") -Force
New-Item -ItemType Directory -Path (Join-Path $stage "licenses") -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $SourceRoot "Engine\ogg_vorbis\LICENSE") -Destination (Join-Path $stage "licenses\Xiph-BSD.txt") -Force
Copy-Item -LiteralPath (Join-Path $SourceRoot "IQM\LICENSE_IQM.txt") -Destination (Join-Path $stage "licenses\LICENSE_IQM.txt") -Force

# Lean corresponding-source archive: no builds, compiler bundle, backups or authored art working files.
New-Item -ItemType Directory -Path $sourceStage -Force | Out-Null
foreach ($folder in @("Engine", "Game", "Shared", "ThirdParty")) {
    Invoke-Robocopy (Join-Path $SourceRoot $folder) (Join-Path $sourceStage $folder) @(
        "/E", "/XD", ".svn", ".git", "vm-*", "vm_*", "backup*", "Debug", "Release", "__pycache__", "/XF", "*.o", "*.obj", "*.exe", "*.dll", "*.pdb", "*.pyc", "*.stackdump", "*.qvm", "*.bak", "*.tmp", "*.orig", "*.log", "*.rej", "*.bak.*"
    )
}
foreach ($file in @("Makefile", "Compile.bat", "Compile Engine.bat", "MinGW.sh", "MacOSX.sh", "COPYING.txt")) {
    Copy-Item -LiteralPath (Join-Path $SourceRoot $file) -Destination (Join-Path $sourceStage $file) -Force
}
New-Item -ItemType Directory -Path (Join-Path $sourceStage "Tools") -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $SourceRoot "Tools\AscendantServerCreator.cs") -Destination (Join-Path $sourceStage "Tools\AscendantServerCreator.cs") -Force
Copy-Item -LiteralPath (Join-Path $GameBuild "Import-AscendantMod.ps1") -Destination (Join-Path $sourceStage "Tools")
foreach ($toolFolder in @("AscendantLLMBridge", "AscendantSplitScreen")) {
    Invoke-Robocopy (Join-Path $SourceRoot "Tools\$toolFolder") (Join-Path $sourceStage "Tools\$toolFolder") @(
        "/E", "/XD", ".svn", "__pycache__", "/XF", "config.json", "zeq2.txt", "*.pyc", "*.tmp", "*.bak"
    )
}
Copy-Item -LiteralPath (Join-Path $stage "Tools\AscendantLLMBridge\config.example.json") -Destination (Join-Path $sourceStage "Tools\AscendantLLMBridge\config.example.json") -Force
Set-Content -LiteralPath (Join-Path $sourceStage "VERSION.txt") -Value "ZEQ2: Ascendant v$Version corresponding source" -Encoding UTF8

$forbiddenFiles = Get-ChildItem -LiteralPath $stage -Recurse -Force | Where-Object {
    $_.Name -eq ".svn" -or $_.Extension -in @(".psd", ".blend", ".blend1", ".max", ".obj", ".prt", ".srf", ".ms3d", ".mm3d", ".zmesh", ".bak", ".pdb")
}
if ($forbiddenFiles) { throw "La auditoria encontro archivos privados/de desarrollo: $($forbiddenFiles.FullName -join ', ')" }

$qvms = Get-ChildItem -LiteralPath (Join-Path $stage "ZEQ2\vm") -File
if (($qvms.Name | Sort-Object) -join ',' -ne 'cgame.qvm,game.qvm,ui.qvm') { throw "Contenido QVM inesperado." }

$textFiles = Get-ChildItem -LiteralPath $stage -Recurse -File | Where-Object { $_.Extension -in @(".cfg", ".txt", ".json", ".bat", ".ps1", ".py", ".md") }
$tokenHits = $textFiles | Select-String -Pattern 'sk-[A-Za-z0-9_-]{20,}' -ErrorAction SilentlyContinue
$jsonHits = $textFiles | Where-Object Extension -eq '.json' | Select-String -Pattern '(?i)"(api[_-]?key|openai_api_key|rcon_password)"\s*:\s*"[^"\s]{8,}"' -ErrorAction SilentlyContinue
$cfgHits = $textFiles | Where-Object Extension -eq '.cfg' | Select-String -Pattern '(?i)^\s*(seta?\s+)?rcon(password)?\s+["'']?[^\s"'']{4,}' -ErrorAction SilentlyContinue
$hits = @($tokenHits) + @($jsonHits) + @($cfgHits)
if ($hits) {
    $secretPaths = (($hits.Path | Select-Object -Unique) -join ', ')
    throw "Posible secreto en paquete: $secretPaths"
}

if ($StageOnly) { return }
Write-Host "Comprimiendo paquete del juego..."
Add-Type -AssemblyName System.IO.Compression.FileSystem
foreach ($dir in @($stage, $sourceStage)) {
    [IO.Compression.ZipFile]::CreateFromDirectory($dir, "$dir.zip", [IO.Compression.CompressionLevel]::Optimal, $true)
}

foreach ($archive in @($zipPath, $sourceZipPath)) {
    $hash = Get-FileHash -LiteralPath $archive -Algorithm SHA256
    "$($hash.Hash.ToLowerInvariant())  $([IO.Path]::GetFileName($archive))" | Set-Content -LiteralPath "$archive.sha256" -Encoding ASCII
}

$gameFiles = Get-ChildItem -LiteralPath $stage -Recurse -File
$sourceFiles = Get-ChildItem -LiteralPath $sourceStage -Recurse -File
$report = @"
ZEQ2: Ascendant public release report
Version: $Version
Generated: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss zzz')
Game folder: $stage
Game files: $($gameFiles.Count)
Game size MiB: $([math]::Round(($gameFiles | Measure-Object Length -Sum).Sum / 1MB, 2))
Game ZIP: $zipPath
Source files: $($sourceFiles.Count)
Source size MiB: $([math]::Round(($sourceFiles | Measure-Object Length -Sum).Sum / 1MB, 2))
Source ZIP: $sourceZipPath
Audit: PASS (no .svn, development art, old QVM backups or detected embedded secrets)
"@
Set-Content -LiteralPath (Join-Path $releaseRoot "RELEASE_REPORT-v$Version.txt") -Value $report -Encoding UTF8
if (Test-Path -LiteralPath (Join-Path $PSScriptRoot "PUBLICATION_CHECKLIST_ES_EN.txt")) {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot "PUBLICATION_CHECKLIST_ES_EN.txt") -Destination (Join-Path $releaseRoot "PUBLICATION_CHECKLIST_ES_EN.txt") -Force
}
Write-Host $report
