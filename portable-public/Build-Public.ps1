[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$QtPrefix,
    [Parameter(Mandatory)][string]$VcpkgRoot,
    [Parameter(Mandatory)][string]$VcpkgInstalled,
    [Parameter(Mandatory)][string]$LibClang,
    [string]$CMake = 'cmake',
    [string]$Ninja,
    [string]$Dotnet = 'dotnet',
    [string]$Python = 'python',
    [string]$RuntimeVersion,
    [string]$RestoreConfigFile,
    [string]$ArtifactCache,
    [string]$BasePortable,
    [string]$ReleaseDirectory,
    [ValidateRange(1, 64)][int]$Jobs = 5,
    [switch]$ConfigureOnly,
    [switch]$NativeOnly,
    [switch]$BuildTests,
    [switch]$LinkMap
)

$ErrorActionPreference = 'Stop'
function Check-Exit([string]$Stage) {
    if ($LASTEXITCODE -ne 0) { throw "$Stage failed with exit code $LASTEXITCODE." }
}

$meta = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'release-meta.json') -Raw | ConvertFrom-Json
if ([string]::IsNullOrWhiteSpace($RuntimeVersion)) {
    $RuntimeVersion = [string]$meta.runtime_version
}

$source = Split-Path -Parent $PSScriptRoot
$build = [IO.Path]::GetFullPath($BuildDirectory)
$qtResolved = [IO.Path]::GetFullPath($QtPrefix)
$vcpkgRootResolved = [IO.Path]::GetFullPath($VcpkgRoot)
$vcpkgInstalledResolved = [IO.Path]::GetFullPath($VcpkgInstalled)
$ocr = Join-Path $build 'portable-components/WindowsOcr.exe'
if ($BuildTests -and !$NativeOnly -and !$ConfigureOnly) {
    throw 'Use -BuildTests with -NativeOnly or -ConfigureOnly. Packaging requires a production executable.'
}
if (-not ($ConfigureOnly -or $NativeOnly) -and (!$BasePortable -or !$ReleaseDirectory)) {
    throw 'Packaging needs -BasePortable and -ReleaseDirectory.'
}
& (Join-Path $PSScriptRoot 'windows-ocr/Build.ps1') -OutputPath $ocr

$env:PYTHONDONTWRITEBYTECODE = '1'
$env:LIBCLANG_PATH = (Resolve-Path -LiteralPath $LibClang).ProviderPath
$env:PATH = "$env:LIBCLANG_PATH;$env:PATH"
$pythonExe = (& $Python -B -c 'import sys; print(sys.executable)') | Select-Object -Last 1
Check-Exit 'Python discovery'

