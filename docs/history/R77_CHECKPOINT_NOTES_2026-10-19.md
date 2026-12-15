# r77 checkpoint notes — 2026-10-19

This is a source and handoff checkpoint, not a verified gameplay-fix release. The current environment does not contain the ROM at the previously referenced path, and there is no existing compiled headless executable in this tree. Therefore no fresh build/runtime test is claimed here.

The most important correction is that the two r75 dense logs (`sonic-r75-dense.log` and `sonic-r75-normal-dense.log`) are byte-for-byte identical. They cannot establish normal-versus-wide differences. The next developer must capture fresh runs with explicit mode provenance and verify log hashes before comparing them.

The bounded camera probes remain opt-in. Do not bypass camera reset until the parent branch predicate and game-state reason are understood.
