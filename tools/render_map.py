#!/usr/bin/env python3
"""Render a level's full ROM map (both planes) with live VRAM tile patterns/palettes.
usage: render_map.py ROM VRAMDUMP LAYOUT_HEX OUT.png [planes=01]"""
import sys, struct
import numpy as np
from PIL import Image
rom = open(sys.argv[1], 'rb').read(); v = open(sys.argv[2], 'rb').read()[:0x4000]
L = int(sys.argv[3], 16); out = sys.argv[4]; planes = sys.argv[5] if len(sys.argv) > 5 else '01'
r16 = lambda a: struct.unpack_from('<H', rom, a - 0x200000)[0]
r32 = lambda a: struct.unpack_from('<I', rom, a - 0x200000)[0]
w, h = r16(L), r16(L + 2); tab = r32(L + 0x0E)
W, H = w * 32, h * 32
def pen_rgb(p):
    c = v[0x200 + p * 2] | (v[0x201 + p * 2] << 8)
    return ((c & 15) * 17, ((c >> 4) & 15) * 17, ((c >> 8) & 15) * 17)
bg = v[0x118]; bgpen = 0xf0 + ((bg & 7) if (bg & 0xc0) == 0x80 else 0)
img = np.zeros((H, W, 3), np.uint8); img[:, :] = pen_rgb(bgpen)
# tile cache: tile index -> 8x8 array of 0..3
tiles = []
for t in range(512):
    a = 0x2000 + t * 16; rows = []
    for r in range(8):
        d = v[a + r * 2] | (v[a + r * 2 + 1] << 8)
        rows.append([(d >> (14 - 2 * i)) & 3 for i in range(8)])
    tiles.append(np.array(rows, np.uint8))
order = [(1, 0x0A, 0x80), (0, 0x1A, 0x40)] if not (v[0x30] & 0x80) else [(0, 0x1A, 0x40), (1, 0x0A, 0x80)]
for plane, off, base in order:
    if str(plane) not in planes: continue
    mp = r32(L + off)
    pal = {}
    for by in range(h):
        for bx in range(w):
            bid = r16(mp + (by * w + bx) * 2)
            for ty in range(4):
                for tx in range(4):
                    wd = r16(tab + bid * 0x20 + (ty * 4 + tx) * 2)
                    t = tiles[wd & 0x1ff]
                    if wd & 0x8000: t = t[:, ::-1]
                    if wd & 0x4000: t = t[::-1, :]
                    pc = base + ((wd & 0x1e00) >> 7)
                    y0, x0 = (by * 4 + ty) * 8, (bx * 4 + tx) * 8
                    for c in (1, 2, 3):
                        if pc + c not in pal: pal[pc + c] = pen_rgb(pc + c)
                        m = t == c
                        if m.any(): img[y0:y0 + 8, x0:x0 + 8][m] = pal[pc + c]
Image.fromarray(img).save(out)
print(W, H)
