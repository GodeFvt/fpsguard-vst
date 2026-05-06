$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$tools = Join-Path $root "tools"
$dist = Join-Path $root "dist"
$tccDir = Join-Path $tools "tcc"
$tccExe = Join-Path $tccDir "tcc.exe"
$zipPath = Join-Path $tools "tcc-win64.zip"
$url = "https://download-mirror.savannah.gnu.org/releases/tinycc/tcc-0.9.26-win64-bin.zip"

New-Item -ItemType Directory -Force -Path $tools, $dist | Out-Null

if (-not (Test-Path $tccExe)) {
  Write-Host "Downloading TinyCC win64 portable compiler..."
  curl.exe -L --fail --retry 3 --connect-timeout 20 $url -o $zipPath
  tar.exe -xf $zipPath -C $tools
}

$src = Join-Path $root "src\fpsguard_vst.c"
$out = Join-Path $dist "FPSGuardPeak.dll"

& $tccExe -shared -o $out $src -luser32

Write-Host "Built $out"
Write-Host "Copy this DLL to C:\Program Files\EqualizerAPO\VSTPlugins or run install-to-apo.ps1."
