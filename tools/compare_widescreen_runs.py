#!/usr/bin/env python3
"""Compare paired headless captures with widescreen disabled/enabled.

This deliberately distinguishes shared game/scene failures from failures unique to
extended rendering. It reports facts only; it does not infer causality.
Requires Pillow (already used by check_gameplay_frames.py).
"""
from __future__ import annotations
import argparse
from pathlib import Path
from PIL import Image


def frame_map(directory: Path) -> dict[int, Path]:
    result = {}
    for path in directory.glob("f*.png"):
        try:
            frame = int(path.stem[1:])
        except ValueError:
            continue
        result[frame] = path
    return result


def metrics(path: Path) -> tuple[tuple[int, int], bool, int, float]:
    """Return dimensions, near-solid flag, nonblack count, and dominant ratio.

    Quantized histogram matching catches slight display fades/near-black frames
    that an exact RGB=(0,0,0) test misses. This remains a blankness heuristic,
    not a claim that a mostly uniform legitimate scene is incorrect.
    """
    from collections import Counter
    with Image.open(path) as im:
        rgb = im.convert("RGB")
        pixels = list(rgb.get_flattened_data())
        if not pixels:
            return rgb.size, True, 0, 1.0
        histogram = Counter((r >> 3, g >> 3, b >> 3) for r, g, b in pixels)
        _, dominant = histogram.most_common(1)[0]
        ratio = dominant / len(pixels)
        # Keep failure classification strict (all-black) to preserve the A/B
        # causal distinction; report dominant ratios as an additional heuristic.
        all_black = all(p == (0, 0, 0) for p in pixels)
        nonblack = sum(p != (0, 0, 0) for p in pixels)
        return rgb.size, all_black, nonblack, ratio


def compare(normal: Path, wide: Path) -> str:
    a, b = frame_map(normal), frame_map(wide)
    shared = sorted(a.keys() & b.keys())
    lines = [f"normal frames={len(a)} wide frames={len(b)} shared={len(shared)}"]
    if not shared:
        return "\n".join(lines + ["result: INCONCLUSIVE (no matching frame numbers)"])
    normal_blank, wide_blank, dimensions = [], [], []
    near_solid_details = []
    dominant_threshold = 0.995
    for frame in shared:
        size_a, blank_a, content_a, ratio_a = metrics(a[frame])
        size_b, blank_b, content_b, ratio_b = metrics(b[frame])
        if ratio_a >= dominant_threshold or ratio_b >= dominant_threshold:
            near_solid_details.append((frame, ratio_a, ratio_b))
        if blank_a: normal_blank.append(frame)
        if blank_b: wide_blank.append(frame)
        if size_a != size_b: dimensions.append((frame, size_a, size_b))
        if blank_a != blank_b:
            lines.append(f"blank mismatch frame={frame} normal={int(blank_a)} wide={int(blank_b)}")
    lines.append("normal all-black frames: " + (compress(normal_blank) if normal_blank else "none"))
    lines.append("wide all-black frames: " + (compress(wide_blank) if wide_blank else "none"))
    lines.append("dimension changes (frame normal_size wide_size): " + (repr(dimensions) if dimensions else "none"))
    lines.append(f"near-solid dominant ratios >= {dominant_threshold:.3f} (frame normal wide): " + (repr(near_solid_details) if near_solid_details else "none"))
    shared_blank = sorted(set(normal_blank) & set(wide_blank))
    unique_blank = sorted(set(wide_blank) - set(normal_blank))
    if shared_blank:
        lines.append("result: SHARED SCENE FAILURE PRESENT; compare frame timing and dimensions before attributing cause")
        if unique_blank:
            lines.append("note: some blank frames differ between runs; onset/offset timing is not identical")
    elif unique_blank:
        lines.append("result: WIDESCREEN-ONLY BLANK FRAMES PRESENT; investigate extended-rendering path")
    else:
        lines.append("result: NO MATCHING ALL-BLACK FAILURE DETECTED")
    return "\n".join(lines)


def compress(values: list[int]) -> str:
    if not values: return "none"
    runs, start, last = [], values[0], values[0]
    for value in values[1:]:
        if value == last + 1: last = value
        else:
            runs.append((start, last)); start = last = value
    runs.append((start, last))
    return ", ".join(str(a) if a == b else f"{a}-{b}" for a, b in runs)


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("normal", type=Path, help="WIDE unset capture directory")
    p.add_argument("wide", type=Path, help="WIDE=1 capture directory")
    args = p.parse_args()
    print(compare(args.normal, args.wide))
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
