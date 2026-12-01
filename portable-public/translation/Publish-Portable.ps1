[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Stage,
    [Parameter(Mandatory)][string]$RuntimeVersion,
    [string]$Dotnet = (Get-Command dotnet -CommandType Application | Select-Object -First 1 -ExpandProperty Source),
    [string]$RestoreConfigFile,
    [string]$WorkDirectory
)

$ErrorActionPreference = 'Stop'
$stageRoot = (Resolve-Path -LiteralPath $Stage).ProviderPath
if (!(Test-Path -LiteralPath (Join-Path $stageRoot 'bin\snow_shot.exe') -PathType Leaf)) {
    throw 'Stage must contain an existing portable Snow Shot package.'
}

if ([string]::IsNullOrWhiteSpace($WorkDirectory)) {
    $WorkDirectory = Join-Path ([IO.Path]::GetTempPath()) ('snowshot-translation-' + [Guid]::NewGuid().ToString('N'))
}
$build = [IO.Path]::GetFullPath($WorkDirectory)
$artifacts = Join-Path $build 'artifacts'
$publish = Join-Path $build 'publish'
$launcherName = 'SnowShot-翻譯版.exe'
$launcher = Join-Path $build $launcherName
New-Item -ItemType Directory -Force -Path $build, $artifacts, $publish | Out-Null

$restore = @()
if ($RestoreConfigFile) {
    $restore += "-p:RestoreConfigFile=$((Resolve-Path -LiteralPath $RestoreConfigFile).ProviderPath)"
}
& $Dotnet publish (Join-Path $PSScriptRoot 'Translation.csproj') -c Release -r win-x64 `
    --self-contained true "-p:RuntimeFrameworkVersion=$RuntimeVersion" `
    "-p:UseArtifactsOutput=true" "-p:ArtifactsPath=$artifacts" `
    "-p:PortableLauncherPath=$launcher" -o $publish @restore
if ($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $launcher -PathType Leaf)) {
    throw 'Unable to publish the portable translation launcher.'
}

foreach ($forbiddenDir in @('bin', 'obj')) {
    if (Test-Path -LiteralPath (Join-Path $PSScriptRoot $forbiddenDir)) {
        throw "Publish-Portable unexpectedly wrote into source directory: $forbiddenDir"
    }
}

$deps = Get-Content -LiteralPath (Join-Path $publish 'Translation.deps.json') -Raw | ConvertFrom-Json -AsHashtable
foreach ($framework in @('Microsoft.NETCore.App', 'Microsoft.AspNetCore.App')) {
    if (!$deps.libraries.ContainsKey("runtimepack.$framework.Runtime.win-x64/$RuntimeVersion")) {
        throw "Unexpected bundled runtime version for $framework."
    }
}
$sdkRoot = Split-Path -Parent (Resolve-Path -LiteralPath $Dotnet).ProviderPath
$moduleReferences = @{
    'hostfxr.dll' = "host\fxr\$RuntimeVersion\hostfxr.dll"
    'coreclr.dll' = "shared\Microsoft.NETCore.App\$RuntimeVersion\coreclr.dll"
    'Microsoft.AspNetCore.dll' = "shared\Microsoft.AspNetCore.App\$RuntimeVersion\Microsoft.AspNetCore.dll"
}
foreach ($module in $moduleReferences.Keys) {
    $bundled = Get-FileHash -LiteralPath (Join-Path $publish $module)
    $official = Get-FileHash -LiteralPath (Join-Path $sdkRoot $moduleReferences[$module])
    if ($bundled.Hash -ne $official.Hash) {
        throw "Bundled $module differs from the expected SDK runtime patch."
    }
}

$destination = Join-Path $stageRoot 'bin\translation'
New-Item -ItemType Directory -Path $destination -Force | Out-Null
Get-ChildItem -LiteralPath $publish -Force | Where-Object Name -ne 'Translation.exe' |
    Copy-Item -Destination $destination -Recurse -Force
Copy-Item -LiteralPath $launcher -Destination (Join-Path $stageRoot $launcherName) -Force
