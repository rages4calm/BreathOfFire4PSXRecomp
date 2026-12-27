"""The launcher's logo and its picture.  python tools/make_art.py [RENDER.png]

The logo is lettered here, stroke by stroke, with the seal of tools/make_icon.py. With a render of tools/make_scene.py this
also paints the evening sky behind it and writes launcher/scene.jpg. All of it is drawn for this port: nothing comes from
the game or its box."""
from pathlib import Path
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from make_icon import icon

ROOT = Path(__file__).resolve().parents[1]
GROUND = np.array([0x1B, 0x11, 0x10], float)                          # launcher/Look.cs


# ------------------------------------------------------------------------------------------------ letters, 100 high, 0 at the top
def bend(*points, n=40):
    """A curve that starts at the first point, ends at the last and is pulled by those between."""
    t = np.linspace(0, 1, n)[:, None]
    p = [np.array(q, float) for q in points]
    while len(p) > 1:
        p = [a * (1 - t) + b * t for a, b in zip(p, p[1:])]
    return p[0]


def stem(x, top=0, foot=100, w=16.5, flare=31):
    """An upright, cut wide at both ends like a chisel does it."""
    t = np.linspace(0, 1, 60)
    half = w / 2 + (flare - w) / 2 * np.abs(2 * t - 1) ** 9
    y = top + (foot - top) * t
    return [np.r_[np.c_[x - half, y], np.c_[x + half, y][::-1]]]


def arm(x0, x1, y, down=0, up=0, w=6.5, reach=0):
    """A thin stroke to the right that ends in a wedge."""
    end = x1 + reach
    return [np.r_[[(x0, y - w / 2)], bend((x1 - 24, y - w / 2), (x1 - 6, y - w / 2), (end - 3, y - w / 2 - up)), bend((end, y - w / 2 - up), (x1 - 1, y), (x1 - 4, y + w / 2 + down)),
                  bend((x1 - 5, y + w / 2 + down), (x1 - 8, y + w / 2), (x1 - 26, y + w / 2)), [(x0, y + w / 2)]]]


def slant(a, b, w, flat=True):
    """A slanted stroke; its ends lie flat."""
    (x0, y0), (x1, y1) = a, b
    t = np.linspace(0, 1, 60)
    half = w / 2 * (1 - .16 * np.sin(np.pi * t))
    x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
    return [np.r_[np.c_[x - half, y], np.c_[x + half, y][::-1]]]


def foot(x, y, wide, up=True):
    """The flare under or over a slanted stroke."""
    s = -1 if up else 1
    return [np.r_[bend((x - wide / 2, y), (x - wide * .12, y + s * 1.5), (x - wide * .1, y + s * 15)), bend((x + wide * .1, y + s * 15), (x + wide * .12, y + s * 1.5), (x + wide / 2, y))]]


def ring(x, y, rx, ry, thick, thin, tilt=0.0, half=False):
    """(outside, hole) of an O or of a bowl, whose left half is missing."""
    a = np.linspace(-np.pi / 2, np.pi / 2, 90) if half else np.linspace(0, 2 * np.pi, 180)
    c, s = np.sign(np.cos(a)) * np.abs(np.cos(a)) ** .92, np.sin(a)
    outside = np.c_[x + rx * c, y + ry * s]
    ix, iy = rx - thick, ry - thin
    inside = np.c_[x + ix * c * np.cos(tilt) - iy * s * np.sin(tilt) * .55, y + iy * s * np.cos(tilt) + ix * c * np.sin(tilt)]
    return outside, inside


def letter(which):
    """(width, shapes, holes)"""
    if which == "I":
        return 31, stem(15.5), []
    if which in "EF":
        shapes = stem(15.5) + arm(15, 60, 3.2, down=21) + arm(15, 47, 48, down=10, up=10)
        return (66, shapes + arm(15, 63, 96.8, up=25, reach=5), []) if which == "E" else (62, shapes, [])
    if which == "T":
        left = [np.c_[78 - part[:, 0], part[:, 1]] for part in arm(39, 78, 3.2, down=23)]
        return 78, stem(39) + arm(39, 78, 3.2, down=23) + left, []
    if which == "H":
        return 86, stem(15.5) + stem(70.5) + [np.array([(15, 46), (71, 46), (71, 52.5), (15, 52.5)])], []
    if which == "A":
        return 90, slant((41, 2), (14, 98), 7.5) + slant((40, -6), (74, 100), 20) + [np.r_[bend((1, 100), (12, 98), (14.5, 82)), bend((21.5, 84), (18, 98), (29, 100))]] + foot(74, 100, 34) + [np.array([(24, 64), (62, 64), (64, 70), (22, 70)])], []
    if which == "O":
        a, b = ring(46, 50, 46, 52, 19, 6, .20)
        return 92, [a], [b]
    if which == "B":
        a, b = ring(30, 24.5, 29, 24.5, 15.5, 6, half=True)
        c, d = ring(30, 73, 36, 27, 17.5, 6, half=True)
        return 68, stem(15.5) + [np.r_[[(15, 0)], a, [(15, 49)]], np.r_[[(15, 46)], c, [(15, 100)]]], [np.r_[[(23.5, 6)], b, [(23.5, 43)]], np.r_[[(23.5, 52)], d, [(23.5, 94)]]]
    if which == "R":
        a, b = ring(32, 27, 32, 27, 17, 6, half=True)
        leg = np.r_[bend((30, 51), (50, 62), (63, 97), (96, 101)), bend((96, 101), (60, 108), (44, 82), (24, 54))]
        return 74, stem(15.5) + [np.r_[[(15, 0)], a, [(15, 54)]], leg], [np.r_[[(23.5, 6)], b, [(23.5, 48)]]]
    raise KeyError(which)


