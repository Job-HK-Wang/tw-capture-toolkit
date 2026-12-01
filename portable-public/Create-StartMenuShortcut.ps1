[CmdletBinding()]
param([string]$PortableDirectory = $PSScriptRoot)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $PortableDirectory).ProviderPath
# Use the translation launcher as the shortcut target so both translation services start.
$launcherName = 'SnowShot-' + [char]0x7ffb + [char]0x8b6f + [char]0x7248 + '.exe'
$launcher = Join-Path $root $launcherName
$icon = Join-Path $root 'bin\snow_shot.exe'
if (!(Test-Path -LiteralPath $launcher -PathType Leaf) -or
    !(Test-Path -LiteralPath $icon -PathType Leaf)) {
    throw 'Point -PortableDirectory to the extracted TW Capture Toolkit portable folder.'
}

$programs = [Environment]::GetFolderPath([Environment+SpecialFolder]::Programs)
if ([string]::IsNullOrWhiteSpace($programs)) {
    throw 'Windows could not locate the current user Start menu Programs folder.'
}
$path = Join-Path $programs 'TW Capture Toolkit.lnk'
$shell = New-Object -ComObject WScript.Shell
$shortcut = $shell.CreateShortcut($path)
$shortcut.TargetPath = $launcher
$shortcut.WorkingDirectory = $root
$shortcut.IconLocation = "$icon,0"
$shortcut.Description = 'Launch TW Capture Toolkit'
$shortcut.Save()
Get-Item -LiteralPath $path
