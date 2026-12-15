# r97: never-written tile-ring cell repair (fixes loops / cut-off waterfalls in widescreen)

Root cause (verified): in widescreen scenes the game's tile streaming leaves some *visible* plane-ring cells never written (word 0x0000; the game's own blank is 0x1e00/0x1d1c). Example: plane 0 map (304-305, 52-53) is `1e01 1e02 / 1e03 1e04` in the original 4:3 game but `0000` in wide mode (loop chamfer corner pieces). Missing cells showed as the loop "stair + hanging post", an open loop side, and waterfalls cut off at the side band.

Fix: `k2ge::repair_visible_ring()` (called at line 0 of each frame, widescreen scenes only, oracle calibrated and >=900 permille): any visible ring cell that is exactly 0x0000 and whose ROM-map word is nonzero is filled with the ROM word. Cells the game wrote are never touched. Disable with env `WIDENORINGREPAIR=1`.

Evidence (headless, RUNRIGHT realplay route, frames 1400-3400 step 4): 230/501 frames change; checked before/after at frames 2140, 1476, 1488, 1664, 1844, 2004, 3204, 3344 - loops complete, waterfalls complete, no new artefacts seen. ~200 cell repairs in 3400 frames. 16/16 CTests pass; normal 4:3 mode unaffected (extended rendering off).
Not verified: Windows play; other zones; levels 8/12-14 stay native (extended off, so no repair).

## r98 additions
- Side-band fix for runtime-painted content: when the ROM map is blank for a side tile but the renderer previously saw that exact world cell written non-blank by the game (e.g. waterfalls on plane 0, which the game paints at runtime), use the observed word instead of the ROM blank. Fixes the vertical gap inside waterfalls at the left/right band (verified frame 1564). Disable: `WIDENOBLANKHISTORY=1`.
- Finding about the loop "post": tile patterns 1..4 (used by cells `1e01..1e04`) are an ANIMATED set that cycles through 4 art phases every ~8 frames in BOTH 4:3 and wide mode (phases: vertical bar, bar+slope, arc/diagonal, short bar). The vertical-bar phases are what looks like a "hanging post"; they appear in the original 4:3 game too. At frame 2404 the ring words match the ROM map exactly (1000/1000), so that case is not a streaming gap. Compare with `--no-widescreen` before treating it as a defect.
- Do NOT fill game-written blank cells in VRAM: the game reads them (trajectory changed in an experiment).
- New diagnostics: WIDEWINDUMP=frame, PATLOG, PATDUMP, RINGDUMP, TILEBLOCK/TILEPLANE, OAMDUMP, WIDEHIDEPLANE.