def word(text, high, gap, size, at):
    """A mask with the word on it, its top left corner at this place. Returns it and where the word ends."""
    big = 3
    mask = Image.new("L", (size[0] * big, size[1] * big))
    draw, x, scale = ImageDraw.Draw(mask), at[0], high / 100
    for which in text:
        if which == " ":
            x += gap * 2.2 + 22 * scale
            continue
        wide, shapes, holes = letter(which)
        put = lambda shape: [((x + px * scale) * big, (at[1] + py * scale) * big) for px, py in shape]
        own = Image.new("L", mask.size)
        pen = ImageDraw.Draw(own)
        for shape in shapes[len(stem(0)) if holes and which != "O" else 0:]:
            pen.polygon(put(shape), fill=255)
        for hole in holes:
            pen.polygon(put(hole), fill=0)
        if holes and which != "O":
            pen.polygon(put(shapes[0]), fill=255)
        mask.paste(255, (0, 0), own)
        x += wide * scale + gap
    return mask.resize(size, Image.LANCZOS), x - gap


def metal(mask, stops, top, foot, relief=5):
    """Colours from top to foot, with light from the upper left on the edges."""
    w, h = mask.size
    y = np.clip((np.arange(h) - top) / (foot - top), 0, 1)
    places, colours = [s[0] for s in stops], np.array([[int(s[1][i:i + 2], 16) for i in (1, 3, 5)] for s in stops], float)
    face = np.stack([np.interp(y, places, colours[:, c]) for c in range(3)], -1)[:, None].repeat(w, 1)
    height = np.asarray(mask.filter(ImageFilter.GaussianBlur(relief)), float) / 255 + np.asarray(mask.filter(ImageFilter.GaussianBlur(relief * .4)), float) / 510
    dy, dx = np.gradient(height)
    shine = np.clip((dx * .55 + dy) * relief * 1.7, -1, 1)[:, :, None]
    face = np.where(shine > 0, face + (np.array([255, 246, 214]) - face) * shine * .85, face * (1 + shine * .62) + np.array([60, 6, 0]) * -shine * .35)
    return Image.fromarray(np.dstack([np.clip(face, 0, 255), np.asarray(mask)]).astype(np.uint8), "RGBA")


