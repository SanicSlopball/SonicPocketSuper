# r75 dense camera-reset trace — 2026-10-20

## Change

Added opt-in `CAMERAINSTRTRACE=1` tracing directly in `Machine::run_frame`, before `m_cpu->step()`. Unlike the older write-hook trace, this records every pre-instruction PC in the camera routine (`0x290F80..0x291220`), immediate caller (`0x23AEF0..0x23AF70`), and saved parent window (`0x237700..0x237790`). Each record includes opcode bytes, status/registers, stack words, camera bounds, player coordinates, and state flags. It is frame-bounded and hard-capped at 3,000 records.

## Reproduction

Wide run:

```sh
CAMERAINSTRTRACE=1 CAMERA_INSTR_START=2951 CAMERA_INSTR_END=2951 WIDE=1 \
  build-r75/spa-headless /mnt/data/sonic_resume/cartridge.ngc \
  tests/gameplay-route-transition.txt 2955 /mnt/data/sonic-r75-capture 2948:2953:1 \
  2>/mnt/data/sonic-r75-dense.log
```

Control run uses the same command with `WIDE=0` and a separate output/log directory.

## Findings

- The camera reset still occurs at frame 2951 with player X=2833, Y=238, state byte `0x6714=1`, flags byte `0x6713=1`, and layout pointer `0x002A3590` unchanged.
- The actual instruction trace confirms the reset instructions execute sequentially: `0x2910D7`, `0x2910DA`, `0x2910DD`, then `0x2910A4`, `0x2910A7`, `0x2910AA`, `0x2910AE`. Camera limits and camera X are zeroed by those stores.
- Both `WIDE=1` and `WIDE=0` runs enter the same camera-reset routine at the same frame and player/layout state. This means the reset is not sufficient evidence of a widescreen-only renderer bug; the current scripted route may be driving a shared gameplay/camera state path.
- The caller path differs slightly between the two runs: wide reaches the first reset through `0x23AF26 -> 0x23AF34`; normal reaches it through `0x23AF2C -> 0x23AF30 -> 0x23AF34`. Both then call the same reset sequence. This is a useful branch-level comparison but does not yet establish the branch's semantic purpose.
- No gameplay behavior was patched. The next step is to identify the branch and state predicates in the parent routine and correlate them with the earlier movement stall (first observed around frame 2947). Avoid bypassing camera reset until that path is understood.

## Verification

- Release build completed successfully.
- CTest: 15/15 passed.
- The trace is diagnostic only; a functional freeze fix is not claimed.
