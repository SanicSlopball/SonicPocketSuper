#!/usr/bin/env python3
"""Correlate a detected blank-frame run with headless state and transition logs.

This is diagnostic only: it reports temporal correlation and never asserts causality.
"""
from __future__ import annotations
import argparse
import csv
import re
from pathlib import Path


def load_state(path: Path) -> dict[int, dict[str, str]]:
    with path.open(newline="", encoding="utf-8") as stream:
        return {int(row["frame"]): row for row in csv.DictReader(stream) if row.get("frame", "").isdigit()}


def parse_trace(text: str) -> list[tuple[int, str]]:
    events = []
    for line in text.splitlines():
        match = re.search(r"TRANSITION (?:camera-reset|layout|gate) frame=(\d+)", line)
        if match:
            events.append((int(match.group(1)), line.strip()))
    return events


def analyze(first: int, last: int, states: dict[int, dict[str, str]], trace: str, radius: int = 5) -> str:
    lines = [f"blank-frame window: {first}-{last} ({last-first+1} frames)"]
    near = sorted((frame, row) for frame, row in states.items() if first-radius <= frame <= last+radius)
    if not near:
        lines.append("state telemetry: no samples in the requested window")
    else:
        for frame, row in near:
            lines.append("state frame={frame} x={x} y={y} speed={ground_speed} xvel={xvel} yvel={yvel} active={active} hang={hang}".format(
                frame=frame, x=row.get("x", "?"), y=row.get("y", "?"),
                ground_speed=row.get("ground_speed", "?"), xvel=row.get("xvel", "?"),
                yvel=row.get("yvel", "?"), active=row.get("active", "?"), hang=row.get("hang", "?")))
    events = [(frame, line) for frame, line in parse_trace(trace) if first-radius <= frame <= last+radius]
    if events:
        lines.extend("trace " + line for _, line in events)
    else:
        lines.append("transition trace: no camera-reset/layout/gate event near blank window")
    lines.append("interpretation: temporal correlation only; inspect the owning code path before attributing cause")
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("first", type=int, help="first blank frame")
    parser.add_argument("last", type=int, help="last blank frame")
    parser.add_argument("state_csv", type=Path)
    parser.add_argument("transition_log", type=Path)
    args = parser.parse_args()
    if args.first < 0 or args.last < args.first:
        parser.error("frame window must be nonnegative and ordered")
    print(analyze(args.first, args.last, load_state(args.state_csv), args.transition_log.read_text(encoding="utf-8", errors="replace")))
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
