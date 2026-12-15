# r74 camera reset parent-call trace — 2026-10-19

## Change

Expanded the opt-in `CAMERAPCTRACE=1` instruction sampler to include the saved parent callsite window `0x237700..0x237790`, in addition to the camera routine (`0x290F80..0x291220`) and the immediate caller (`0x23AEF0..0x23AF70`). This follows the saved stack value `0x0023774D` seen during the frame-2951 reset. The probe remains observational, frame-bounded, and inactive unless explicitly enabled.

## Current confirmed evidence

- Frame 2951: player at X=2833, Y=238; state byte `0x6714=1`; flags byte `0x6713=1`; level layout pointer unchanged at `0x002A3590`.
- The camera reset path is entered from `0x23AF34` into `0x2910D7`, then from `0x23AF3E` into `0x2910A4`.
- The stack contains `0x0023774D` as a saved parent return/callsite value, motivating the additional trace window.
- The black-scene symptom has also been observed in normal mode; it is not yet established as exclusively widescreen-related.
- No camera reset was bypassed. Doing so before determining the caller's condition risks breaking legitimate camera lifecycle behavior.

## Verification

- Release build completed successfully.
- CTest: 14/14 passed.
- The new parent window has been added to the bounded trace filter. A fresh frame-2951 capture is still needed to inspect its branch predicate; no functional fix is claimed in this checkpoint.
