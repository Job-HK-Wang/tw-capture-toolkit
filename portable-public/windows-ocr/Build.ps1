param([string]$OutputPath = (Join-Path $PSScriptRoot 'WindowsOcr.exe'))
$ErrorActionPreference = 'Stop'
$OutputPath = [IO.Path]::GetFullPath($OutputPath)
New-Item -ItemType Directory -Force -Path (Split-Path -Parent $OutputPath) | Out-Null
$refs = Join-Path (${env:ProgramFiles(x86)}) 'Reference Assemblies\Microsoft\Framework\.NETFramework\v4.8'
$runtime = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319'
$dotnet = Join-Path $env:ProgramFiles 'dotnet'
$sdk = Get-ChildItem -LiteralPath (Join-Path $dotnet 'sdk') -Directory |
    Where-Object { $_.Name -as [version] } | Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1
$kits = Join-Path (${env:ProgramFiles(x86)}) 'Windows Kits\10\UnionMetadata'
$metadata = Get-ChildItem -LiteralPath $kits -Directory |
    Where-Object { $_.Name -as [version] } | Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1
$references = @(
    "$refs\mscorlib.dll", "$refs\System.dll", "$refs\System.Core.dll", "$refs\Facades\System.Runtime.dll",
    "$refs\Facades\System.Runtime.InteropServices.WindowsRuntime.dll", "$runtime\System.Runtime.WindowsRuntime.dll",
    (Join-Path $metadata.FullName 'Windows.winmd')
) | ForEach-Object { "/reference:$_" }
Push-Location -LiteralPath $PSScriptRoot
try {
    & (Join-Path $dotnet 'dotnet.exe') (Join-Path $sdk.FullName 'Roslyn\bincore\csc.dll') /nologo /noconfig /nostdlib+ /deterministic+ /optimize+ /platform:x64 /target:exe "/out:$OutputPath" @references Protocol.cs WindowsRecognition.cs Paragraphs.cs Worker.cs
    if ($LASTEXITCODE) { throw 'Windows OCR adapter build failed.' }
} finally { Pop-Location }
