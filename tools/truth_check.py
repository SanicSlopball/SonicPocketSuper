#!/usr/bin/env python3
"""Compare side bands of presented frames with a full ROM-map render (ground truth for static scenery).
Locates each frame by template-matching the native window (below the HUD) in the map render.
usage: truth_check.py MAP.png FRAMEDIR [top] -> prints worst frames (% of band pixels differing)."""
import sys, os, cv2, numpy as np
mp = cv2.imread(sys.argv[1]); d = sys.argv[2]; top = int(sys.argv[3]) if len(sys.argv) > 3 else 10
H, W = mp.shape[:2]; res = []
for f in sorted(os.listdir(d)):
    if not f.endswith('.png'): continue
    im = cv2.imread(os.path.join(d, f))
    if im is None or im.shape[1] != 270: continue
    tpl = im[48:148, 80:200]
    r = cv2.matchTemplate(mp, tpl, cv2.TM_SQDIFF_NORMED); mn, _, loc, _ = cv2.minMaxLoc(r)
    if mn > 0.15: continue  # could not locate (fade, card, heavy sprite cover)
    x0, y0 = loc[0] - 80, loc[1] - 48
    if x0 < 0 or y0 < 0 or x0 + 270 > W or y0 + 152 > H: continue
    ref = mp[y0:y0 + 152, x0:x0 + 270]
    diff = np.abs(im.astype(np.int16) - ref.astype(np.int16)).sum(axis=2) > 90
    nat = diff[40:, 60:210].mean()            # native reference level (sprites, dynamic tiles)
    band = np.concatenate([diff[:, :55], diff[:, 215:]], 1).mean()
    res.append((band - nat, band, nat, f, x0, y0))
res.sort(reverse=True)
for r in res[:top]: print('%.3f band=%.3f native=%.3f %s at (%d,%d)' % r)
a = np.array([r[0] for r in res]) if res else np.zeros(1)
print('located', len(res), 'mean excess %.4f' % a.mean(), 'frames excess>0.05:', int((a > 0.05).sum()))
