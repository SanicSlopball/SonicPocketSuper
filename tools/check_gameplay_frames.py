#!/usr/bin/env python3
"""Flag obviously blank frames in a headless gameplay screenshot capture.

This is a guardrail, not a gameplay oracle: it detects near-solid black frames
and near-solid single-color frames, but cannot decide whether a scene is correct.
"""
from __future__ import annotations
import argparse
from pathlib import Path
import sys


def inspect(path: Path, dominant_threshold: float = 0.995) -> tuple[bool, str]:
    try:
        from PIL import Image
    except ImportError:
        return False, "Pillow is required (python -m pip install Pillow)"
    try:
        with Image.open(path) as image:
            rgb = image.convert("RGB")
            pixels = list(rgb.get_flattened_data())
    except Exception as exc:
        return False, f"cannot read image: {exc}"
    if not pixels:
        return False, "empty image"
    # Quantize only for the histogram to keep memory bounded on larger captures.
    from collections import Counter
    quantized = Counter((r >> 3, g >> 3, b >> 3) for r, g, b in pixels)
    color, count = quantized.most_common(1)[0]
    ratio = count / len(pixels)
    if ratio >= dominant_threshold:
        if max(color) <= 1:
            return True, f"near-solid black frame ({ratio:.3%} dominant pixels)"
        return True, f"near-solid frame, dominant 5-bit RGB={color} ({ratio:.3%})"
    return False, f"image has {len(quantized)} quantized colors; dominant={ratio:.3%}"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("paths", nargs="+", type=Path, help="PNG screenshots or directories containing PNGs")
    parser.add_argument("--threshold", type=float, default=0.995, help="dominant-color fraction, default 0.995")
    args = parser.parse_args()
    files = []
    for path in args.paths:
        files.extend(sorted(path.glob("*.png")) if path.is_dir() else [path])
    if not files:
        print("no PNG files found", file=sys.stderr)
        return 2
    flagged_paths = []
    for path in files:
        is_blank, detail = inspect(path, args.threshold)
        print(f"{'FLAG' if is_blank else 'OK  '} {path}: {detail}")
        if is_blank:
            flagged_paths.append(path)
    # Report contiguous numbered captures as runs. This makes scene-loss
    # regressions easier to triage than a list of unrelated image warnings.
    numbered = []
    for path in flagged_paths:
        match = __import__("re").search(r"(\d+)(?=\.[^.]+$)", path.name)
        if match:
            numbered.append((path.parent, int(match.group(1))))
    runs = []
    for parent, frame in sorted(numbered):
        if runs and runs[-1][0] == parent and frame == runs[-1][2] + 1:
            runs[-1] = (parent, runs[-1][1], frame, runs[-1][3] + 1)
        else:
            runs.append((parent, frame, frame, 1))
    for parent, first, last, count in runs:
        print(f"BLANK_RUN directory={parent} frames={first}-{last} count={count}")
    print(f"checked {len(files)} frame(s); flagged {len(flagged_paths)}")
    return 1 if flagged_paths else 0

if __name__ == "__main__":
    raise SystemExit(main())
