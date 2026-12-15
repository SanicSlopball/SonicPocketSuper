# Native collision caller trace — 2026-10-17

This note records the next layer of the disassembly audit after the byte-classification and scan-step helpers. It is descriptive and does not claim a complete native collision solver.

## Horizontal movement (`sub_39B508`, `0x39B508`)

- The routine calls `sub_39B4C8` and `CalcPlrMoveSpd`, then selects a collision direction from the player angle/flags.
- In the `E == 0x40` and `E == 0x80` branches, it computes a candidate vertical coordinate (`BC += word_6688`) and tests horizontal collision with `BGCollChk2_10` first. If that returns `HL == 0`, it tries `BGCollChk1_10`.
- A nonzero `HL` is added to player X (`(XIZ+12h)`), vertical speed `(XIZ+11h)` is cleared, and returned surface/angle byte `E` is stored in `(XIZ+10h)`.
- If neither mask scan resolves the movement, the routine invokes the directional hitbox fallback (`sub_39B99A`) and applies its returned `HL` only if nonzero.

## Vertical collision pair wrappers

- `sub_39B62B` (`0x39B62B`) checks `BGCollChk4` at two X sample positions. It retains the larger correction (`HL`) and its paired `E` result.
- `sub_39B664` (`0x39B664`) similarly checks `BGCollChk3` at two X sample positions, retaining the smaller correction.
- The callers compare `HL` values and may return the result from one of the two samples. This two-probe selection policy is not equivalent to taking an arbitrary first hit.

## Hitbox fallback helpers

- `sub_39BEBF` checks hitboxes with bit 3 set, tests the candidate coordinate against the hitbox extents, and returns a correction in `HL` with `E = 0xC0`.
- `sub_39BF02` checks bit 2 and returns a correction with `E = 0x40`.
- `sub_39BF45` checks bit 1 and returns a correction with `E = 0x80`.
- `sub_39BF88` checks bit 0 and selects the hitbox callback/pointer in `XIY`; it returns a correction and clears `E`.
- Each helper returns `HL = 0` when no enabled hitbox qualifies. Hitbox checks are separate from tile-mask byte scans and should remain separate in a native port.

## Consequences for implementation

1. A scan hit is not the final movement response: callers apply the signed correction to X or Y, may clear velocity, and may update the surface/angle byte.
2. Two-probe wrappers select between candidate corrections; a future native implementation must preserve the compare polarity and paired `E` value.
3. Mask-scan misses can fall back to hitboxes. Treating a `0x7f` byte as an ordinary positive collision would bypass the original sentinel path.
4. The current `native_collision.h` helpers remain low-level classification, mask lookup, and step descriptors. They are not wired into player motion, and vertical-flip transformation remains unverified.

## Source anchors

Checked against `SonicPocketAdventure_disasm+tools/disassembly/spa.asm`: `sub_39B508`, `sub_39B62B`, `sub_39B664`, `sub_39BEBF`, `sub_39BF02`, `sub_39BF45`, `sub_39BF88`, `GetCollDataPtr`, and `BGCollChk1..4`.
