#!/usr/bin/env python3
"""Seam detector: a correct side band continues the native picture, so the pixel change across the seam
(x=54|55 and x=214|215) should look like any other column boundary. Score = rows changing across the seam
minus the median change across nearby boundaries. usage: seam_check.py DIR [top]"""
import sys, os
import numpy as np
from PIL import Image

d = sys.argv[1]; top = int(sys.argv[2]) if len(sys.argv) > 2 else 12
res = []
for f in sorted(os.listdir(d)):
    if not f.endswith('.png'): continue
    a = np.asarray(Image.open(os.path.join(d, f)).convert('RGB')).astype(np.int16)
    if a.shape[1] != 270: continue
    def chg(x):  # rows where column x-1 differs from column x (exclude HUD rows on the left seam? keep all)
        return int(np.any(a[:, x - 1] != a[:, x], axis=1).sum())
    for seam, near in ((55, [45, 48, 51, 58, 61, 64]), (215, [206, 209, 212, 218, 221, 224])):
        base = float(np.median([chg(x) for x in near]))
        s = chg(seam) - base
        res.append((s, f, seam, chg(seam), base))
res.sort(reverse=True)
for r in res[:top]: print('%5.0f %s seam=%d seamchg=%d base=%.0f' % r)
vals = np.array([r[0] for r in res])
print('frames', len(res) // 2, 'mean excess', round(float(vals.mean()), 2), 'n>40:', int((vals > 40).sum()))
