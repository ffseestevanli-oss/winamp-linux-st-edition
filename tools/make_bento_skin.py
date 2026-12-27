#!/usr/bin/env python3
"""Draw the artwork of the four skins: Steventechno Party and Sober, Retro Party and Retro Sober.

Usage: tools/make_bento_skin.py
Needs Pillow. Everything is original; nothing is copied from Winamp's Bento.
Change the colors below and run it again to restyle the skins. The matching
text and list colors are in the skin.xml of each skin.
"""
import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT  # set for each skin in main()
FONT = ROOT / "skins" / "Steventechno-Party" / "fonts" / "SteventechnoDisplay-Bold.ttf"
S = 4  # drawn larger, then scaled down for smooth edges

PINK = (255, 77, 148)
MAGENTA = (255, 79, 216)
RED = (255, 59, 92)
CYAN = (47, 202, 246)
PLUM = (63, 14, 54)
NIGHT = (12, 12, 22)
TEXT = (255, 255, 255)
DIM = (226, 196, 224)
# Sober is drawn in greys and pure red. The player swaps the red for the color
# that was chosen, see SkinAccent in src/skin_color.h.
KEY = (255, 0, 0)
CALM = False  # while Retro Sober is drawn
RAINBOW = [(255, 73, 83), (255, 150, 34), (255, 208, 65), (99, 249, 127), (59, 246, 157),
           (48, 205, 238), (87, 151, 255), (132, 100, 255), (204, 85, 233), MAGENTA]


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
    # For screens with small pixels, see getSharpBitmap in src/modern_skin.h
    img.resize((size[0] * 2, size[1] * 2), Image.LANCZOS).save(OUT / f"{name}@2x.png")


def glow(w, h, color, strength):
    """Light that rises from the bottom edge, as on Windows 7 taskbar buttons."""
    n = Image.new("L", (w, h), 0)
    ImageDraw.Draw(n).ellipse((-w * .1, h * .62, w * 1.1, h * 1.7), fill=round(255 * strength))
    n = n.filter(ImageFilter.GaussianBlur(h * .16)).resize((w * S, h * S), Image.BICUBIC)
    lit = Image.new("RGBA", n.size, color + (0,))
    lit.putalpha(n)
    return lit


def glass(w, h, top, bottom, light, strength):
    """Aero glass: a bright upper half, a hard edge in the middle, light below."""
    white = (255, 255, 255)
    half = h * S // 2
    img = Image.new("RGBA", (w * S, h * S))
    img.paste(gradient(w * S, half, [mix(top, white, .34), mix(top, white, .13)], True), (0, 0))
    img.paste(gradient(w * S, h * S - half, [bottom, mix(bottom, top, .55)], True), (0, half))
    img.alpha_composite(glow(w, h, light, strength))
    return img


