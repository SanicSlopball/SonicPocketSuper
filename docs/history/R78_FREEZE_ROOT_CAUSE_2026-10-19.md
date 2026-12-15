# R78 — "Freeze" root cause (verified)
Tests run on the r77 tree + cartridge.ngc (md5 6123e8a7...), normal and wide.
- headless route parser split only on TAB; space-separated routes (gameplay-route-transition.txt) were
  misparsed -> no input -> title idle -> attract demo (0x23B054) -> demo timeout sets state 0x23AF16
  (LoadSegaScreen, writer PC 0x23B0BF, frame 2950) -> camera/limits zeroed, objects killed, black fade-in.
  This is normal game behaviour, not a port bug. Build 204 behaves identically on the same file.
- `WIDE=0` counted as wide (getenv != nullptr) -> r75 "wide"/"normal" logs identical.
Fixes: whitespace-tolerant route parser; WIDE=0/empty = off. New opt-in probes: JOYTRACE, PCHISTORY, STATEPTRTRACE.
After fix: both modes pass frame 2950, layout 002a3590 -> 002b472e (act transition), ctest 15/15.
