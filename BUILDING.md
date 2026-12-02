# Building Commander for LE1

Use Windows x64, Visual Studio or Build Tools with the x64 C++ toolset, PowerShell, and the Windows SDK with `fxc.exe`.

1. Check out [LExSDKv2](https://github.com/llamathings/LExSDKv2) separately. Point `-Sdk` at the directory containing `Src` and `External`.
2. Check out [Universal Dynamic Stats at commit b9b1d09](https://github.com/GliOcchi/UniversalDynamicStats/tree/b9b1d09113e20c26138ff5221e2366814d99ba7a) for the shared F11 menu. Point `-MenuSource` at the root of that checkout.
3. Run the build from this repository.

```powershell
./Build.ps1 -Sdk 'C:/deps/LExSDKv2' -MenuSource 'C:/deps/UniversalDynamicStats'
```

The build compiles the shared menu and writes `Build/CommanderYourPresenceHasBeenRequested.asi`. It runs the campaign, settings and HUD tests.

## Source layout

- `Source/Plugin.cpp` reads the live campaign, tracks the current Normandy visit and connects the alerts to the HUD.
- `Source/Topics.hpp` and `Source/WheelData.inc` contain the recognized dialogue conditions.
- `Source/Hud.cpp` and `Source/NativeTextFormat.hpp` draw alerts with the game's interaction label.
- `Source/ToastStack.hpp` handles the position and timing of the on-screen alerts.
- `Dependencies/AmbientDialogue/` contains the shared palette and LE1 loader compatibility helpers.
