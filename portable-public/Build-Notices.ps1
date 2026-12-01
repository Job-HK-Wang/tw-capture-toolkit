[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [Parameter(Mandatory)][string]$QtPrefix,
    [Parameter(Mandatory)][string]$VcpkgInstalled,
    [string]$CMake = 'cmake'
)

$ErrorActionPreference = 'Stop'
$source = Split-Path -Parent $PSScriptRoot
$build = (Resolve-Path -LiteralPath $BuildDirectory).ProviderPath
$reviewDirectory = Join-Path $build ('portable-components/notices-' + [Guid]::NewGuid().ToString('N'))
$thirdParty = Join-Path $reviewDirectory 'third-party'
$ffi = Join-Path $source 'snow_rust_ffi/Cargo.toml'
$paragraph = Join-Path $source 'snow-crates/crates/snow-ocr-process/Cargo.toml'
$manifests = @($ffi, $paragraph, (Join-Path $source 'snow_shot/rust/snow-shot-mcp/Cargo.toml'),
    (Join-Path $source 'snow_shot/rust/snow-shot-updater/Cargo.toml'))

& (Join-Path $source 'scripts/collect-third-party-licenses.ps1') `
    -Destination $thirdParty -AllowedRoot $build `
    -VcpkgPrefix (Join-Path $VcpkgInstalled 'x64-windows-static') -QtPrefix $QtPrefix `
    -CargoManifest $manifests `
    -CargoOptions @{ $ffi = @('--features', 'selected-text,language-detection'); $paragraph = @('--no-default-features') } `
    -AntDesignNotice (Join-Path $source 'ant_design_qt/THIRD_PARTY_NOTICES.md') `
    -FallbackLicenseDirectory (Join-Path $source 'licenses') -UseCachedCargoTree | Out-Host

$output = Join-Path $reviewDirectory 'LICENSES.txt'
$script = Join-Path $PSScriptRoot 'Write-Notices.cmake'
& $CMake "-DTHIRD_PARTY_DIR=$($thirdParty.Replace('\', '/'))" "-DNOTICE_FILE=$($output.Replace('\', '/'))" -P $script
if ($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $output -PathType Leaf)) {
    throw 'Unable to generate the portable license notice.'
}
$output