def plate(w, h, state, radius, tint=None):
    """Button body for one of: normal, hover, down, active."""
    tint = tint or MAGENTA
    if CALM and state == "normal":
        tint = grey(150)
    top, bottom, edge, strength = {
        "normal": (mix(PLUM, tint, .22), mix(NIGHT, PLUM, .75), mix(PLUM, tint, .62), .38),
        "hover": (mix(PLUM, tint, .48), mix(PLUM, tint, .16), mix(tint, (255, 255, 255), .25), .95),
        "down": (mix(NIGHT, PLUM, .6), NIGHT, tint, .75),
        "active": (mix(PLUM, tint, .85), mix(PLUM, tint, .55), mix(tint, (255, 255, 255), .45), .9),
    }[state]
    if CALM and state == "active":  # dark enough for a white sign in the lightest color
        top, bottom, strength = mix(PLUM, tint, .4), mix(PLUM, tint, .22), .35
    img = canvas(w, h)
    mask = Image.new("L", img.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, w * S - 1, h * S - 1), radius * S, fill=255)
    img.paste(glass(w, h, top, bottom, tint, strength), (0, 0), mask)
    rim = Image.new("RGBA", img.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(rim)
    if state != "down":  # the thin inner highlight of a glass button
        d.rounded_rectangle((S, S, w * S - 1 - S, h * S - 1 - S), (radius - 1) * S,
                            outline=(255, 255, 255, 64), width=S)
    d.rounded_rectangle((0, 0, w * S - 1, h * S - 1), radius * S, outline=edge + (255,), width=S)
    img.alpha_composite(rim)
    return img


def flat_caption_button(name, w, h, left_cut=0, right_cut=0, sober=False, icon=None):
    """Minimize, maximize and close as one flat strip (Party)."""
    icon = icon or name
    for state in ("normal", "hover", "down"):
        shape = [(0, 0), (w, 0), (w, h - right_cut), (w - right_cut, h), (left_cut, h), (0, h - left_cut)]
        if icon == "close":
            face = {"normal": RED, "hover": (255, 104, 130), "down": (190, 30, 62)}[state]
            img = canvas(w, h)
            ImageDraw.Draw(img).polygon([(x * S, y * S) for x, y in shape], fill=face + (255,))
        else:
            face = {"normal": (50, 18, 46, 215), "hover": (150, 40, 122, 235), "down": (24, 10, 26, 235)}[state]
            edge = {"normal": (42, 36, 56), "hover": MAGENTA, "down": MAGENTA}[state]
            if sober:
                face = {"normal": (44, 44, 44, 215), "hover": (92, 92, 92, 235), "down": (24, 24, 24, 235)}[state]
                edge = {"normal": (30, 30, 30), "hover": KEY, "down": KEY}[state]
            img = canvas(w, h)
            d = ImageDraw.Draw(img)
            points = [(x * S, y * S) for x, y in shape]
            d.polygon(points, fill=face)
            d.line([(min(max(x, .5), w - .5) * S, min(max(y, .5), h - .5) * S) for x, y in shape + shape[:1]],
                   fill=edge + (255,), width=S)
        d = ImageDraw.Draw(img)
        cx, cy = w / 2, h / 2
        white = (255, 255, 255, 255)
        soft = ((214, 214, 214, 255) if sober else (208, 200, 222, 255)) if state == "normal" else white
        if icon == "close":
            line(d, cx, cy, [(-4.5, -4.5), (4.5, 4.5)], white, 2)
            line(d, cx, cy, [(-4.5, 4.5), (4.5, -4.5)], white, 2)
        elif icon == "maximize":
            x, y = round(cx) - 5, round(cy) - 5
            d.rectangle((x * S, y * S, (x + 11) * S - 1, (y + 10) * S - 1), outline=soft, width=S)
            d.rectangle((x * S, y * S, (x + 11) * S - 1, (y + 2) * S - 1), fill=soft)
        else:
            x, y = round(cx) - 5, round(cy) + 3
            d.rectangle((x * S, y * S, (x + 10) * S - 1, (y + 2) * S - 1), fill=soft)
        save(img, f"{name}-{state}")

def glossy_caption_button(name, w, h, left_cut=0, right_cut=0):
    """Minimize, maximize and close as one strip of glass (Retro)."""
    for state in ("normal", "hover", "down"):
        img = canvas(w, h)
        shape = [(0, 0), (w, 0), (w, h - right_cut), (w - right_cut, h), (left_cut, h), (0, h - left_cut)]
        points = [(x * S, y * S) for x, y in shape]
        mask = Image.new("L", img.size, 0)
        ImageDraw.Draw(mask).polygon(points, fill=255)
        light = RED if name == "close" else MAGENTA
        if name == "close":
            top, bottom = {"normal": (RED, mix(RED, NIGHT, .12)), "hover": ((255, 110, 130), RED),
                           "down": (mix(RED, NIGHT, .45), mix(RED, NIGHT, .55))}[state]
            light = (255, 170, 150)
        else:
            top, bottom = {"normal": (mix(PLUM, NIGHT, .15), mix(PLUM, NIGHT, .6)),
                           "hover": (mix(PLUM, MAGENTA, .5), mix(PLUM, MAGENTA, .2)),
                           "down": (mix(PLUM, NIGHT, .7), NIGHT)}[state]
        img.paste(glass(w, h, top, bottom, light, {"normal": .25, "hover": .9, "down": .5}[state]), (0, 0), mask)
        d = ImageDraw.Draw(img)
        edge = mix(RED, (255, 255, 255), .35) if name == "close" else mix(PLUM, MAGENTA, .5)
        d.line([((min(max(x, .5), w - .5)) * S, (min(max(y, .5), h - .5)) * S) for x, y in shape[1:] + shape[:1]],
               fill=edge + (255,), width=S)
        glyph(d, name, w / 2, h / 2, (255, 255, 255, 255))
        save(img, f"{name}-{state}")


def corners():
    """The border line along the cut top corners of the window."""
    n = 12
    for name in ("left", "right"):
        img = canvas(n, n)
        d = ImageDraw.Draw(img)
        d.line([(0, n * S), (n * S, 0)], fill=(RED if name == "left" else MAGENTA) + (255,), width=round(2.4 * S))
        if name == "right":
            img = img.transpose(Image.FLIP_LEFT_RIGHT)
        save(img, f"corner-{name}")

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
    elif name == "plus":
        box(d, cx, cy, -4, -.8, 4, .8, c)
        box(d, cx, cy, -.8, -4, .8, 4, c)
    elif name == "minus":
        box(d, cx, cy, -4, -.8, 4, .8, c)
    elif name == "select":
        for x in (-5, -1, 3):
            for y in (-4, 3):
                box(d, cx, cy, x, y, x + 2, y + 1.2, c)
        for x in (-5, 3.8):
            box(d, cx, cy, x, -1.2, x + 1.2, 1.2, c)
    elif name == "list":
        for y in (-4, -.7, 2.6):
            box(d, cx, cy, -5, y, -3.4, y + 1.4, c)
            box(d, cx, cy, -2, y, 5, y + 1.4, c)
    elif name == "panes":
        d.rectangle(((cx - 7) * S, (cy - 3.5) * S, (cx - 1) * S, (cy + 3.5) * S), outline=c, width=round(1.2 * S))
        for y in (-3.5, -.6, 2.3):
            box(d, cx, cy, 1.5, y, 7, y + 1.2, c)
    elif name in ("grow", "shrink"):
        s = 1 if name == "grow" else -1
        poly(d, cx, cy, [(-5, -3 * s), (5, -3 * s), (0, 2 * s)], c)
        box(d, cx, cy, -5, min(3 * s, 4.4 * s), 5, max(3 * s, 4.4 * s), c)
    elif name == "menu":
        poly(d, cx, cy, [(2, -7), (-5, 1), (-1, 1), (-2, 7), (5, -1), (1, -1)], c)


def sign(name, state, tint):
    """The color of the sign on a glossy button. In Retro Sober, the player's own buttons wear the accent."""
    if state == "down":
        return mix(tint, TEXT, .4)
    lit = ("prev", "play", "pause", "stop", "next", "eject", "bolt", "menu")
    return mix(KEY, TEXT, .3) if CALM and state == "normal" and name in lit else TEXT


def icon_button(name, w, h, icons=None, radius=4, toggle=False, tint=None):
    tint = tint or MAGENTA
    for state in ("normal", "hover", "down") + (("active",) if toggle else ()):
        img = plate(w, h, state, radius, tint)
        glyph(ImageDraw.Draw(img), icons or name, w / 2, h / 2, sign(name, state, tint) + (255,))
        save(img, f"{name}-{state}")


def text_button(name, label, w, h, size=10, toggle=False, radius=4):
    font = ImageFont.truetype(str(FONT), size * S)
    states = {"normal": DIM, "hover": TEXT, "down": MAGENTA}
    if toggle:
        states["active"] = (255, 255, 255)
    for state, color in states.items():
        img = plate(w, h, state, radius)
        ImageDraw.Draw(img).text((w * S / 2, h * S / 2), label, font=font, fill=color + (255,), anchor="mm")
        save(img, f"{name}-{state}")


def joined(names, h, radius=5):
    """Buttons that touch, as in Bento: only the ends of the row are round.

    Each one is (name, glyph or label, width, tint, toggle).
    """
    for i, (name, mark, w, tint, toggle) in enumerate(names):
        left, right = 0 if i == 0 else 8, 0 if i == len(names) - 1 else 8
        for state in ("normal", "hover", "down") + (("active",) if toggle else ()):
            img = plate(w + left + right, h, state, radius, tint).crop((left * S, 0, (left + w) * S, h * S))
            d = ImageDraw.Draw(img)
            if right:
                d.rectangle(((w - 1) * S, S, w * S, (h - 1) * S - 1), fill=(grey(30) if CALM else mix(NIGHT, tint, .45)) + (255,))
            color = sign(name, state, tint) + (255,)
            if mark.isupper():
                font = ImageFont.truetype(str(FONT), 8 * S)
                d.text((w * S / 2, h * S / 2), mark, font=font, fill=color, anchor="mm")
            else:
                glyph(d, mark, w / 2, h / 2, color)
            save(img, f"{name}-{state}")


def menu_word(name, w, h):
    font = ImageFont.truetype(str(FONT).replace("Bold", "Regular"), 11 * S)
    for state in ("normal", "hover", "down"):
        img = canvas(w, h) if state == "normal" else plate(w, h, state, 4)
        ImageDraw.Draw(img).text((w * S / 2, h * S / 2), name.capitalize(), font=font, fill=TEXT + (255,), anchor="mm")
        save(img, f"menu-{name}-{state}")


def tab(name, label, w, h):
    font = ImageFont.truetype(str(FONT), 11 * S)
    for state in ("normal", "hover", "down", "active"):
        img = canvas(w, h)
        d = ImageDraw.Draw(img)
        lit = state in ("active", "down")
        if lit or state == "hover":
            mask = Image.new("L", img.size, 0)
            ImageDraw.Draw(mask).rounded_rectangle((0, 0, w * S - 1, (h + 8) * S), 5 * S, fill=255)
            top, bottom = (mix(PLUM, MAGENTA, .4), PLUM) if lit else (PLUM, mix(PLUM, NIGHT, .5))
            img.paste(glass(w, h, top, bottom, MAGENTA, (.35 if CALM else .7) if lit else .3), (0, 0), mask)
            d.rounded_rectangle((0, 0, w * S - 1, (h + 8) * S), 5 * S, outline=PINK + (255 if lit else 120,), width=S)
        if lit:
            img.paste(gradient((w - 10) * S, 2 * S, RAINBOW), (5 * S, 0))
        color = (255, 255, 255) if lit or state == "hover" else DIM
        d.text((w * S / 2, h * S / 2 + S / 2), label, font=font, fill=color + (255,), anchor="mm")
        save(img, f"tab-{name}-{state}")


def thumb(name, w, h):
    for state, ring in (("normal", MAGENTA), ("hover", (255, 170, 236)), ("down", CYAN)):
        img = canvas(w, h)
        d = ImageDraw.Draw(img)
        d.rounded_rectangle((S, S, (w - 1) * S, (h - 1) * S), min(w, h) * S / 2, fill=(250, 244, 255, 255),
                            outline=ring + (255,), width=2 * S)
        save(img, f"{name}-{state}")


def tracks():
    gradient(512, 4, RAINBOW).save(OUT / "seek-fill.png")
    gradient(128, 4, RAINBOW[4:]).save(OUT / "volume-fill.png")
    # The preamp is magenta; the ten bands run through the rainbow.
    for band in range(11):
        color = ramp(RAINBOW, (band - 1) / 9) if band else MAGENTA
        gradient(6, 160, [mix(color, TEXT, .35), color, mix(color, NIGHT, .35)], True).save(OUT / f"eq-fill-{band}.png")


def no_cover():
    """A neon sun over a grid, shown when a song has no picture."""
    n = 120
    img = gradient(n * S, n * S, [(16, 8, 34), (52, 18, 84), (120, 30, 120)], True)
    halo = Image.new("RGBA", img.size, (0, 0, 0, 0))
    ImageDraw.Draw(halo).ellipse((24 * S, 18 * S, 96 * S, 90 * S), fill=PINK + (150,))
    small = halo.resize((n, n)).filter(ImageFilter.GaussianBlur(9)).resize(img.size)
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
        d.line((0, y * S, n * S, y * S), fill=mix((132, 100, 255), CYAN, i / 6) + (255,), width=S)
    for i in range(-9, 10):
        d.line(((60 + i * 7) * S, horizon * S, (60 + i * 26) * S, n * S), fill=(132, 100, 255) + (255,), width=S)
    save(img, "no-cover")


def draw_retro():
    # The row of player buttons glows in rainbow order.
    joined([("prev", "prev", 32, RAINBOW[0], False), ("play", "play", 32, RAINBOW[1], False),
            ("pause", "pause", 32, RAINBOW[2], False), ("stop", "stop", 32, RAINBOW[4], False),
            ("next", "next", 32, RAINBOW[5], False)], 26)
    icon_button("eject", 30, 26, tint=RAINBOW[6], radius=5)
    toggles = [("shuffle", "shuffle", 32, RAINBOW[8], True), ("repeat", "repeat", 32, MAGENTA, True)]
    joined(toggles, 26)
    one = plate(40, 26, "active", 5).crop((8 * S, 0, 40 * S, 26 * S))
    glyph(ImageDraw.Draw(one), "repeat1", 16, 13, TEXT + (255,))
    save(one, "repeat-one")
    icon_button("bolt", 26, 26, icons="menu", radius=5, tint=RAINBOW[1])
    icon_button("mute", 26, 18, icons="speaker")
    icon_button("side-menu", 28, 16, icons="panes")
    icon_button("pl-grow", 24, 16, icons="grow")
    icon_button("pl-shrink", 24, 16, icons="shrink")
    icon_button("collapse", 34, 13, icons="shrink")
    icon_button("restore", 34, 13, icons="grow")
    joined([("pl-add", "plus", 24, MAGENTA, False), ("pl-rem", "minus", 24, MAGENTA, False),
            ("pl-sel", "select", 24, MAGENTA, False), ("pl-misc", "MISC", 32, MAGENTA, False),
            ("pl-list", "list", 24, MAGENTA, False)], 16, 4)
    for name, w in (("file", 34), ("play", 36), ("options", 62), ("view", 40), ("help", 40)):
        menu_word(name, w, 18)
    glossy_caption_button("minimize", 29, 20, left_cut=6)
    glossy_caption_button("maximize", 29, 20)
    glossy_caption_button("close", 46, 20, right_cut=6)
    (sober_corners if CALM else corners)()
    icon_button("menu", 24, 18, radius=4)
    tab("library", "Media Library", 122, 23)
    tab("visualizer", "Visualization", 118, 23)
    text_button("eq-on", "ON", 32, 17, 8, toggle=True)
    text_button("eq-auto", "AUTO", 42, 17, 8, toggle=True)
    text_button("eq-presets", "PRESETS", 62, 17, 8)
    text_button("eq-reset", "RESET", 48, 17, 8)
    text_button("milkdrop", "OPEN MILKDROP", 124, 22)
    for name, w, h in (("seek", 14, 14), ("volume", 12, 12), ("eq", 16, 10)):
        (sober_thumb if CALM else thumb)(name + "-thumb", w, h)
    tracks()
    (sober_no_cover if CALM else no_cover)()


def flat(w, h, fill, radius):
    img = canvas(w, h)
    ImageDraw.Draw(img).rounded_rectangle((0, 0, w * S - 1, h * S - 1), radius * S, fill=fill)
    return img


def flat_icon(name, size, tint, icons=None, toggle=False, scale=1.0):
    """A flat round button in one color. A toggle is quiet until it is on."""
    white = (255, 255, 255)
    faces = {"normal": (tint + (255,), NIGHT), "hover": (mix(tint, white, .4) + (255,), NIGHT),
             "down": (mix(tint, NIGHT, .35) + (255,), NIGHT)}
    if toggle:
        faces = {"normal": ((255, 255, 255, 46), white), "hover": ((255, 255, 255, 92), white),
                 "down": (mix(tint, NIGHT, .35) + (255,), NIGHT), "active": (tint + (255,), NIGHT)}
    for state, (fill, ink) in faces.items():
        img = flat(size, size, fill, size / 2)
        # A play triangle looks centered a little to the right.
        side = round(size * S / scale)
        mark = Image.new("RGBA", (side, side), (0, 0, 0, 0))
        middle = side / S / 2
        glyph(ImageDraw.Draw(mark), icons or name, middle, middle, ink + (255,))
        img.alpha_composite(mark.resize(img.size, Image.LANCZOS))
        save(img, f"{name}-{state}")


def flat_text(name, label, w, h, tint, size=9, toggle=False):
    """A flat labelled button. The color is darkened so white text reads on it."""
    font = ImageFont.truetype(str(FONT), size * S)
    quiet = mix(tint, NIGHT, .58)
    faces = {"normal": quiet, "hover": mix(tint, NIGHT, .38), "down": mix(tint, NIGHT, .78)}
    if toggle:
        faces["active"] = tint
    for state, fill in faces.items():
        img = flat(w, h, fill + (255,), 4)
        ink = NIGHT if state == "active" else TEXT
        ImageDraw.Draw(img).text((w * S / 2, h * S / 2), label, font=font, fill=ink + (255,), anchor="mm")
        save(img, f"{name}-{state}")


def flat_tab(name, label, w, h, size=11):
    font = ImageFont.truetype(str(FONT), size * S)
    for state in ("normal", "hover", "down", "active"):
        lit = state in ("active", "down")
        img = flat(w, h, (255, 255, 255, 26 if lit else 14 if state == "hover" else 0), 0)
        if lit:
            img.paste(gradient(w * S, 2 * S, RAINBOW), (0, (h - 2) * S))
        ink = TEXT if state != "normal" else (196, 172, 198)
        ImageDraw.Draw(img).text((w * S / 2, h * S / 2), label, font=font, fill=ink + (255,), anchor="mm")
        save(img, f"tab-{name}-{state}")


def stamp(img, icon, ink, zoom):
    """Draw an enlarged icon in the middle."""
    small = Image.new("RGBA", (round(img.width / zoom), round(img.height / zoom)), (0, 0, 0, 0))
    glyph(ImageDraw.Draw(small), icon, small.width / S / 2, small.height / S / 2, ink + (255,))
    img.alpha_composite(small.resize(img.size, Image.LANCZOS))


def mark(name, icon, w, h, ink, zoom):
    """A bare icon. The picture is the area that reacts to a tap."""
    img = canvas(w, h)
    stamp(img, icon, ink, zoom)
    save(img, name)


# Sizes in the narrow layout, for fingers. The names start with "n-".
NARROW_TABS = (("library", "LIBRARY"), ("playlist", "PLAYLIST"), ("visualizer", "VISUALIZER"),
               ("equalizer", "EQUALIZER"))
NARROW_TEXTS = (("eq-on", "ON", 60, True), ("eq-auto", "AUTO", 66, True), ("eq-presets", "PRESETS", 100, False),
                ("eq-reset", "RESET", 84, False), ("milkdrop", "OPEN MILKDROP", 140, False))


def narrow_captions(sober):
    flat_caption_button("n-minimize", 37, 30, left_cut=6, sober=sober, icon="minimize")
    flat_caption_button("n-maximize", 37, 30, sober=sober, icon="maximize")
    flat_caption_button("n-close", 44, 30, right_cut=6, icon="close")


def narrow_party():
    for i, name in enumerate(("prev", "play", "pause", "stop", "next", "eject")):
        play = name == "play"
        flat_icon("n-" + name, 60 if play else 46, RAINBOW[(0, 1, 2, 4, 5, 6)[i]], name, scale=1.9 if play else 1.3)
    flat_icon("n-shuffle", 40, RAINBOW[8], "shuffle", toggle=True, scale=1.15)
    flat_icon("n-repeat", 40, MAGENTA, "repeat", toggle=True, scale=1.15)
    one = flat(40, 40, MAGENTA + (255,), 20)
    stamp(one, "repeat1", NIGHT, 1.15)
    save(one, "n-repeat-one")
    for state, ink in (("normal", TEXT), ("hover", MAGENTA), ("down", CYAN)):
        mark(f"n-mute-{state}", "speaker", 36, 40, ink, 1.2)
        mark(f"n-menu-{state}", "menu", 44, 40, MAGENTA if state == "normal" else TEXT, 1.3)
    narrow_captions(False)
    for name, label in NARROW_TABS:
        flat_tab("n-" + name, label, 84, 40, 10)
    for name, color in zip(("add", "rem", "sel", "misc", "list"), (4, 0, 2, 6, 8)):
        flat_text("n-pl-" + name, name.upper(), 62, 38, RAINBOW[color], 11)
    for (name, label, w, toggle), color in zip(NARROW_TEXTS, (4, 5, 7, 0, 9)):
        flat_text("n-" + name, label, w, 38, RAINBOW[color], 11, toggle=toggle)
    thumb("n-seek-thumb", 22, 22)
    thumb("n-volume-thumb", 18, 18)
    thumb("n-eq-thumb", 28, 18)


def narrow_sober():
    sober_transport("n-", 46, 60, 1.3, 1.9)
    sober_toggles("n-", 40, 1.15)
    for state, ink in (("normal", grey(255)), ("hover", KEY), ("down", grey(170))):
        mark(f"n-mute-{state}", "speaker", 36, 40, ink, 1.2)
        mark(f"n-menu-{state}", "menu", 44, 40, KEY if state == "normal" else grey(255), 1.3)
    narrow_captions(True)
    for name, label in NARROW_TABS:
        sober_tab("n-" + name, label, 84, 40, 10)
    for name in ("add", "rem", "sel", "misc", "list"):
        sober_text("n-pl-" + name, name.upper(), 62, 38, 11)
    for name, label, w, toggle in NARROW_TEXTS:
        sober_text("n-" + name, label, w, 38, 11, toggle=toggle)
    sober_thumb("n-seek-thumb", 22, 22)
    sober_thumb("n-volume-thumb", 18, 18)
    sober_thumb("n-eq-thumb", 28, 18)


def draw_party():
    for i, name in enumerate(("prev", "play", "pause", "stop", "next", "eject")):
        flat_icon(name, 46 if name == "play" else 36, RAINBOW[(0, 1, 2, 4, 5, 6)[i]],
                  scale=1.45 if name == "play" else 1.0)
    flat_icon("shuffle", 36, RAINBOW[8], toggle=True)
    flat_icon("repeat", 36, MAGENTA, toggle=True)
    one = flat(36, 36, MAGENTA + (255,), 18)
    glyph(ImageDraw.Draw(one), "repeat1", 18, 18, NIGHT + (255,))
    save(one, "repeat-one")
    for state, ink in (("normal", TEXT), ("hover", MAGENTA), ("down", CYAN)):
        img = canvas(26, 22)
        glyph(ImageDraw.Draw(img), "speaker", 13, 11, ink + (255,))
        save(img, f"mute-{state}")
        img = canvas(24, 18)
        glyph(ImageDraw.Draw(img), "menu", 12, 9, (MAGENTA if state == "normal" else TEXT) + (255,))
        save(img, f"menu-{state}")
    flat_caption_button("minimize", 29, 20, left_cut=6)
    flat_caption_button("maximize", 29, 20)
    flat_caption_button("close", 46, 20, right_cut=6)
    corners()
    flat_tab("library", "LIBRARY", 96, 28)
    flat_tab("visualizer", "VISUALIZER", 118, 28)
    flat_tab("equalizer", "EQUALIZER", 114, 28)
    for name, color in zip(("add", "rem", "sel", "misc", "list"), (4, 0, 2, 6, 8)):
        flat_text("pl-" + name, name.upper(), 44, 20, RAINBOW[color])
    flat_text("eq-on", "ON", 48, 22, RAINBOW[4], 10, toggle=True)
    flat_text("eq-auto", "AUTO", 54, 22, RAINBOW[5], 10, toggle=True)
    flat_text("eq-presets", "PRESETS", 82, 22, RAINBOW[7], 10)
    flat_text("eq-reset", "RESET", 64, 22, RAINBOW[0], 10)
    flat_text("milkdrop", "OPEN MILKDROP", 124, 22, MAGENTA, 10)
    thumb("seek-thumb", 14, 14)
    thumb("volume-thumb", 12, 12)
    thumb("eq-thumb", 18, 12)
    tracks()
    no_cover()
    narrow_party()


def grey(v):
    return (v, v, v)


def sober_corners():
    n = 12
    for name in ("left", "right"):
        img = canvas(n, n)
        ImageDraw.Draw(img).line([(0, n * S), (n * S, 0)], fill=KEY + (255,), width=round(2.4 * S))
        if name == "right":
            img = img.transpose(Image.FLIP_LEFT_RIGHT)
        save(img, f"corner-{name}")


def sober_thumb(name, w, h):
    for state, ring in (("normal", KEY), ("hover", mix(KEY, grey(255), .5)), ("down", grey(255))):
        img = canvas(w, h)
        ImageDraw.Draw(img).rounded_rectangle((S, S, (w - 1) * S, (h - 1) * S), min(w, h) * S / 2,
                                              fill=grey(248) + (255,), outline=ring + (255,), width=2 * S)
        save(img, f"{name}-{state}")


def sober_icon(name, size, fill, ink, icons=None, scale=1.0, state="normal"):
    img = flat(size, size, fill, size / 2)
    side = round(size * S / scale)
    mark = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    glyph(ImageDraw.Draw(mark), icons or name, side / S / 2, side / S / 2, ink + (255,))
    img.alpha_composite(mark.resize(img.size, Image.LANCZOS))
    save(img, f"{name}-{state}")


def sober_text(name, label, w, h, size=9, toggle=False):
    font = ImageFont.truetype(str(FONT), size * S)
    faces = {"normal": (grey(56), TEXT), "hover": (grey(82), TEXT), "down": (grey(38), KEY)}
    if toggle:
        faces["active"] = (KEY, grey(18))
    for state, (fill, ink) in faces.items():
        img = flat(w, h, fill + (255,), 4)
        ImageDraw.Draw(img).text((w * S / 2, h * S / 2), label, font=font, fill=ink + (255,), anchor="mm")
        save(img, f"{name}-{state}")


def sober_tab(name, label, w, h, size=11):
    font = ImageFont.truetype(str(FONT), size * S)
    for state in ("normal", "hover", "down", "active"):
        lit = state in ("active", "down")
        img = flat(w, h, (255, 255, 255, 26 if lit else 14 if state == "hover" else 0), 0)
        d = ImageDraw.Draw(img)
        if lit:
            d.rectangle((0, (h - 2) * S, w * S, h * S), fill=KEY + (255,))
        d.text((w * S / 2, h * S / 2), label, font=font, fill=(TEXT if state != "normal" else grey(178)) + (255,), anchor="mm")
        save(img, f"tab-{name}-{state}")


def sober_no_cover():
    """The sun of no_cover() in greys, with an accent-colored sun."""
    n = 152
    img = gradient(n * S, n * S, [grey(34), grey(58), grey(78)], True)
    r = 41
    sun = gradient(2 * r * S, 2 * r * S, [mix(KEY, grey(255), .45), KEY, mix(KEY, grey(30), .3)], True)
    mask = Image.new("L", sun.size, 0)
    d = ImageDraw.Draw(mask)
    d.ellipse((0, 0, 2 * r * S - 1, 2 * r * S - 1), fill=255)
    for i, y in enumerate((44, 53, 62, 71)):
        d.rectangle((0, y * S, 2 * r * S, (y + 1.8 + i * .8) * S), fill=0)
    img.paste(sun, ((n // 2 - r) * S, 28 * S), mask)
    d = ImageDraw.Draw(img)
    horizon = 106
    d.rectangle((0, horizon * S, n * S, n * S), fill=grey(26) + (255,))
    for i in range(7):
        y = horizon + 46 * (i / 6) ** 1.8
        d.line((0, y * S, n * S, y * S), fill=grey(120) + (255,), width=S)
    for i in range(-9, 10):
        d.line(((76 + i * 9) * S, horizon * S, (76 + i * 33) * S, n * S), fill=grey(96) + (255,), width=S)
    save(img, "no-cover")


def sober_transport(prefix, size, play, zoom, play_zoom):
    white, ink = grey(255), grey(18)
    for name in ("prev", "pause", "stop", "next", "eject"):
        sober_icon(prefix + name, size, (54, 54, 54, 255), KEY, name, zoom)
        sober_icon(prefix + name, size, KEY + (255,), ink, name, zoom, "hover")
        sober_icon(prefix + name, size, mix(KEY, ink, .3) + (255,), ink, name, zoom, "down")
    for state, fill in (("normal", KEY), ("hover", mix(KEY, white, .35)), ("down", mix(KEY, ink, .3))):
        sober_icon(prefix + "play", play, fill + (255,), ink, "play", play_zoom, state)


def sober_toggles(prefix, size, zoom):
    white, ink = grey(255), grey(18)
    for name in ("shuffle", "repeat"):
        for state, fill, face in (("normal", (255, 255, 255, 34), grey(225)), ("hover", (255, 255, 255, 80), white),
                                  ("down", mix(KEY, ink, .3) + (255,), ink), ("active", KEY + (255,), ink)):
            sober_icon(prefix + name, size, fill, face, name, zoom, state)
    sober_icon(prefix + "repeat", size, KEY + (255,), ink, "repeat1", zoom, "one")


def draw_sober():
    white, ink = grey(255), grey(18)
    sober_transport("", 36, 46, 1.0, 1.45)
    sober_toggles("", 36, 1.0)
    for state, face in (("normal", white), ("hover", KEY), ("down", grey(170))):
        img = canvas(26, 22)
        glyph(ImageDraw.Draw(img), "speaker", 13, 11, face + (255,))
        save(img, f"mute-{state}")
        img = canvas(24, 18)
        glyph(ImageDraw.Draw(img), "menu", 12, 9, (KEY if state == "normal" else white) + (255,))
        save(img, f"menu-{state}")
    flat_caption_button("minimize", 29, 20, left_cut=6, sober=True)
    flat_caption_button("maximize", 29, 20, sober=True)
    flat_caption_button("close", 46, 20, right_cut=6)
    sober_corners()
    sober_tab("library", "LIBRARY", 96, 28)
    sober_tab("visualizer", "VISUALIZER", 118, 28)
    sober_tab("equalizer", "EQUALIZER", 114, 28)
    for name in ("add", "rem", "sel", "misc", "list"):
        sober_text("pl-" + name, name.upper(), 44, 20)
    sober_text("eq-on", "ON", 48, 22, 10, toggle=True)
    sober_text("eq-auto", "AUTO", 54, 22, 10, toggle=True)
    sober_text("eq-presets", "PRESETS", 82, 22, 10)
    sober_text("eq-reset", "RESET", 64, 22, 10)
    sober_text("milkdrop", "OPEN MILKDROP", 124, 22, 10)
    sober_thumb("seek-thumb", 14, 14)
    sober_thumb("volume-thumb", 12, 12)
    sober_thumb("eq-thumb", 18, 12)
    gradient(512, 4, [KEY, KEY]).save(OUT / "seek-fill.png")
    gradient(128, 4, [KEY, KEY]).save(OUT / "volume-fill.png")
    for band in range(11):
        gradient(6, 160, [mix(KEY, white, .3), KEY, mix(KEY, ink, .45)], True).save(OUT / f"eq-fill-{band}.png")
    sober_no_cover()
    narrow_sober()


def draw_retro_sober():
    """Retro Party's buttons in greys, lit by the accent."""
    greys = {"PLUM": grey(64), "NIGHT": grey(18), "DIM": grey(208), "MAGENTA": KEY, "PINK": KEY,
             "RAINBOW": [KEY] * len(RAINBOW), "CALM": True}
    before = {name: globals()[name] for name in greys}
    globals().update(greys)
    draw_retro()
    globals().update(before)


def main():
    global OUT
    for skin, draw in (("Steventechno-Party", draw_party), ("Steventechno-Sober", draw_sober),
                       ("Steventechno-Retro-Party", draw_retro), ("Steventechno-Retro-Sober", draw_retro_sober)):
        OUT = ROOT / "skins" / skin / "images"
        OUT.mkdir(parents=True, exist_ok=True)
        draw()


if __name__ == "__main__":
    main()