def logo():
    size = (1420, 640)
    small, _ = word("BREATH OF", 158, 18, size, (34, 34))
    large, large_end = word("FIRE", 330, 18, size, (34, 244))
    out = Image.new("RGBA", size)
    side = 316
    seal = icon(1024).resize((side, side), Image.LANCZOS)
    where = (int(large_end) + 62, 251)
    both = Image.composite(large, small, large)
    rim = both.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(1.2))
    plate = Image.new("L", size)
    plate.paste(seal.getchannel("A"), where)
    shade = Image.composite(plate, rim, plate).filter(ImageFilter.GaussianBlur(10))
    out.paste((10, 4, 3, 150), (0, 7), shade.point(lambda v: v * 150 // 255))
    out.alpha_composite(Image.merge("RGBA", [Image.new("L", size, c) for c in (0x2A, 0x0E, 0x0A)] + [rim]))
    out.alpha_composite(metal(small, [(0, "#FFF3D0"), (.45, "#F0C868"), (1, "#C98A35")], 34, 192, 3))
    out.alpha_composite(metal(large, [(0, "#FFE9AE"), (.30, "#F2BE58"), (.62, "#EA7A34"), (1, "#B92C1C")], 244, 574, 6))
    out.alpha_composite(seal, where)
    box = out.getchannel("A").point(lambda v: 255 if v > 8 else 0).getbbox()
    out = out.crop((max(box[0] - 4, 0), max(box[1] - 4, 0), box[2] + 4, box[3] + 4))
    (ROOT / "docs/images").mkdir(parents=True, exist_ok=True)
    out.save(ROOT / "docs/images/logo.png", optimize=True)
    return out


# ------------------------------------------------------------------------------------------------ the picture
def noise(w, h, wide, high, seed, layers=5):
    """Clouds: random fields, each half as large as the one before."""
    rnd, out, total = np.random.default_rng(seed), np.zeros((h, w)), 0
    for k in range(layers):
        cells = max(2, int(h / high * 2 ** k)), max(2, int(w / wide * 2 ** k))
        field = Image.fromarray(rnd.random(cells).astype(np.float32)).resize((w, h), Image.BICUBIC)
        out += np.asarray(field) * .55 ** k
        total += .55 ** k
    return out / total


def step(x, low, high):
    t = np.clip((x - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def sky(w=1600, h=900, sun=(1205, 455), horizon=600):
    x, y = np.meshgrid(np.arange(w, dtype=float), np.arange(h, dtype=float))
    up = np.clip((horizon - y) / horizon, 0, 1)
    places = [0, .10, .26, .50, .78, 1]
    colours = np.array([(226, 104, 48), (196, 74, 40), (136, 46, 34), (78, 29, 28), (42, 20, 20), (30, 17, 17)], float)
    air = np.stack([np.interp(up, places, colours[:, c]) for c in range(3)], -1)
    away = np.hypot((x - sun[0]) / 1.35, y - sun[1])
    air *= (.24 + .74 * np.exp(-(away / 520) ** 1.5))[:, :, None]
    air += np.exp(-(away / 210) ** 1.3)[:, :, None] * np.array([96, 40, 10])
    # clouds: long and thin, lit from below near the sun
    long = noise(w, h, 620, 60, 21)
    warp = noise(w, h, 520, 200, 22, 3) * 26
    place = np.clip(y + warp - 13, 0, h - 1.001)
    low = place.astype(int)
    long = np.take_along_axis(long, low, 0) * (1 - place + low) + np.take_along_axis(long, low + 1, 0) * (place - low)
    cloud = step(long, .53, .72) * step(up, .02, .14) * (1 - .55 * step(up, .55, 1))
    under = np.clip(np.roll(long, -7, 0) * -1 + long, -.05, .05) * 20
    lit = np.exp(-(away / 420) ** 1.4)[:, :, None]
    shade = np.array([62, 24, 26]) * (.55 + .9 * lit) + np.clip(under, 0, 1)[:, :, None] * lit * np.array([255, 120, 50])
    disc = step(118 - np.hypot(x - sun[0], y - sun[1]), -1.2, 1.2)[:, :, None]
    face = np.array([255, 214, 138]) * (1 - step(y, sun[1] - 118, sun[1] + 118))[:, :, None] + np.array([250, 120, 52]) * step(y, sun[1] - 118, sun[1] + 118)[:, :, None]
    air = air * (1 - disc) + face * disc
    air = air * (1 - cloud[:, :, None] * .80) + shade * cloud[:, :, None] * .80
    # far hills, two rows in the haze
    for k, (base, high, tint, seed) in enumerate(((598, 58, (150, 56, 36), 31), (604, 34, (98, 36, 28), 32))):
        row = base - high * (noise(w, 2, 380 - 120 * k, 2, seed, 6)[0] - .30) * 1.7
        mask = step(y - row[None], -1, 1)[:, :, None] * .92
        air = air * (1 - mask) + np.array(tint) * (.42 + .75 * np.exp(-(np.abs(x - sun[0]) / 520) ** 1.6))[:, :, None] * mask
    return air


def scene(render):
    front = Image.open(render)
    pixels = np.asarray(front.convert("RGBA").resize((1600, 900), Image.LANCZOS), float)
    alpha = pixels[:, :, 3:] / 255
    h, w = alpha.shape[:2]
    behind = sky(w, h)
    out = behind * (1 - alpha) + pixels[:, :, :3] * alpha
    x, y = np.meshgrid(np.arange(w, dtype=float), np.arange(h, dtype=float))

    def soft(picture, radius):
        return np.asarray(Image.fromarray(np.clip(picture, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(radius)), float)

    bright = np.clip(out - 96, 0, 255) * 1.35                          # the sun's light spills over what stands before it
    out = out + soft(bright, 14) * .20 + soft(bright, 70) * .26
    # dust and seeds on the wind
    rnd, dust = np.random.default_rng(8), Image.new("RGB", (w * 2, h * 2))
    pen = ImageDraw.Draw(dust)
    for _ in range(230):
        px, py = rnd.uniform(620, 1600), 640 - abs(rnd.normal(0, 170))
        long, r, a = rnd.uniform(1.5, 9), rnd.uniform(.5, 1.5), rnd.uniform(-.25, .12)
        b = rnd.uniform(.25, .9) * np.exp(-abs(px - 1205) / 620)
        pen.line([(px * 2, py * 2), ((px + long * np.cos(a)) * 2, (py + long * np.sin(a)) * 2)], fill=tuple(int(c * b) for c in (255, 186, 110)), width=max(1, int(r * 2)))
    out = out + np.asarray(dust.resize((w, h), Image.LANCZOS).filter(ImageFilter.GaussianBlur(.5)), float) * .8
    out = 255 * (1 - np.exp(-np.clip(out, 0, None) / 168)) * 1.12      # bright spots round off
    keep = step(x, 330, 900) * (1 - .35 * step(y, 640, 900)) * (.72 + .28 * step(y, 0, 110))
    out = GROUND + (out - GROUND) * keep[:, :, None]
    picture = Image.fromarray(np.clip(out + rnd.normal(0, .8, out.shape), 0, 255).astype(np.uint8))
    picture.save(ROOT / "launcher/scene.jpg", quality=90)
    return picture


if __name__ == "__main__":
    logo()
    if len(sys.argv) > 1:
        scene(sys.argv[1])
