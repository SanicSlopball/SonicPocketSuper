#!/usr/bin/env python3
"""Summarize opt-in [player-state-write] emulator traces.

The analyzer is intentionally read-only: it parses trace text and reports
stationary world-position runs and the instruction PCs that write X/Y fields.
It does not infer that a stationary run is a bug or modify gameplay state.
"""
from __future__ import annotations

import re
from collections import defaultdict
from typing import Any

_RECORD = re.compile(r"\[player-state-write\]\s+(.*)")
_FIELD = re.compile(r"([A-Za-z_][A-Za-z0-9_]*)=([^\s]+)")
_POSITION_ADDRS = {"671A", "671B", "671C", "671D", "671E", "671F"}


def _number(value: str) -> int | None:
    try:
        return int(value, 16 if re.search(r"[A-Fa-f]", value) or value.startswith("0x") else 10)
    except (TypeError, ValueError):
        return None


def _parse(trace: str) -> list[dict[str, Any]]:
    records: list[dict[str, Any]] = []
    for line in trace.splitlines():
        match = _RECORD.search(line)
        if not match:
            continue
        raw = dict(_FIELD.findall(match.group(1)))
        frame = _number(raw.get("frame", ""))
        pc = raw.get("pc", "").upper().removeprefix("0X")
        addr = raw.get("addr", "").upper().removeprefix("0X")
        x, y = _number(raw.get("X", "")), _number(raw.get("Y", ""))
        if frame is None:
            continue
        records.append({"frame": frame, "pc": pc, "addr": addr, "x": x, "y": y})
    return records


def analyze(trace: str) -> dict[str, Any]:
    """Return compact frame summaries and stationary position runs."""
    records = _parse(trace)
    by_frame: dict[int, list[dict[str, Any]]] = defaultdict(list)
    for record in records:
        by_frame[record["frame"]].append(record)

    frame_summary = []
    positions: dict[int, tuple[int, int]] = {}
    for frame in sorted(by_frame):
        entries = by_frame[frame]
        position_pcs = sorted({e["pc"] for e in entries if e["addr"] in _POSITION_ADDRS})
        valid_pos = next(((e["x"], e["y"]) for e in reversed(entries)
                          if e["x"] is not None and e["y"] is not None), None)
        if valid_pos is not None:
            positions[frame] = valid_pos
        frame_summary.append({"frame": frame, "position_write_pcs": position_pcs,
                              "x": valid_pos[0] if valid_pos else None,
                              "y": valid_pos[1] if valid_pos else None,
                              "writes": len(entries)})

    # A run consists of consecutive sampled frames at an identical X/Y.
    stationary_runs = []
    run_frames: list[int] = []
    run_pos: tuple[int, int] | None = None
    previous_frame: int | None = None
    for frame in sorted(positions):
        pos = positions[frame]
        if run_frames and frame == previous_frame + 1 and pos == run_pos:
            run_frames.append(frame)
        else:
            if len(run_frames) >= 2 and run_pos is not None:
                stationary_runs.append({"start": run_frames[0], "end": run_frames[-1],
                                        "x": run_pos[0], "y": run_pos[1], "samples": len(run_frames)})
            run_frames, run_pos = [frame], pos
        previous_frame = frame
    if len(run_frames) >= 2 and run_pos is not None:
        stationary_runs.append({"start": run_frames[0], "end": run_frames[-1],
                                "x": run_pos[0], "y": run_pos[1], "samples": len(run_frames)})

    return {"frames": len(records), "unique_frames": len(by_frame),
            "stationary_runs": stationary_runs, "frame_summary": frame_summary}


def main() -> int:
    import argparse
    import json
    import sys
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", nargs="?", help="trace file; stdin when omitted")
    args = parser.parse_args()
    if args.trace:
        with open(args.trace, "r", encoding="utf-8", errors="replace") as stream:
            source = stream.read()
    else:
        source = sys.stdin.read()
    print(json.dumps(analyze(source), indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
