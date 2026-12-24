"""Writes the binary .avs format that Winamp's AVS and our engine read.

A preset is a list of components. Every function here returns one component.
Code arguments are AVS expressions, in the order point, frame, beat, init.
"""
import struct

MAGIC = b"Nullsoft AVS Preset 0.2\x1a"
# How lines and sprites mix with the picture, see mode().
REPLACE, ADD, MAX, HALF, SUB = 0, 1, 2, 3, 4
# How a layer mixes with the picture below it, see layer().
L_IGNORE, L_REPLACE, L_HALF, L_MAX, L_ADD, L_SUB, L_SUB2 = range(7)
L_XOR, L_ALPHA, L_MULTIPLY = 9, 10, 11


def ints(*values):
    return b"".join(struct.pack("<I", int(v) & 0xFFFFFFFF) for v in values)


def text(code):
    raw = "\r\n".join(line.strip() for line in code.strip().splitlines()).encode("ascii") + b"\0"
    return ints(len(raw)) + raw


def part(kind, data):
    """kind is a number for a built-in effect and a name for a plug-in."""
    if isinstance(kind, str):
        return ints(0x4000) + kind.encode().ljust(32, b"\0") + ints(len(data)) + data
    return ints(kind, len(data)) + data


def scope(point, frame="", beat="", init="", colors=(0xFFFFFF,), spectrum=False, dots=False):
    """SuperScope: n points or lines, each placed and colored by code."""
    return part(36, b"\1" + text(point) + text(frame) + text(beat) + text(init)
                + ints(2 | (4 if spectrum else 0), len(colors), *colors, 0 if dots else 1))


def glow(point, frame="", beat="", init="", wrap=False):
    """Texer II with its built-in soft round sprite. sizex is its size where 2 is
    the height of the picture, so it looks the same in a pane and full screen."""
    point += "\nsizex=sizex*h/42;sizey=sizex;"
    return part("Acko.net: Texer II", ints(1) + bytes(260) + ints(1, wrap, 1, 0)
                + text(init) + text(frame) + text(beat) + text(point))


def faces(point, frame="", beat="", init=""):
    """Triangle: n filled triangles. Do not use skip here: the engine then keeps i
    where it is, so all the ones after it are skipped too."""
    return part("Render: Triangle", b"".join(
        "\r\n".join(line.strip() for line in code.strip().splitlines()).encode("ascii") + b"\0"
        for code in (init, frame, beat, point)))


def warp(point, frame="", beat="", init="", polar=False, grid=(32, 24), wrap=False, blend=False,
         buffer=0, smooth=True):
    """Dynamic Movement: where on the last picture each place takes its color from."""
    return part(43, b"\1" + text(point) + text(frame) + text(beat) + text(init)
                + ints(smooth, not polar, grid[0] - 1, grid[1] - 1, blend, wrap, buffer, 0))


def tint(point, frame="", beat="", init="", moving=True):
    """Color Modifier: a curve for each color channel."""
    return part(45, b"\1" + text(point) + text(frame) + text(beat) + text(init) + ints(moving))


def fade(amount, color=0):
    return part(3, ints(amount, color))


def blur(strength=1):  # 2 light, 1 medium, 3 heavy
    return part(6, ints(strength, 0))


def clear(color=0):
    return part(25, ints(1, color, 0, 0, 0))


def mode(blend, width=1, alpha=128):
    return part(40, ints(0x80000000 | width << 16 | alpha << 8 | blend))


def mirror(top=False, bottom=False, left=False, right=False):
    """Copies the named half of the picture to the opposite one."""
    return part(26, ints(1, top | bottom << 1 | left << 2 | right << 3, 0, 0, 0))


def water():
    return part(20, ints(1))


def drops(depth=600, radius=40, fluid=6):
    """Water Bump: a drop falls into the picture on each beat."""
    return part(31, ints(1, fluid, depth, 1, 1, 1, radius, 0))


def bump(frame, beat="", init="", depth=30):
    """Lights the picture as a relief."""
    return part(29, ints(1, 0, 15, depth, 100, 0, 0) + text(frame) + text(beat) + text(init) + ints(0, 0, 0, 0))


def mosaic(size, on_beat=None, frames=15):
    return part(30, ints(1, size, on_beat or size, 0, 0, on_beat is not None, frames))


def invert():
    return part(37, ints(1))


def brighter():
    return part(44, ints(0))


def save(buffer, blend=0):
    return part(18, ints(0, buffer, blend, 128))


def restore(buffer, blend=0, alpha=128):
    return part(18, ints(1, buffer, blend, alpha))


def kernel(rows, scale, bias=0, wrap=False, absolute=False):
    """Convolution with a kernel of 3x3, 5x5 or 7x7."""
    size, edge = len(rows), (7 - len(rows)) // 2
    full = [0] * 49
    for y, row in enumerate(rows):
        for x, value in enumerate(row):
            full[(y + edge) * 7 + x + edge] = value
    assert size in (3, 5, 7)
    return part("Holden03: Convolution Filter", ints(1, wrap, absolute, 0, *full, bias, scale))


def palette(*stops, key=4, blend=0):
    """Color Map: brightness to color. Stops are colors or (place, color)."""
    stops = [s if isinstance(s, tuple) else (round(i * 255 / (len(stops) - 1)), s) for i, s in enumerate(stops)]
    data = ints(key, blend, 0) + bytes((128, 0, 0, 11))
    for number in range(8):
        data += ints(number == 0, len(stops) if number == 0 else 2, number + 1) + bytes(48)
    for place, color in stops:
        data += ints(place, color, 0)
    for _ in range(7):
        data += ints(0, 0, 0, 255, 0xFFFFFF, 0)
    return part("Color Map", data)


def layer(*parts, take=L_IGNORE, mix=L_REPLACE, clean=False, alpha=128, take_alpha=128):
    """Effect List with a picture of its own, which stays between frames."""
    return part(-2, bytes((0x80 | clean, 0, take, mix ^ 1, 36))
                + ints(take_alpha, alpha, 0, 0, 0, 0, 0, 0) + b"".join(parts))


def preset(*parts, clean=False):
    return MAGIC + bytes((clean,)) + b"".join(parts)
