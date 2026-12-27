#!/usr/bin/env python3
"""Make preview-accent.png of Steventechno Sober or Retro Sober from its screenshot.png.

Usage: tools/make_accent_preview.py Steventechno-Sober "#rrggbb"   (the color the screenshot was taken in)
Needs Pillow and numpy. The welcome setup lays this picture over the screenshot
to show it in any color. It is in greys and pure red, like the artwork of the
skin (see SkinAccent in src/skin_color.h). The cover and the close button have
colors of their own, so they are left out and the screenshot shows through.
Run it again whenever the screenshot changes.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageColor

SKIN = Path(__file__).resolve().parent.parent / "skins" / sys.argv[1]
COVER = {"Steventechno-Sober": (13, 30, 130, 147), "Steventechno-Retro-Sober": (240, 31, 322, 113)}[sys.argv[1]]
OWN = [COVER, (736, 2, 772, 18)]  # cover and close button: left, top, right, bottom

accent = np.array(ImageColor.getrgb(sys.argv[2]), dtype=np.float64)
shot = np.asarray(Image.open(SKIN / "screenshot.png").convert("RGB"), dtype=np.float64)
# Each pixel is grey + share * accent. Solve the three channels for those two.
system = np.stack([np.ones(3), accent / 255], axis=1)
grey, share = np.linalg.lstsq(system, shot.reshape(-1, 3).T, rcond=None)[0]
share[share < 3] = 0
grey = np.where(share > 0, grey, shot.reshape(-1, 3).mean(axis=1))
low = np.clip(np.round(grey), 0, 255)
high = np.clip(np.round(grey + share), 0, 255)
out = np.stack([high, low, low, np.full_like(low, 255)], axis=1).astype(np.uint8).reshape(*shot.shape[:2], 4)
for left, top, right, bottom in OWN:
    out[top:bottom, left:right] = 0
Image.fromarray(out).save(SKIN / "preview-accent.png")
