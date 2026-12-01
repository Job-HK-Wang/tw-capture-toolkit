[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$BuildDirectory,
    [string]$Cargo = 'cargo',
    [string]$RustToolchain = 'nightly-2026-09-08',
    [ValidateRange(1, 64)][int]$Jobs = 2,
    [string[]]$RemapPrefixes = @()
)

$ErrorActionPreference = 'Stop'
$workspace = Join-Path (Split-Path -Parent $PSScriptRoot) 'snow-crates/Cargo.toml'
$target = [IO.Path]::GetFullPath($BuildDirectory)
$oldFlags = $env:RUSTFLAGS
$oldEncoded = $env:CARGO_ENCODED_RUSTFLAGS
$oldIncremental = $env:CARGO_INCREMENTAL
try {
    $env:CARGO_INCREMENTAL = '0'
    $argsList = [System.Collections.Generic.List[string]]::new()
    $argsList.Add('-C')
    $argsList.Add('target-feature=+crt-static')
    foreach ($prefix in $RemapPrefixes) {
        if ($prefix) {
            $argsList.Add("--remap-path-prefix=$prefix")
        }
    }
    if ($argsList.Count -gt 2) {
        Remove-Item Env:\RUSTFLAGS -ErrorAction SilentlyContinue
        $env:CARGO_ENCODED_RUSTFLAGS = ($argsList -join [char]0x1f)
    } else {
        $env:RUSTFLAGS = if ($oldFlags) { "$oldFlags -C target-feature=+crt-static" } else { '-C target-feature=+crt-static' }
    }
    & $Cargo "+$RustToolchain" build --locked --release --manifest-path $workspace --target-dir $target `
        --target x86_64-pc-windows-msvc --package snow-ocr-process --no-default-features --jobs $Jobs
    if ($LASTEXITCODE -ne 0) { throw 'The paragraph worker build failed.' }
} finally {
    if ($null -eq $oldFlags) { Remove-Item Env:\RUSTFLAGS -ErrorAction SilentlyContinue } else { $env:RUSTFLAGS = $oldFlags }
    if ($null -eq $oldEncoded) { Remove-Item Env:\CARGO_ENCODED_RUSTFLAGS -ErrorAction SilentlyContinue } else { $env:CARGO_ENCODED_RUSTFLAGS = $oldEncoded }
    $env:CARGO_INCREMENTAL = $oldIncremental
}
