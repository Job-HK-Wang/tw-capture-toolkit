[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$QtSourceDirectory,
    [Parameter(Mandatory)][string]$DependencySourceDirectory
)

$ErrorActionPreference = 'Stop'
$qt = (Resolve-Path -LiteralPath $QtSourceDirectory).ProviderPath
$audit = (Resolve-Path -LiteralPath $DependencySourceDirectory).ProviderPath
$manifest = Join-Path $audit 'qt-source-worktree-diff.json'
$entries = Get-Content -LiteralPath $manifest -Raw | ConvertFrom-Json

$files = @(foreach ($entry in $entries) {
    if ($entry.status -ne 'changed' -or $entry.path -notmatch '^qtbase/src/(?:[A-Za-z0-9_.-]+/)*[A-Za-z0-9_.-]+$' -or
        $entry.path.Split('/') -contains '..' -or $entry.path.Split('/') -contains '.') {
        throw "Invalid Qt overlay entry: $($entry.path)"
    }
    $replacement = Join-Path (Join-Path $audit 'qt-modified-files') $entry.path
    $target = Join-Path $qt $entry.path
    $replacementHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $replacement).Hash
    $targetHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $target).Hash
    if ($replacementHash -ne $entry.used_sha256 -or
        $targetHash -notin @($entry.upstream_sha256, $entry.used_sha256)) {
        throw "Qt overlay checksum mismatch: $($entry.path)"
    }
    if ($targetHash -ne $entry.used_sha256) {
        [pscustomobject]@{ Replacement = $replacement; Target = $target; SHA256 = $replacementHash }
    }
})

foreach ($file in $files) {
    Copy-Item -LiteralPath $file.Replacement -Destination $file.Target
    if ((Get-FileHash -Algorithm SHA256 -LiteralPath $file.Target).Hash -ne $file.SHA256) {
        throw "Qt overlay copy verification failed: $($file.Target)"
    }
}
Write-Output "Qt source overlay verified ($($files.Count) files updated)."
