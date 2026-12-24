#!/usr/bin/env python3
"""Draw the artwork of the Steventechno Bento skin.

Usage: tools/make_bento_skin.py [output folder]
Needs Pillow. Everything is original; nothing is copied from Winamp's Bento.
Change the colors below and run it again to restyle the skin. The matching
text and list colors are in skins/Steventechno-Bento/skin.xml.
"""
import math
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
SKIN = ROOT / "skins" / "Steventechno-Bento"
OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else SKIN / "images"
FONT = SKIN / "fonts" / "Oxanium-Bold.ttf"
S = 4  # drawn larger, then scaled down for smooth edges

PINK = (255, 62, 165)
MAGENTA = (200, 40, 220)
VIOLET = (124, 77, 255)
CYAN = (45, 226, 255)
FACE = (43, 24, 70)
FACE_HOVER = (64, 34, 102)
FACE_DOWN = (28, 14, 48)
EDGE = (92, 58, 140)
TEXT = (232, 222, 250)
DIM = (160, 140, 196)


def mix(a, b, t):
    return tuple(round(x + (y - x) * t) for x, y in zip(a, b))


def ramp(stops, t):
    t = min(max(t, 0), 1) * (len(stops) - 1)
    i = min(int(t), len(stops) - 2)
    return mix(stops[i], stops[i + 1], t - i)


def canvas(w, h):
    return Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))


def gradient(w, h, stops, vertical=False):
    n = h if vertical else w
    line = Image.new("RGBA", (1, n) if vertical else (n, 1))
    for i in range(n):
        line.putpixel((0, i) if vertical else (i, 0), ramp(stops, i / max(1, n - 1)) + (255,))
    return line.resize((w, h))


