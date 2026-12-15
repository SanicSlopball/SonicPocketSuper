#!/usr/bin/env python3
"""Correlate level-byte writes with the game's level-layout pointer initialization.

Consumes stderr from spa-headless with LEVELSTATETRACE=1. This is diagnostic
classification only: it identifies a level change paired with InitLevel's
layout pointer writes, not visual/tile continuity or successful stage completion.
"""
from __future__ import annotations
import re
import sys
from pathlib import Path

FIELD = re.compile(r"([A-Za-z][A-Za-z0-9_]*)=([0-9A-Fa-fx-]+)")


def parse_trace(text: str, window: int = 5) -> dict:
    records = []
    for line in text.splitlines():
        if not line.startswith("[level-state-write]"):
            continue
        row = {k: v for k, v in FIELD.findall(line)}
        try:
            row = {
                "frame": int(row["frame"]), "pc": int(row["pc"], 16),
                "addr": int(row["addr"], 16), "old": int(row["old"], 16),
                "new": int(row["new"], 16), "level": int(row["level"], 16),
                "layout": int(row["layout"], 16),
            }
        except (KeyError, ValueError):
            continue
        records.append(row)
    level_changes = [r for r in records if r["addr"] == 0x67D2 and r["old"] != r["new"]]
    layout_writes = [r for r in records if 0x508E <= r["addr"] <= 0x5091]
    transitions = []
    for change in level_changes:
        nearby = [r for r in layout_writes if abs(r["frame"] - change["frame"]) <= window]
        init_writes = [r for r in nearby if r["pc"] == 0x291837]
        ptrs = sorted({r["frame"] for r in init_writes})
        transitions.append({
            "frame": change["frame"], "pc": f"{change['pc']:06X}",
            "old_level": change["old"], "new_level": change["new"],
            "correlated_init_level": bool(init_writes),
            "layout_write_frames": ptrs,
            "classification": "level-change-plus-InitLevel" if init_writes else "level-byte-change-only",
        })
    return {"records": len(records), "level_changes": len(level_changes), "transitions": transitions}


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {Path(sys.argv[0]).name} TRACE_FILE", file=sys.stderr)
        return 2
    result = parse_trace(Path(sys.argv[1]).read_text(errors="replace"))
    print(f"level-state records: {result['records']}")
    print(f"level-byte changes: {result['level_changes']}")
    for t in result["transitions"]:
        frames = ",".join(map(str, t["layout_write_frames"])) or "none"
        print(f"frame={t['frame']} pc={t['pc']} level={t['old_level']:02X}->{t['new_level']:02X} "
              f"classification={t['classification']} layout_write_frames={frames}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
