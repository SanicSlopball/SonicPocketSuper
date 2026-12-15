# r94 — Native-Center Restore Candidate and Loop Diagnostics

**Date:** 2026-10-20  
**Status:** Safer diagnostic candidate; the center-corruption path is corrected in the default launcher, but full loop/object acceptance remains outstanding.  
**Package:** source-only ZIP; the legal ROM and a Windows/SDL executable are not included.

## Confirmed change

The r93 `Run-Widescreen-Standard.bat` had been setting `WIDENOCENTERCOPY=1`, which exposed the experimental extended renderer across the original 160-pixel viewport. This bypassed the renderer's existing invariant that the native 160x152 framebuffer is copied back into the center of the 270x152 widescreen output.

r94 changes the standard launcher to explicitly clear `WIDENOCENTERCOPY` and `WIDEPATTERNHISTORY`. The old raw-center behavior is now available only through `Run-Widescreen-Raw-Center-Diagnostic.bat`. The center-oracle launcher remains explicitly diagnostic and clears the unrelated pattern-history experiment so A/B runs stay isolated.

This is a real configuration/render-path correction: standard play should preserve the original central picture instead of letting the experimental widened map selection alter it. It is not a claim that the side bands are now fully correct.

## Controlled test results

All comparisons used the same supplied ROM and `tests/gameplay-route-realplay.txt`, with `WIDE=1`, `LEVEL_FORCE=1`, and the Super Sonic test activation. The screenshots are deterministic headless captures, not a replacement for the user's manual Windows/SDL route.

- **CTest: 16/16 passed**, including a new `widescreen_launcher_defaults` regression test that asserts ordinary launch clears raw-center mode and keeps the raw-center/oracle options explicit.
- **Frames 1750–2250:** 20 sampled raw-vs-center-preserved comparisons. A total of **4,786 pixels** differed; all differences were in the native center (x=55..214). Side-band difference count was **0**, as intended by the center-copy boundary.
- **Frames 2400–2700:** 12 sampled comparisons. A total of **1,285 pixels** differed in the native center; side-band difference count was **0**.
- At frame 2225, the center-preserved image retains the native game's vertical ring stack; raw-center mode suppresses those ring pixels and leaves fragments near the player. This supports keeping the native center authoritative, but does not establish correct placement of every ring/object in the side extension.

See `docs/R94_CENTER_RESTORE_AB_F02225.png` for the same-frame center-preserved/raw-center A/B image (nearest-neighbor enlarged).

## Pattern-history hypothesis: investigated, not promoted

The ROM-backed trace shows that for selected plane-0 map words using pattern IDs `0x001` and `0x002`, the complete map word can match the saved world-cell history while the live graphics bytes differ. This is consistent with mutable/reused tile-pattern slots, but can also interact with animation timing.

An opt-in experiment (`WIDEPATTERNHISTORY=1`) uses cached pattern pixels **only** when the exact history word matches the selected side map word. On the 12-frame sample from 2400–2700 it changed 890 pixels across four frames. Visual review was mixed: some ring-like patterns changed, and one frame gained an extra ring-shaped strip. Therefore the option is disabled by default and cleared by the launchers. Do not treat this experiment as the fix.

## What remains unresolved

1. Loop/curved-terrain tile continuity in the expanded side regions needs validation after the center-restore correction.
2. Ring/object positioning outside the original center may still be offset or incomplete. The center copy preserves native placement only inside the original viewport.
3. The latest user video was not replayed through a Windows/SDL executable built from this package. This Linux environment produced and tested the headless target only.

## Windows retest

1. Extract the ZIP and supply a legally obtained `cartridge.ngc`.
2. Build using `powershell -ExecutionPolicy Bypass -File .\build-windows.ps1`.
3. Run `Run-Widescreen-Standard.bat` with that ROM and replay the same loop segment.
4. Do **not** use `Run-Widescreen-Raw-Center-Diagnostic.bat` to judge normal gameplay. Use it only to reproduce/compare the experimental center corruption.
5. Record whether the center band is gone, then separately check the loop edges, ring stacks, spikes, and monitors against the previous capture.

The acceptance target is an improvement in the exact manually played loop segment without regressions to the preserved 160-pixel center. The work is not considered complete until that comparison passes.
