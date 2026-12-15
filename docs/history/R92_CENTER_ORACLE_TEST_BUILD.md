# Sonic Pocket Adventure — r92 Center-Oracle Test Build

## What this is

This is a Windows-ready source/test package based on the latest r91 workspace, with two launchers for controlled comparison:

- `Run-Widescreen-Center-Oracle-Test.bat`: sets `WIDECENTERORACLE=1` and `WIDENOCENTERREPAIR=1`. In this experiment, oracle-resolved map words are used for tiles through the native center as well as the widened side bands, and the separate blank/nonblank center repair is disabled so it does not confound the result.
- `Run-Widescreen-Standard.bat`: clears those two variables and launches the normal widescreen renderer for the baseline comparison.

Both launchers call the same compiled executable and accept the same ROM path. The experiment is intended to test whether reconstructing the center tile map from the ROM oracle affects the checkerboard/terrain corruption. It is **not yet a confirmed fix** and may cause other rendering differences.

## Build on Windows

1. Extract this ZIP to a short path, such as `C:\spa\r92`.
2. Open PowerShell in that folder.
3. Run:

   ```powershell
   powershell -ExecutionPolicy Bypass -File .\build-windows.ps1
   ```

   The existing script obtains SDL3 development files if needed and builds `build\Release\sonic-pocket.exe` with Visual Studio 2022 Build Tools.
4. Run `Run-Widescreen-Center-Oracle-Test.bat` and `Run-Widescreen-Standard.bat` with the same `cartridge.ngc` ROM. You can drag the ROM onto each launcher, or start a launcher and enter its path.
5. In both modes, reproduce the same section where the checkerboard expands. Note whether terrain, rings, and the added side regions differ. If possible, record the same 10–15 seconds from each mode.

## Validation performed in this environment

- Rebuilt source target `spa-headless` from the corresponding current source workspace.
- CTest: 15/15 passed.
- This environment did **not** produce a Windows GUI executable, so the packaged Windows build script must be run on the user's Windows system. No claim is made that the visual issue is fixed.

## Important notes

- The ROM is not bundled; use your existing `cartridge.ngc`.
- This is a test candidate, not the production widescreen build. Keep a copy of the prior build.
- The A/B is most useful if the same route, ROM, display scaling, and window size are used in both runs.
