[CmdletBinding()]
param([switch]$OnDemand,[switch]$Wait)
$ErrorActionPreference='Stop'
$exe=Join-Path $PSScriptRoot 'bin\DesktopZonesNative.exe'
if(!(Test-Path -LiteralPath $exe -PathType Leaf)){throw 'Run build.ps1 before launching.'}
$data=Join-Path $env:LOCALAPPDATA 'DesktopZonesNative\data'
[void](New-Item -ItemType Directory -Path $data -Force)
$assets=Join-Path $PSScriptRoot 'examples\default.tsv'
$state=Join-Path $data 'state.tsv'
$icons=Join-Path $data 'icon-cache.tsv'
$signal=Join-Path $data 'desktop.log'
$mode=if($OnDemand){'on-demand'}else{'live-restore'}
$arguments=('"{0}" "{1}" "{2}" "{3}" {4}' -f $assets,$state,$icons,$signal,$mode)
$p=Start-Process -FilePath $exe -ArgumentList $arguments -WorkingDirectory $PSScriptRoot -WindowStyle Hidden -PassThru
if($Wait){$p.WaitForExit();exit $p.ExitCode}
