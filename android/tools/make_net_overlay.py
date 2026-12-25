#!/usr/bin/env python3
"""Renders the net (pole + net shadow mesh) as a transparent 800x600 overlay.

Blobby Volley has no net sprite: the net is part of every background image. The game physics uses
a pole at x=400 (radius 7, top sphere centre at y=284) down to the floor and redraws the strip
x=393..407, y>=300 of the background above the shadows. This overlay is composited onto
backgrounds that were made without a net."""
import sys
from PIL import Image, ImageDraw
import numpy as np

S = 6                       # supersampling
W, H = 800, 600
out = sys.argv[1] if len(sys.argv) > 1 else "net_overlay.png"

big = Image.new("RGBA", (W * S, H * S), (0, 0, 0, 0))
d = ImageDraw.Draw(big)

def P(x, y):
    return (x * S, y * S)

# --- net shadow mesh on the ground (decoration, like in the stock backgrounds) ---
tl, tr, br, bl = (408, 402), (446, 400), (516, 574), (408, 597)
def lerp(a, b, t):
    return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)
d.polygon([P(*tl), P(*tr), P(*br), P(*bl)], fill=(0, 0, 0, 38))
cols, rows = 9, 22
for i in range(1, cols):
    t = i / cols
    d.line([P(*lerp(tl, tr, t)), P(*lerp(bl, br, t))], fill=(10, 10, 10, 120), width=max(1, S // 3))
for j in range(1, rows):
    t = j / rows
    d.line([P(*lerp(tl, bl, t)), P(*lerp(tr, br, t))], fill=(10, 10, 10, 120), width=max(1, S // 3))
d.line([P(*tl), P(*tr), P(*br), P(*bl), P(*tl)], fill=(0, 0, 0, 170), width=S)

# --- the pole: shaded cylinder with a round cap ---
x0, x1, top, bottom = 393, 407, 277, 600
pole = np.zeros(((bottom - top) * S, (x1 - x0) * S, 4), dtype=np.uint8)
w = pole.shape[1]
t = (np.arange(w) + 0.5) / w                         # 0..1 across the pole
shade = 0.38 + 0.62 * np.sin(np.pi * t) ** 0.8        # dark edges, bright middle
shade += 0.28 * np.exp(-((t - 0.32) / 0.09) ** 2)     # specular highlight
shade = np.clip(shade, 0, 1)
base = np.array([232, 236, 244], dtype=float)         # silver with a slight blue tint
for c in range(3):
    pole[:, :, c] = (base[c] * shade)[None, :].astype(np.uint8)
pole[:, :, 3] = 255
pole_img = Image.fromarray(pole, "RGBA")
big.alpha_composite(pole_img, (x0 * S, top * S))

# round cap: circle centred (400, 284) radius 7, same shading
cap = Image.new("RGBA", (14 * S, 14 * S), (0, 0, 0, 0))
cd = ImageDraw.Draw(cap)
cd.ellipse([0, 0, 14 * S - 1, 14 * S - 1], fill=(255, 255, 255, 255))
capmask = np.array(cap)[:, :, 3]
yy, xx = np.mgrid[0:14 * S, 0:14 * S]
tx = (xx + 0.5) / (14 * S)
ty = (yy + 0.5) / (14 * S)
sh = 0.38 + 0.62 * np.sin(np.pi * tx) ** 0.8 + 0.28 * np.exp(-((tx - 0.32) / 0.09) ** 2) + 0.25 * np.exp(-((ty - 0.3) / 0.15) ** 2)
sh = np.clip(sh, 0, 1)
capimg = np.zeros((14 * S, 14 * S, 4), dtype=np.uint8)
for c in range(3):
    capimg[:, :, c] = (base[c] * sh).astype(np.uint8)
capimg[:, :, 3] = capmask
big.alpha_composite(Image.fromarray(capimg, "RGBA"), (393 * S, 277 * S))

# thin dark outline on both sides of the pole for contrast against any background
od = ImageDraw.Draw(big)
od.line([P(393, 284), P(393, 600)], fill=(30, 30, 40, 200), width=S // 2)
od.line([P(407, 284), P(407, 600)], fill=(30, 30, 40, 200), width=S // 2)

big.resize((W, H), Image.LANCZOS).save(out)
print("wrote", out)