def save(img, name):
    size = (img.width // S, img.height // S)
    img.resize(size, Image.LANCZOS).save(OUT / f"{name}.png")


def plate(w, h, state, radius):
    """Button body for one of: normal, hover, down, active."""
    img = canvas(w, h)
    top, bottom, edge = {
        "normal": (mix(FACE, (255, 255, 255), .07), FACE, EDGE),
        "hover": (mix(FACE_HOVER, (255, 255, 255), .10), FACE_HOVER, PINK),
        "down": (FACE_DOWN, FACE_DOWN, CYAN),
        "active": (mix(MAGENTA, FACE, .45), mix(VIOLET, FACE, .55), PINK),
    }[state]
    mask = Image.new("L", img.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, w * S - 1, h * S - 1), radius * S, fill=255)
    img.paste(gradient(w * S, h * S, [top, bottom], True), (0, 0), mask)
    ImageDraw.Draw(img).rounded_rectangle((S // 2, S // 2, w * S - 1 - S // 2, h * S - 1 - S // 2),
                                          radius * S, outline=edge + (255,), width=S)
    return img


def poly(d, cx, cy, points, color):
    d.polygon([((cx + x) * S, (cy + y) * S) for x, y in points], fill=color)


def box(d, cx, cy, x0, y0, x1, y1, color):
    d.rectangle(((cx + x0) * S, (cy + y0) * S, (cx + x1) * S - 1, (cy + y1) * S - 1), fill=color)


def line(d, cx, cy, points, color, width=1.6):
    d.line([((cx + x) * S, (cy + y) * S) for x, y in points], fill=color, width=round(width * S), joint="curve")


def glyph(d, name, cx, cy, c):
    if name == "play":
        poly(d, cx, cy, [(-4, -6), (6, 0), (-4, 6)], c)
    elif name == "pause":
        box(d, cx, cy, -5, -6, -1.5, 6, c)
        box(d, cx, cy, 1.5, -6, 5, 6, c)
    elif name == "stop":
        box(d, cx, cy, -5, -5, 5, 5, c)
    elif name in ("prev", "next"):
        s = -1 if name == "prev" else 1
        poly(d, cx, cy, [(-5 * s, -5), (2 * s, 0), (-5 * s, 5)], c)
        box(d, cx, cy, min(3 * s, 5 * s), -5, max(3 * s, 5 * s), 5, c)
    elif name == "eject":
        poly(d, cx, cy, [(-6, 1), (0, -6), (6, 1)], c)
        box(d, cx, cy, -6, 3, 6, 5, c)
    elif name == "shuffle":
        line(d, cx, cy, [(-7, -4), (-3, -4), (3, 4), (6, 4)], c)
        line(d, cx, cy, [(-7, 4), (-3, 4), (3, -4), (6, -4)], c)
        poly(d, cx, cy, [(5, -7), (9, -4), (5, -1)], c)
        poly(d, cx, cy, [(5, 1), (9, 4), (5, 7)], c)
    elif name in ("repeat", "repeat1"):
        line(d, cx, cy, [(4, -4), (-7, -4), (-7, 2)], c)
        line(d, cx, cy, [(-4, 4), (7, 4), (7, -2)], c)
        poly(d, cx, cy, [(3, -7), (7, -4), (3, -1)], c)
        poly(d, cx, cy, [(-3, 1), (-7, 4), (-3, 7)], c)
        if name == "repeat1":
            box(d, cx, cy, -.8, -2, .8, 2.4, c)
    elif name == "speaker":
        poly(d, cx, cy, [(-7, -2.5), (-4, -2.5), (0, -6), (0, 6), (-4, 2.5), (-7, 2.5)], c)
        for r in (4, 7):
            d.arc(((cx - r + 1) * S, (cy - r) * S, (cx + r + 1) * S, (cy + r) * S), -45, 45, fill=c, width=round(1.5 * S))
    elif name == "close":
        line(d, cx, cy, [(-3.5, -3.5), (3.5, 3.5)], c)
        line(d, cx, cy, [(-3.5, 3.5), (3.5, -3.5)], c)
    elif name == "minimize":
        box(d, cx, cy, -4, 2, 4, 3.6, c)
    elif name == "maximize":
        d.rectangle(((cx - 4) * S, (cy - 4) * S, (cx + 4) * S, (cy + 4) * S), outline=c, width=round(1.4 * S))
    elif name == "menu":
        poly(d, cx, cy, [(2, -7), (-5, 1), (-1, 1), (-2, 7), (5, -1), (1, -1)], c)


def icon_button(name, w, h, icons=None, radius=5, toggle=False, colors=None):
    states = {"normal": TEXT, "hover": (255, 255, 255), "down": CYAN}
    if toggle:
        states["active"] = (255, 255, 255)
    for state, color in states.items():
        img = plate(w, h, state, radius)
        glyph(ImageDraw.Draw(img), icons or name, w / 2, h / 2, color + (255,))
        save(img, f"{name}-{state}")


def text_button(name, label, w, h, size=11, toggle=False, radius=4):
    font = ImageFont.truetype(str(FONT), size * S)
    states = {"normal": DIM, "hover": (255, 255, 255), "down": CYAN}
    if toggle:
        states["active"] = (255, 255, 255)
    for state, color in states.items():
        img = plate(w, h, state, radius)
        ImageDraw.Draw(img).text((w * S / 2, h * S / 2), label, font=font, fill=color + (255,), anchor="mm")
        save(img, f"{name}-{state}")


def tab(name, label, w, h):
    font = ImageFont.truetype(str(FONT), 12 * S)
    for state in ("normal", "hover", "down", "active"):
        img = canvas(w, h)
        d = ImageDraw.Draw(img)
        lit = state in ("active", "down")
        if lit or state == "hover":
            mask = Image.new("L", img.size, 0)
            ImageDraw.Draw(mask).rounded_rectangle((0, 0, w * S - 1, (h + 8) * S), 6 * S, fill=255)
            body = [(58, 28, 92), (24, 12, 42)] if lit else [(38, 20, 62), (24, 12, 42)]
            img.paste(gradient(w * S, h * S, body, True), (0, 0), mask)
        if lit:
            img.paste(gradient((w - 12) * S, 2 * S, [PINK, VIOLET, CYAN]), (6 * S, 0))
        color = (255, 255, 255) if lit or state == "hover" else DIM
        d.text((w * S / 2, h * S / 2 + S / 2), label, font=font, fill=color + (255,), anchor="mm")
        save(img, f"tab-{name}-{state}")


def thumb(name, w, h):
    for state, ring in (("normal", PINK), ("hover", (255, 150, 210)), ("down", CYAN)):
        img = canvas(w, h)
        d = ImageDraw.Draw(img)
        d.rounded_rectangle((S, S, (w - 1) * S, (h - 1) * S), min(w, h) * S / 2, fill=(250, 244, 255, 255),
                            outline=ring + (255,), width=2 * S)
        save(img, f"{name}-{state}")


def tracks():
    gradient(512, 4, [VIOLET, MAGENTA, PINK]).save(OUT / "seek-fill.png")
    gradient(128, 4, [VIOLET, CYAN]).save(OUT / "volume-fill.png")
    gradient(6, 160, [PINK, MAGENTA, VIOLET, CYAN], True).save(OUT / "eq-fill.png")


def no_cover():
    """A neon sun over a grid, shown when a song has no picture."""
    n = 120
    img = gradient(n * S, n * S, [(16, 8, 34), (52, 18, 84), (120, 30, 120)], True)
    glow = Image.new("RGBA", img.size, (0, 0, 0, 0))
    ImageDraw.Draw(glow).ellipse((24 * S, 18 * S, 96 * S, 90 * S), fill=PINK + (150,))
    small = glow.resize((n, n)).filter(ImageFilter.GaussianBlur(9)).resize(img.size)
    img.alpha_composite(small)
    sun = gradient(64 * S, 64 * S, [(255, 214, 120), PINK, MAGENTA], True)
    mask = Image.new("L", sun.size, 0)
    d = ImageDraw.Draw(mask)
    d.ellipse((0, 0, 64 * S - 1, 64 * S - 1), fill=255)
    for i, y in enumerate((34, 41, 48, 55)):
        d.rectangle((0, y * S, 64 * S, (y + 1.4 + i * .6) * S), fill=0)
    img.paste(sun, (28 * S, 22 * S), mask)
    d = ImageDraw.Draw(img)
    horizon = 84
    d.rectangle((0, horizon * S, n * S, n * S), fill=(14, 7, 30, 255))
    for i in range(7):
        y = horizon + 36 * (i / 6) ** 1.8
        d.line((0, y * S, n * S, y * S), fill=mix(VIOLET, CYAN, i / 6) + (255,), width=S)
    for i in range(-9, 10):
        d.line(((60 + i * 7) * S, horizon * S, (60 + i * 26) * S, n * S), fill=VIOLET + (255,), width=S)
    save(img, "no-cover")


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for name in ("prev", "pause", "stop", "next"):
        icon_button(name, 38, 30)
    icon_button("play", 46, 30)
    icon_button("eject", 34, 26)
    icon_button("shuffle", 38, 26, toggle=True)
    icon_button("repeat", 38, 26, toggle=True)
    one = plate(38, 26, "active", 5)
    glyph(ImageDraw.Draw(one), "repeat1", 19, 13, (255, 255, 255, 255))
    save(one, "repeat-one")
    icon_button("mute", 26, 22, icons="speaker")
    for name in ("minimize", "maximize", "close"):
        icon_button(name, 24, 18, radius=4)
    icon_button("menu", 24, 18, radius=4)
    tab("library", "LIBRARY", 88, 26)
    tab("visualizer", "VISUALIZER", 104, 26)
    tab("equalizer", "EQUALIZER", 100, 26)
    for name in ("add", "rem", "sel", "misc", "list"):
        text_button("pl-" + name, name.upper(), 44, 20, 10)
    text_button("eq-on", "ON", 48, 22, toggle=True)
    text_button("eq-auto", "AUTO", 54, 22, toggle=True)
    text_button("eq-presets", "PRESETS", 78, 22)
    text_button("eq-reset", "RESET", 64, 22)
    text_button("milkdrop", "OPEN MILKDROP", 124, 22)
    thumb("seek-thumb", 14, 14)
    thumb("volume-thumb", 12, 12)
    thumb("eq-thumb", 18, 12)
    tracks()
    no_cover()


if __name__ == "__main__":
    main()
