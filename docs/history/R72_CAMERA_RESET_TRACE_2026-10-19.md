# r72 camera-reset trace — 2026-10-19

## Change
Added opt-in `CAMERAWRITETRACE=1` instrumentation in `Machine::write_byte`. It logs writes to camera X (`0x506c`) and camera limits (`0x507a..0x507d`) with the executing ROM PC, old/new byte values, current camera/limits, player position, level byte, and layout pointer. Frame bounds are configurable via `CAMERA_TRACE_START` and `CAMERA_TRACE_END` (defaults 2940–2960); the probe is bounded to 512 writes and has no gameplay effect when disabled.

## Reproduction

```sh
CAMERAWRITETRACE=1 CAMERA_TRACE_START=2938 CAMERA_TRACE_END=2958 WIDE=1 \
  build-r69/spa-headless cartridge.ngc tests/gameplay-route-transition.txt \
  3000 /tmp/r72-camera 2938:2958:1 2>/tmp/r72-camera-writes.log
```

## Finding
The first observed reset is not inferred from frame-end samples. The game executes:

- PC `0x2910DA`: writes camera end-limit bytes at `0x507C`/`0x507D` to zero.
- PC `0x2910DD`: writes camera start-limit bytes at `0x507A`/`0x507B` to zero.
- PC `0x2910A7`: writes camera X bytes at `0x506C`/`0x506D` to zero.

All happen in frame 2951 while the level layout pointer remains `0x002A3590`, level byte remains `0`, and player position remains X=2833, Y=238. Before these writes, camera X is 2785 and limits are 119:6121. The subsequent normal camera update at PC `0x291189` writes zero camera values because the camera state has already been reset.

This is stronger evidence than the prior frame-sampled trace: the immediate cause of the camera discontinuity is code executing at `0x2910DA`, `0x2910DD`, and `0x2910A7`. It does not yet identify why control reaches this code path or whether the writes are a normal camera teardown due to an upstream player/scene state. Do not patch these writes until the caller and branch condition are traced.

## Verification

- Release incremental build: passed.
- CTest: 15/15 passed.
- The new probe is opt-in, bounded, and observational.

## Next investigation
Trace control flow into the code around `0x2910A7–0x2910DD`, identify its caller and branch predicate, and correlate the triggering state with the player action/flags. Separately keep the 33 plane-0 tile mismatches and object descriptor visibility as open workstreams.
