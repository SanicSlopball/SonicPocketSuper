#!/usr/bin/env python3
"""Summarize focused [collision-instr] traces without inferring collision correctness."""
from __future__ import annotations
import json
import re
import sys
from collections import defaultdict
from pathlib import Path

RECORD = re.compile(r"\[collision-instr\]\s+(.*)")
FIELD = re.compile(r"([A-Za-z_][A-Za-z0-9_]*)=([^\s]+)")

def number(value: str | None) -> int | None:
    if value is None:
        return None
    try:
        return int(value, 16 if value.lower().startswith("0x") or re.search(r"[a-f]", value, re.I) else 10)
    except ValueError:
        return None

def signed16(value: int | None) -> int | None:
    if value is None:
        return None
    value &= 0xffff
    return value - 0x10000 if value & 0x8000 else value

def analyze(source: str) -> dict:
    rows = []
    for line in source.splitlines():
        match = RECORD.search(line)
        if not match:
            continue
        raw = dict(FIELD.findall(match.group(1)))
        row = {k: number(v) for k, v in raw.items()}
        row["pc"] = raw.get("pc", "").upper().removeprefix("0X")
        if row.get("frame") is not None:
            rows.append(row)
    by_frame = defaultdict(list)
    for row in rows:
        by_frame[row["frame"]].append(row)
    frames = []
    for frame, entries in sorted(by_frame.items()):
        returns = [{"pc": e["pc"], "x": e.get("X"), "y": e.get("Y"),
                    "hl_raw": e.get("HL", 0) & 0xffff,
                    "hl_signed": signed16(e.get("HL"))}
                   for e in entries if e["pc"] == "39C072"]
        corrections = [{"pc": e["pc"], "x": e.get("X"), "y": e.get("Y"),
                        "correction_raw": e.get("IX", 0) & 0xffff,
                        "correction_signed": signed16(e.get("IX")),
                        "gs": signed16(e.get("GS")), "xv": signed16(e.get("XV"))}
                       for e in entries if e["pc"] == "39B72C"]
        if returns or corrections:
            frames.append({"frame": frame, "helper_return_samples": returns,
                           "position_correction_samples": corrections})
    return {"records": len(rows), "unique_frames": len(by_frame), "frames": frames,
            "interpretation_limit": "This reports register snapshots only; it does not prove the collision response is incorrect."}

def main() -> int:
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", nargs="?", help="trace file; stdin if omitted")
    args = parser.parse_args()
    source = Path(args.trace).read_text(encoding="utf-8", errors="replace") if args.trace else sys.stdin.read()
    print(json.dumps(analyze(source), indent=2))
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
