# Sonic Pocket Adventure — r93 Visible Center-Oracle Diagnostic

## Status

**Diagnostic only; not a release build and not a completed widescreen fix.** This package corrects the A/B harness so the `WIDECENTERORACLE` experiment is actually visible in the renderer, adds read-only trace switches used to investigate loop/cave artifacts, and documents the latest ROM-backed test results.

## What changed

- `src/apps/sonic_pocket.cpp`: `WIDENOCENTERCOPY=1` bypasses restoration of the native 160-pixel center so an experimental center render can be inspected. With the variable unset, ordinary behavior remains on the standard compositor path.
- `Run-Widescreen-Standard.bat`: launches standard-history settings with raw extended rendering visible for diagnostics.
- `Run-Widescreen-Center-Oracle-Test.bat`: enables the experimental center oracle and exposes its raw output for a real A/B comparison.
- `src/ngpc/k2ge.cpp` and `src/apps/headless.cpp`: environment-gated diagnostic traces for scroll changes, selected ROM/live map words, tile-pattern bytes/hashes and the active sprite table. These do not change gameplay unless the corresponding trace environment variables are set.

## Reproduction on Windows

1. Build on Windows with `powershell -ExecutionPolicy Bypass -File .\build-windows.ps1`.
2. Start the same ROM with `Run-Widescreen-Standard.bat` and `Run-Widescreen-Center-Oracle-Test.bat` in separate runs.
3. Reproduce the same loop/curved-terrain interval and compare terrain continuity first, then the apparent ring/object graphics.
4. Treat the raw-center images as diagnostic: they are not identical to the normal release presentation path. Leave `WIDENOCENTERCOPY` unset in ordinary builds.

## Verified results in this environment

- **CTest: 14/14 passed** on 2026-10-20, after adding the diagnostics. This covers existing geometry, renderer, gameplay-state and headless analyzer tests; it does not certify the Windows SDL GUI or prove the loop defect is fixed.
- **Center-oracle A/B was previously masked by the native-center copy.** With the copy bypassed, the deterministic loop-route images differ in selected frames, but the differences do not consistently repair loop geometry or ring/object alignment. Pixel-difference counts for standard raw-center versus center-oracle at frames 2300/2350/2400/2450/2500/2550/2600/2650/2700/2750 were **111 / 0 / 523 / 2045 / 2253 / 118 / 102 / 258 / 273 / 157**. In the frame-2500 comparison, the oracle introduces a conspicuous vertical column of ring-like graphics near the curved terrain. Treat this as a negative result for promoting the center-oracle policy as the fix, not as a measured improvement.
- **Loop layer isolation:** in the captured deterministic route at frames 2600/2650, the ring-shaped marks remain when the K2GE sprite pass is hidden and disappear when plane 0 is hidden. For these marks, the immediate drawing source is therefore plane 0 tilemap rendering, not simply the ordinary sprite draw pass. This finding applies to the diagnostic route/sample; it does not establish that every misplaced ring/object in the user recording has the same cause.
- **Frame-2600 map trace:** at world cells `(394,25)` through `(396,25)`, live physical ring-buffer words `0495`, `1455`, `94f7` disagree with the ROM map, which returns blank `1e00`; the matching cached history also records blank `1e00`. The selected renderer word is correctly the blank ROM word, so stale words in these cells are rejected. The same sequence at `(426,25)` through `(428,25)` agrees with the ROM map (`0495`, `1455`, `94f7`) and must not be blanket-erased. For two of those later cells the historical pattern snapshot is missing, so the correct source of the pattern graphics remains a point to investigate.
- **Scroll-trace finding:** the route's logged scroll-register changes clustered at lines 158–162 (the end of the 160-line frame), with no observed mid-frame scanline scroll writes. A per-scanline register-change explanation is not supported by this capture.
- **Frame alignment caveat:** a native-width and widescreen run at the same emulated frame count do not necessarily occupy the same point in the level because the widened hooks change camera/object traversal. Those equal-frame screenshots are not valid direct visual A/B evidence by themselves.

## Current diagnosis and next target

The current evidence does **not** justify a global camera offset or indiscriminately blanking nonzero tile IDs. At least some visible loop-area marks are produced on plane 0; stale map-ring contents can be identified and rejected; and a nonblank ROM-mapped sequence elsewhere is legitimate. The next useful investigation is to determine the intended pattern data for oracle-selected side cells whose world-map entry is valid but whose captured pattern history is absent or out of date, then separately verify object world coordinates in a paired Windows gameplay run.

## Limitations

The Windows SDL GUI has not been built or live-tested in this Linux environment. This is a reproducible diagnostic/source handoff, not a claim that the loop, tile-art selection or object placement is fixed. The ROM is not included in the source package; supply your own legally obtained `cartridge.ngc` when building/testing.
