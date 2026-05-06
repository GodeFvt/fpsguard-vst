$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$dll = Join-Path $root "dist\FPSGuardPeak.dll"
$targetDir = "C:\Program Files\EqualizerAPO\VSTPlugins"
$target = Join-Path $targetDir "FPSGuardPeak.dll"

if (-not (Test-Path $dll)) {
  & (Join-Path $root "build.ps1")
}

New-Item -ItemType Directory -Force -Path $targetDir | Out-Null
Copy-Item -LiteralPath $dll -Destination $target -Force
Write-Host "Installed $target"
Write-Host "Equalizer APO: Configuration Editor -> + -> Plugins -> VST plugin -> FPSGuardPeak.dll"
