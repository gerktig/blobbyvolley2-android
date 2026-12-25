#!/usr/bin/env python3
"""Converts images (jpg/png/...) to 800x600 24-bit BMP backgrounds for Blobby Volley and adds the net.

usage: convert_backgrounds.py SRC_DIR DST_DIR NET_OVERLAY.png
Images whose name contains "_net" already have a net and are not touched by the overlay."""
import os
import re
import sys
from PIL import Image

W, H = 800, 600
src, dst, overlay_path = sys.argv[1:4]
os.makedirs(dst, exist_ok=True)
overlay = Image.open(overlay_path).convert("RGBA")

count = 0
for fn in sorted(os.listdir(src)):
    stem, ext = os.path.splitext(fn)
    if ext.lower() not in (".jpg", ".jpeg", ".png", ".bmp", ".webp", ".gif"):
        continue
    im = Image.open(os.path.join(src, fn)).convert("RGB")
    # cover-crop to 4:3
    w, h = im.size
    target = W / H
    if w / h > target:
        nw = int(h * target)
        im = im.crop(((w - nw) // 2, 0, (w - nw) // 2 + nw, h))
    else:
        nh = int(w / target)
        im = im.crop((0, (h - nh) // 2, w, (h - nh) // 2 + nh))
    im = im.resize((W, H), Image.LANCZOS).convert("RGBA")
    if "_net" not in stem.lower():
        im.alpha_composite(overlay)
    name = re.sub(r"[^A-Za-z0-9_-]", "-", stem)
    im.convert("RGB").save(os.path.join(dst, name + ".bmp"), "BMP")
    count += 1
    print("background:", name)
print("converted", count, "backgrounds")
