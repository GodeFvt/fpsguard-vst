# FPSGuard Peak VST

Original VST2-compatible peak protection plugin for Equalizer APO.

The goal is the same workflow: load a DLL from `Plugins -> VST plugin` and control gunshot peaks with a threshold-style limiter.

## Build

```powershell
cd F:\GitHub\fpsguard-vst
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

## Install

```powershell
powershell -ExecutionPolicy Bypass -File .\install-to-apo.ps1
```

Then open Equalizer APO Configuration Editor:

1. Add `Plugins -> VST plugin`
2. Select `C:\Program Files\EqualizerAPO\VSTPlugins\FPSGuardPeak.dll`
3. Start with:
   - Threshold: about `-10 dB`
   - Protection: `80-90%`
   - Release: `45-70 ms`
   - Output: `0 dB`

Lower Threshold = gunshots get softer. If footsteps also become too flat, raise Threshold a bit or lower Protection.