$trimSet = [System.Collections.Generic.List[string]]::new()
foreach ($rawPath in @($source, $build, $qtResolved, $vcpkgRootResolved, $vcpkgInstalledResolved)) {
    $back = $rawPath.Replace('/', '\').TrimEnd('\')
    $fwd = $rawPath.Replace('\', '/').TrimEnd('/')
    if ($back -and -not $trimSet.Contains($back)) { $trimSet.Add($back) }
    if ($fwd -and -not $trimSet.Contains($fwd)) { $trimSet.Add($fwd) }
}
$trimPrefixes = $trimSet -join ';'

$cargoHome = if ($env:CARGO_HOME) { $env:CARGO_HOME } else { Join-Path $HOME '.cargo' }
$rustupHome = if ($env:RUSTUP_HOME) { $env:RUSTUP_HOME } else { Join-Path $HOME '.rustup' }
$remapList = [System.Collections.Generic.List[string]]::new()
$mapPairs = @(
    @{ Path = $source; Target = '/src' },
    @{ Path = (Join-Path $cargoHome 'registry\src'); Target = '/cargo-registry' },
    @{ Path = $cargoHome; Target = '/cargo' },
    @{ Path = $rustupHome; Target = '/rustup' },
    @{ Path = $build; Target = '/build' }
)
foreach ($pair in $mapPairs) {
    if ([string]::IsNullOrWhiteSpace($pair.Path)) { continue }
    $back = ([IO.Path]::GetFullPath($pair.Path)).Replace('/', '\').TrimEnd('\')
    $fwd = $back.Replace('\', '/')
    $remapList.Add("$back=$($pair.Target)")
    if ($fwd -cne $back) {
        $remapList.Add("$fwd=$($pair.Target)")
    }
}
$remapUnique = @($remapList | Select-Object -Unique)
$remapCmakeArg = $remapUnique -join ';'

$oldCargoIncremental = $env:CARGO_INCREMENTAL
$oldLibraryArchitectureCache = $env:SNOW_LIBRARY_ARCHITECTURE_CACHE
$oldVcpkgRoot = $env:VCPKG_ROOT
$pushedBuildDir = $false
try {
    New-Item -ItemType Directory -Force -Path $build | Out-Null
    Push-Location -LiteralPath $build
    $pushedBuildDir = $true
    $env:CARGO_INCREMENTAL = '0'
    $env:SNOW_LIBRARY_ARCHITECTURE_CACHE = Join-Path $build 'library-architecture-cache'
    $env:VCPKG_ROOT = $vcpkgRootResolved

    $overlays = Get-ChildItem -LiteralPath (Join-Path $source 'cmake/vcpkg-overlay-ports') -Directory
    $overlayPaths = ($overlays.FullName -join ';')
    $options = @(
        '-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded',
        "-DCMAKE_TOOLCHAIN_FILE=$(Join-Path $VcpkgRoot 'scripts/buildsystems/vcpkg.cmake')",
        "-DQt6_DIR=$(Join-Path $QtPrefix 'lib/cmake/Qt6')",
        "-DPython3_EXECUTABLE=$pythonExe",
        "-DFETCHCONTENT_SOURCE_DIR_SNOW_MICROTEX_SOURCE=$(Join-Path $PSScriptRoot 'dependencies/MicroTeX')",
        "-DVCPKG_INSTALLED_DIR=$VcpkgInstalled", '-DVCPKG_TARGET_TRIPLET=x64-windows-static',
        '-DVCPKG_MANIFEST_FEATURES=snow-shot', '-DVCPKG_MANIFEST_INSTALL=OFF',
        "-DVCPKG_OVERLAY_PORTS=$overlayPaths",
        "-DVCPKG_OVERLAY_TRIPLETS=$(Join-Path $source 'cmake/vcpkg-overlay-triplets')",
        '-DSNOW_APPS_QT_STATIC=ON', '-DSNOW_APPS_RELEASE_STATIC=ON',
        '-DSNOW_APPS_BUILD_SNOW_SHOT=ON', '-DSNOW_APPS_BUILD_SNOW_SHOT_MINI=OFF',
        '-DSNOW_APPS_BUILD_IMAGE_VIEWER=OFF', "-DSNOW_APPS_BUILD_TESTS=$($BuildTests.IsPresent.ToString().ToUpperInvariant())",
        '-DSNOW_APPS_BUILD_BENCHMARKS=OFF', '-DSNOW_APPS_ENABLE_CLANG_TIDY=OFF', '-DSNOW_SHOT_RELEASE_PDB=OFF',
        '-DSNOW_APPS_ENABLE_RELEASE_OPTIMIZATION=OFF', '-DSNOW_APPS_ENABLE_RELEASE_SIZE_OPTIMIZATION=OFF',
        '-DSNOW_IMAGE_PROFILE=redistributable', '-DSNOW_IMAGE_CODEC_SVG=OFF', '-DSNOW_IMAGE_CODEC_ICON=OFF',
        '-DSNOW_IMAGE_LINK_JPEG_DEPENDENCIES=OFF',
        # Pack.py stages the portable OCR adapter and verified local assets.
        '-DSNOW_SHOT_OCR_ASSET_MANIFEST:FILEPATH=',
        "-DSNOW_TRIM_FILE_PREFIXES=$trimPrefixes",
        "-DSNOW_RUST_REMAP_PREFIXES=$remapCmakeArg",
        "-DSNOW_LIBCLANG_BIN_DIR=$env:LIBCLANG_PATH", "-DSNOW_SHOT_PREBUILT_WINDOWS_OCR=$ocr"
    )
    if ($Ninja) { $options += "-DCMAKE_MAKE_PROGRAM=$((Resolve-Path -LiteralPath $Ninja).ProviderPath)" }
    if ($ArtifactCache) { $options += "-DSNOW_SHOT_ARTIFACTS_DIR=$((Resolve-Path -LiteralPath $ArtifactCache).ProviderPath)" }
    if ($LinkMap) { $options += '-DCMAKE_EXE_LINKER_FLAGS=/MAP' }
    $options = @($options | ForEach-Object {
        if ($_ -like '-DSNOW_TRIM_FILE_PREFIXES=*' -or $_ -like '-DSNOW_RUST_REMAP_PREFIXES=*') { $_ }
        else { $_.Replace('\', '/') }
    })
    & $CMake -S $source -B $build -G Ninja @options
    Check-Exit 'CMake configure'
    if ($ConfigureOnly) { return }

    $targets = @('snow_shot', 'snow-shot-updater')
    if ($BuildTests) {
        $targets += 'snow-shot-floating-toolbar-tests', 'snow-shot-stamp-tests',
            'snow-shot-toolbar-main-panel-tests', 'snow-shot-generated-icon-pack-tests',
            'snow-shot-ocr-presentation-tests', 'snow-shot-pinned-window-tests', 'snow-shot-screenshot-tool-palette-tests'
    }
    & $CMake --build $build --parallel $Jobs --target @targets
    Check-Exit 'Snow Shot native build'
    if ($NativeOnly) { return }

    $native = Join-Path $build 'snow_shot/snow_shot.exe'
    $paragraphTarget = Join-Path $build 'paragraph-cargo'
    & (Join-Path $PSScriptRoot 'Build-Paragraph.ps1') -BuildDirectory $paragraphTarget -Jobs $Jobs -RemapPrefixes $remapUnique
    $paragraph = Join-Path $paragraphTarget 'x86_64-pc-windows-msvc/release/snow-ocr-process.exe'
    $crashpad = Join-Path $VcpkgInstalled 'x64-windows-static/tools/crashpad/crashpad_handler.exe'
    $translation = Join-Path $build 'portable-components/translation-payload'
    $translationWork = Join-Path $build 'translation-work'
    New-Item -ItemType Directory -Force -Path (Join-Path $translation 'bin') | Out-Null
    Copy-Item -LiteralPath $native -Destination (Join-Path $translation 'bin/snow_shot.exe') -Force
    $dotnetExe = (Get-Command $Dotnet -CommandType Application | Select-Object -First 1).Source
    & (Join-Path $PSScriptRoot 'translation/Publish-Portable.ps1') -Stage $translation `
        -RuntimeVersion $RuntimeVersion -Dotnet $dotnetExe -RestoreConfigFile $RestoreConfigFile `
        -WorkDirectory $translationWork

    $notices = & (Join-Path $PSScriptRoot 'Build-Notices.ps1') -BuildDirectory $build `
        -QtPrefix $QtPrefix -VcpkgInstalled $VcpkgInstalled -CMake $CMake
    & $Python -B (Join-Path $PSScriptRoot 'Pack.py') --payload $BasePortable --translation $translation `
        --main $native --ocr $ocr --dotnet (Split-Path -Parent $dotnetExe) --output $ReleaseDirectory `
        --native-payload (Split-Path -Parent $native) --paragraph $paragraph --crashpad $crashpad --notices $notices
    Check-Exit 'Portable package'
} finally {
    if ($pushedBuildDir) { Pop-Location }
    $env:CARGO_INCREMENTAL = $oldCargoIncremental
    $env:SNOW_LIBRARY_ARCHITECTURE_CACHE = $oldLibraryArchitectureCache
    $env:VCPKG_ROOT = $oldVcpkgRoot
}
