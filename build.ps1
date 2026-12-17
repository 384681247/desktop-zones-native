[CmdletBinding()]
param([string]$Zig='zig')
$ErrorActionPreference='Stop'
$compiler=(Get-Command $Zig -CommandType Application -ErrorAction Stop).Source
$outDir=Join-Path $PSScriptRoot 'bin'
[void](New-Item -ItemType Directory -Path $outDir -Force)
$out=Join-Path $outDir 'DesktopZonesNative.exe'
$code=Join-Path $PSScriptRoot 'src\DesktopZonesNative.c'
& $compiler cc -target x86_64-windows-gnu -Oz -s -municode '-Wl,--subsystem,windows' $code -lgdi32 -luser32 -lole32 -o $out
if($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $out -PathType Leaf)){throw 'Build failed.'}
Write-Output $out
