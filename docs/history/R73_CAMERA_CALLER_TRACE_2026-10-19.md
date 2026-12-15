# r73 camera-reset caller trace — 2026-10-19

## New probe

Added opt-in `CAMERAPCTRACE=1` instrumentation to `Machine::run_frame`. It records instruction PCs in the camera routine (`0x290F80..0x291220`) and the caller region (`0x23AEF0..0x23AF70`) during a bounded frame interval. It includes opcode bytes, registers, stack pointer, key player state, camera state, and a bounded transition record with stack words. It is observational and inactive unless explicitly enabled.

## Reproduction

```sh
CAMERAPCTRACE=1 CAMERA_PC_START=2951 CAMERA_PC_END=2951 WIDE=1 \
  build-trace/spa-headless cartridge.ngc tests/gameplay-route-transition.txt \
  2952 /tmp/r73-camera 2951:2951:1 2>/tmp/r73-camera-caller.log
```

## Findings

At frame 2951, the trace captures two distinct entries into the camera reset block:

- `0x23AF34 -> 0x2910D7`, with SP `0x6BF4`, stack word at SP `0x0029111C`, and the next saved word `0x0023AF34`.
- `0x23AF3E -> 0x2910A4`, with SP `0x6BF4`, stack word at SP `0x002910D7`, and the next saved word `0x0023AF3E`.

The instruction trace in the caller region shows PCs `0x23AF1A`, `0x23AF20`, `0x23AF26`, `0x23AF34`, `0x23AF3E`, `0x23AF42`, `0x23AF4B`, and `0x23AF5B`. At `0x23AF34`, the first three bytes read as `DC A4 DC`; at `0x23AF3E`, they read as `1D 88 E4`. The current checkpoint does not contain the original `spa.asm` disassembly, so these opcodes have not been assigned mnemonic semantics here.

Both entries occur while Sonic is stationary at X=2833/Y=238, state byte `0x6714=0x01`, flags byte `0x6713=0x01`, and the level layout pointer remains `0x002A3590`. The reset still executes at `0x2910DA`, `0x2910DD`, and `0x2910A7`.

## Interpretation / next step

The caller-side path is now localized to the `0x23AF1A..0x23AF5B` region, and saved stack values corroborate the nested camera-routine returns. This does **not** yet prove which branch predicate chooses the reset path or whether it is a legitimate camera lifecycle action. No reset instruction was patched. Next, obtain/restore the matching disassembly or add a short trace around the routine's branch inputs and callsite, then compare a healthy control run at the same route point.

## Verification

- Release `spa-headless` build: passed.
- Full Release build including tests: passed.
- CTest: **15/15 passed**.
- Targeted reproduction reached frame 2951 and emitted caller + camera reset traces.
