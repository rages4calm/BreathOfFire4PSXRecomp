"""The launcher's picture, first half: a dragon and a field of grass, built here out of nothing and rendered in Blender.

    blender -b -P tools/make_scene.py -- OUT.png [scale in percent] [samples]
    python tools/make_art.py OUT.png           paints the evening sky behind it and writes launcher/scene.jpg

Every shape is a list of points in this file. Places are written as pixels of the 1600 x 900 picture and a distance, so
that what is written here is what one sees. Nothing comes from the game."""
import math
import sys

import bpy
import numpy as np

W, H, HORIZON, FIELD, EYE = 1600, 900, 600, 0.9326, 1.6             # FIELD: how wide the view is at distance 1
SUN = 1205, 455                                                     # where make_art.py paints it
rnd = np.random.default_rng(4)


def at(px, py, far):
    return np.array([(px - W / 2) / W * FIELD * far, far, EYE + (HORIZON - py) / W * FIELD * far])


def smooth(points, n):
    """A curve through the points (Catmull-Rom), n places along it at even distances."""
    p = np.asarray(points, float)
    p = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]])
    out = []
    for i in range(1, len(p) - 2):
        t = np.linspace(0, 1, 60, endpoint=False)[:, None]
        a, b, c, d = p[i - 1:i + 3]
        out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3))
    out = np.vstack([*out, p[-2:-1]])
    way = np.r_[0, np.cumsum(np.linalg.norm(np.diff(out[:, :3], axis=0), axis=1))]
    return np.column_stack([np.interp(np.linspace(0, way[-1], n), way, out[:, c]) for c in range(out.shape[1])]), way[-1]


class Pile:
    """Many small shapes that become one mesh."""

    def __init__(self):
        self.verts, self.faces, self.uvs, self.count = [], [], [], 0

    def grid(self, points, uv=None, closed=False):
        """points[i][j]: a sheet of quads, or a tube when j goes round."""
        n, m = points.shape[:2]
        i, j = np.meshgrid(np.arange(n - 1), np.arange(m if closed else m - 1), indexing="ij")
        k = (j + 1) % m
        self.faces.append((np.stack([i * m + j, i * m + k, (i + 1) * m + k, (i + 1) * m + j], -1) + self.count).reshape(-1, 4))
        self.verts.append(points.reshape(-1, 3))
        self.uvs.append(np.zeros((n * m, 2)) if uv is None else uv.reshape(-1, 2))
        self.count += n * m

    def tube(self, points, radii, sides=10, flat=1.0, up=(0, 1, 0)):
        """A tube along the points. flat: how thick it is seen from the side it does not show."""
        p = np.asarray(points, float)
        t = np.gradient(p, axis=0)
        t /= np.linalg.norm(t, axis=1)[:, None] + 1e-9
        across = np.cross(t, np.asarray(up, float))
        across /= np.linalg.norm(across, axis=1)[:, None] + 1e-9
        deep = np.cross(across, t)
        a = np.linspace(0, 2 * np.pi, sides, endpoint=False)
        r = np.asarray(radii, float)[:, None, None]
        self.grid(p[:, None] + r * (across[:, None] * np.cos(a)[:, None] + deep[:, None] * np.sin(a)[:, None] * flat), closed=True)

    def strand(self, points, width, n=14, flat=0.35, sides=6, thick_at=0.0):
        """A hair, whisker, claw or horn: thick at its root, thin at its tip."""
        p, _ = smooth(points, n)
        t = np.linspace(0, 1, n)
        self.tube(p, width * np.clip(1 - np.abs(t - thick_at) / np.where(t < thick_at, thick_at + .35, 1 - thick_at), 0.02, 1) ** 0.8, sides, flat)

    def make(self, name, material, soft=True):
        verts, faces = np.vstack(self.verts), np.vstack(self.faces)
        mesh = bpy.data.meshes.new(name)
        mesh.vertices.add(len(verts))
        mesh.vertices.foreach_set("co", verts.astype(np.float32).ravel())
        mesh.loops.add(faces.size)
        mesh.loops.foreach_set("vertex_index", faces.astype(np.int32).ravel())
        mesh.polygons.add(len(faces))
        mesh.polygons.foreach_set("loop_start", np.arange(0, faces.size, 4, dtype=np.int32))
        layer = mesh.uv_layers.new(name="uv")
        layer.uv.foreach_set("vector", np.vstack(self.uvs)[faces.ravel()].astype(np.float32).ravel())
        mesh.update(calc_edges=True)
        mesh.polygons.foreach_set("use_smooth", np.full(len(faces), soft))
        thing = bpy.data.objects.new(name, mesh)
        bpy.context.collection.objects.link(thing)
        mesh.materials.append(material)
        return thing


# ------------------------------------------------------------------------------------------------ the dragon
FAR = 100.0
UNIT = W / (FIELD * FAR)                                            # pixels in one unit there
# From the tip of the tail to the neck: x, y in the picture, how much further away, how thick.
BODY = [(1562, 232, 6, .10), (1546, 312, 5, .34), (1556, 398, 4, .62), (1522, 482, 2, .92), (1438, 536, -1, 1.22), (1330, 540, -4, 1.52),
        (1246, 490, -5, 1.78), (1216, 406, -4, 1.96), (1262, 330, -1, 2.04), (1350, 278, 2, 2.02), (1408, 206, 4, 1.94), (1378, 130, 4, 1.84),
        (1292, 92, 2, 1.72), (1200, 98, -1, 1.56), (1138, 146, -4, 1.42), (1124, 212, -6, 1.30), (1096, 266, -7, 1.22), (1050, 286, -8, 1.16)]
# Legs, seen as one sees them: shoulder or hip, knee, heel, toes, and how much nearer than the body.
LEGS = [((1302, 104), (1322, 184), (1262, 204), (1236, 236), -2.2, 1.0), ((1346, 116), (1362, 200), (1312, 236), (1290, 270), 2.0, .92),
        ((1238, 366), (1150, 346), (1160, 412), (1112, 428), -2.4, 1.12), ((1226, 430), (1164, 478), (1196, 528), (1148, 548), 2.2, 1.0)]


def dragon(skin, mane, eye):
    n = 900
    line, _ = smooth([(*at(x, y, FAR + d), r) for x, y, d, r in BODY], n)
    p, r = line[:, :3], line[:, 3]
    t = np.gradient(p, axis=0)
    t /= np.linalg.norm(t, axis=1)[:, None]
    back = np.cross(t, [0, 1.0, 0])                                 # the side the fins stand on
    back /= np.linalg.norm(back, axis=1)[:, None]
    if back[-1][2] < 0 and t[-1][0] < 0 or back[620][2] < 0:
        back = -back
    side = np.cross(t, back)
    way = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]

    body, sides = Pile(), 64
    a = np.linspace(0, 2 * np.pi, sides, endpoint=False)            # 0: the back, pi: the belly
    belly = np.clip((np.cos(a - np.pi) - 0.35) / 0.4, 0, 1)
    plates = (way[:, None] / 0.95) % 1                              # broad plates across the belly, each over the next
    ridge = np.exp(-(np.minimum(a, 2 * np.pi - a) / 0.22) ** 2)
    shape = 1 + belly * (0.07 * plates - 0.06) + ridge * 0.10 - 0.05 * np.abs(np.sin(a))
    round_ = r[:, None, None] * shape[:, :, None] * (back[:, None] * np.cos(a)[:, None] + side[:, None] * np.sin(a)[:, None] * 0.94)
    uv = np.stack(np.broadcast_arrays(way[:, None], a[None] / (2 * np.pi)), -1)
    body.grid(p[:, None] + round_, uv, closed=True)

    # fins along the back: blades that lean towards the tail, long and short by turns
    fins, s, k = Pile(), 2.0, 0
    while s < way[-1] - 1.6:
        i = int(np.searchsorted(way, s))
        size = r[i] * (1.05 if k % 3 else 1.5) * rnd.uniform(.9, 1.1)
        root = p[i] + back[i] * r[i] * .9
        tip = root + back[i] * size - t[i] * size * rnd.uniform(.75, 1.0)
        ahead = p[min(i + 9, n - 1)] + back[min(i + 9, n - 1)] * r[i] * .86
        behind = p[max(i - 9, 0)] + back[max(i - 9, 0)] * r[i] * .86
        u = np.linspace(0, 1, 9)[:, None]
        front = (1 - u) ** 2 * ahead + 2 * u * (1 - u) * (root + back[i] * size * .75) + u ** 2 * tip
        rear = (1 - u) ** 2 * behind + 2 * u * (1 - u) * (root + back[i] * size * .22 - t[i] * size * .35) + u ** 2 * tip
        middle = (front + rear) / 2
        thick = side[i] * .09 * r[i] * (1 - u)
        fins.grid(np.stack([front, middle + thick, rear, middle - thick], 1), closed=True)
        s += r[i] * .62 + .12
        k += 1
    # the end of the tail: long hair
    for _ in range(26):
        i = rnd.integers(0, 90)
        out = back[i] * rnd.uniform(-1, 1) - t[i] * rnd.uniform(.6, 1.6) + side[i] * rnd.uniform(-.3, .3)
        long = rnd.uniform(1.6, 4.2)
        fins.strand([p[i], p[i] + out * long * .4, p[i] + out * long * .75 + [long * .25, 0, long * .1], p[i] + out * long + [long * .6, 0, long * .05]], .16, thick_at=.2)

    # the head, in its own measure: x along the snout, y up, z to the side
    ahead = np.array([-0.94, 0, -0.34])
    up = np.array([-0.34, 0, 0.94])
    deep = np.array([0, 1.0, 0])
    turn = 0.24                                                     # a little towards us
    fore = ahead * math.cos(turn) - deep * math.sin(turn)
    wide = ahead * math.sin(turn) + deep * math.cos(turn)
    size, neck = 1.60, p[-1] + t[-1] * .5
    head = lambda x, y, z=0.0: neck + (fore * x + up * y + wide * z) * size

    def loft(rows, sides=28):
        """Slices along the snout: x, middle, half its height, half its width."""
        rows, _ = smooth([(x, y, h, w) for x, y, h, w in rows], 46)
        b = np.linspace(0, 2 * np.pi, sides, endpoint=False)
        body.grid(np.array([[head(x, y + max(h, .01) * math.sin(c), max(w, .01) * math.cos(c)) for c in b] for x, y, h, w in rows]), closed=True)

    loft([(-1.5, -.08, .78, .80), (-.8, .06, .92, .92), (-.1, .22, .94, .92), (.45, .30, .80, .80), (.95, .22, .56, .62), (1.6, .10, .43, .54),
          (2.3, .03, .37, .50), (2.85, .10, .41, .47), (3.2, .02, .30, .34), (3.38, -.08, .04, .05)])
    loft([(-1.0, -.45, .46, .60), (-.2, -.66, .42, .62), (.6, -.92, .28, .52), (1.4, -1.16, .21, .42), (2.1, -1.34, .19, .34), (2.6, -1.38, .16, .24), (2.8, -1.32, .03, .04)])
    for z in (-1, 1):                                               # teeth, brows, nostrils
        for k in range(7):
            x = 1.15 + k * .30
            long = (.34 if k in (1, 5) else .2)
            body.strand([head(x, -.22 + .02 * k, z * (.46 - .02 * k)), head(x + .05, -.26 - long * .6, z * .42), head(x - .02, -.28 - long, z * .4)], .075, 6, 1)
            if k < 6:
                body.strand([head(x, -1.02 - k * .045, z * (.38 - .03 * k)), head(x + .04, -.98 - k * .045 + long * .5, z * .36), head(x - .02, -.94 - k * .045 + long, z * .34)], .06, 6, 1)
        body.strand([head(1.05, .55, z * .5), head(.55, .98, z * .66), head(-.1, 1.12, z * .74), head(-.9, 1.34, z * .8)], .24, 12, 1, 8, .3)
        body.strand([head(2.75, .42, z * .25), head(3.0, .60, z * .28), head(2.72, .74, z * .3)], .16, 8, 1)
        # horns: one long sweep and two points on it
        x0 = -.35 if z < 0 else -.15
        horn = [head(x0, .80, z * .5), head(x0 - .55, 1.75, z * .8), head(x0 - 1.5, 2.6, z * 1.0), head(x0 - 1.9, 3.7, z * 1.1), head(x0 - 1.5, 4.9, z * 1.2)]
        body.strand(horn, .44, 30, 1, 10, .04)
        body.strand([horn[1], horn[1] + (up * .75 + fore * .35) * size, horn[1] + (up * 1.55 + fore * .35) * size], .26, 14, 1)
        body.strand([horn[2], horn[2] + (up * .55 - fore * .55) * size, horn[2] + (up * 1.25 - fore * .95) * size], .22, 14, 1)
        # whiskers: far out ahead, then back on the wind
        sway = .5 if z < 0 else -.3
        body.strand([head(2.9, .0, z * .42), head(4.3, -.1 + sway * .5, z * .9), head(5.1, -1.5 + sway, z * 1.2), head(4.2, -3.2 + sway, z * 1.3), head(2.4, -3.9 + sway * 1.8, z * 1.3), head(.4, -3.5 + sway * 2.4, z * 1.2)], .085, 60, 1, 6)
    ball = Pile()                                                   # the eye
    b = np.linspace(0, np.pi, 9)
    ball.grid(np.array([[head(.78 + .15 * math.cos(q), .44 + .085 * math.sin(q) * math.cos(c), -.72 + .10 * math.sin(q) * math.sin(c)) for c in np.linspace(0, 2 * np.pi, 12, endpoint=False)] for q in b]), closed=True)

    # hair behind the head and down the neck, all of it blown to the right
    hair = Pile()
    wind = np.array([1.0, 0, .10])
    for k in range(150):
        if k < 74:
            root = head(rnd.uniform(-1.6, -.5), rnd.uniform(-.7, .95), rnd.uniform(-.8, .8))
            out = up * rnd.uniform(-.5, 1.0) - fore * rnd.uniform(.4, 1.2)
            long = rnd.uniform(2.6, 6.0)
        else:
            i = n - 1 - int(rnd.uniform(0, 1) ** 1.3 * 150)
            root = p[i] + (back[i] * rnd.uniform(.3, 1) + side[i] * rnd.uniform(-.6, .6)) * r[i] * .9
            out = back[i] * rnd.uniform(.7, 1.2) - t[i] * rnd.uniform(.3, 1.0)
            long = rnd.uniform(1.6, 3.8)
        wave = np.array([0, 0, 1.0]) * rnd.uniform(-.22, .22) * long
        hair.strand([root, root + out * long * .28, root + out * long * .45 + wind * long * .30 + wave, root + out * long * .5 + wind * long * .66 - wave * .6, root + out * long * .5 + wind * long + wave * .8],
                    rnd.uniform(.12, .24), 20, .45, 5, .25)
    for k in range(18):                                             # the beard
        root, long = head(rnd.uniform(-.2, 1.8), -1.15, rnd.uniform(-.4, .4)), rnd.uniform(.9, 2.2)
        hair.strand([root, root - up * long * .5 + wind * long * .1, root - up * long * .85 + wind * long * .5, root - up * long * .95 + wind * long], .13, 12, .5, 5, .2)

    for root, knee, heel, toes, near, scale in LEGS:                 # thigh, shin, foot and four claws like a bird's
        root, knee, heel, toes = (at(*q, FAR + d) for q, d in ((root, near * .3), (knee, near), (heel, near * 1.1), (toes, near * 1.2)))
        q, _ = smooth([(*root, 1.25), (*(root * .5 + knee * .5), .98), (*knee, .56), (*(knee * .5 + heel * .5), .46), (*heel, .30), (*(heel * .4 + toes * .6), .30), (*toes, .34)], 50)
        body.tube(q[:, :3], q[:, 3] * scale, 16, 1)
        way = (toes - heel) / np.linalg.norm(toes - heel)
        over = np.cross(way, [0, 1.0, 0])                           # in the picture, across the foot
        for c, turned in enumerate((-.75, -.2, .35, .95)):
            to = way * math.cos(turned) + over * math.sin(turned) + np.array([0, (-.5, -.2, .2, .5)[c], 0])
            curl = -over if over[2] > 0 else over
            body.strand([toes, toes + to * 1.0 * scale - curl * .12, toes + to * 1.9 * scale + curl * .10, toes + to * 2.35 * scale + curl * .85], .30 * scale, 16, 1, 8, .05)
        body.strand([heel, heel - way * .7 * scale, heel - way * 1.2 * scale + (curl * .8)], .22 * scale, 10, 1, 8)
        for k in range(5):                                          # hair at the knee
            hair.strand([knee, knee - way * rnd.uniform(.3, .8) + wind * .5, knee + wind * rnd.uniform(1.0, 2.2) + [0, 0, rnd.uniform(-.3, .5)]], .13, 10, .5, 5, .2)
    body.make("dragon", skin)
    fins.make("fins", mane)
    hair.make("hair", mane)
    ball.make("eye", eye)


# ------------------------------------------------------------------------------------------------ the plain
def bumps(x, y, seed, wide):
    """Soft noise: a few waves in every direction."""
    g, out = np.random.default_rng(seed), 0
    for k in range(9):
        a, w, f = g.uniform(0, 2 * np.pi), wide * g.uniform(.5, 1.6), g.uniform(0, 2 * np.pi)
        out = out + np.sin((x * np.cos(a) + y * np.sin(a)) / w * 2 * np.pi + f)
    return out / 4.2


AWAY = 34.0                                                         # the two people
KNOLL = np.array([(1000 - W / 2) / W * FIELD * AWAY, AWAY])


def ground(x, y):
    swell = bumps(x, y, 11, 46) * np.clip((y - 6) / 60, 0, 1) * .75
    return swell - .25 + 1.05 * np.exp(-(((x - KNOLL[0]) / 6.5) ** 2 + ((y - KNOLL[1]) / 5.0) ** 2))


def grass(material, count):
    """Every blade a ribbon of five parts, bent by gusts that run over the field."""
    y = 2.6 * np.exp(rnd.random(count) * math.log(230 / 2.6))
    x = (rnd.random(count) - .5) * FIELD * y * 1.12
    near = np.hypot((x - KNOLL[0]) / 3.0, (y - KNOLL[1]) / 3.0) < 1
    tall = rnd.uniform(.42, .92, count) * (1 + .18 * bumps(x, y, 5, 9)) * np.where(near, .42, 1) * np.clip(.6 + y / 14, .6, 1)
    gust = np.clip(.5 + .5 * bumps(x * .55, y, 3, 13), 0, 1)
    lean = np.radians(12 + 62 * gust ** 1.3 + rnd.normal(0, 9, count))
    turn = rnd.normal(0, .5, count)
    wide = np.maximum(rnd.uniform(.006, .012, count), y * FIELD / W * .62)
    u = np.linspace(0, 1, 6)[None]
    out = tall[:, None] * np.sin(lean[:, None] * u ** .8) * u
    z = ground(x, y)[:, None] + tall[:, None] * u * np.cos(lean[:, None] * u * .85)
    px, py = x[:, None] + out * np.cos(turn)[:, None], y[:, None] - out * np.sin(turn)[:, None]
    half = wide[:, None] * (1 - u ** 1.6 * .94)
    face = rnd.normal(0, .6, count)
    fx, fy = (half * np.cos(face)[:, None]), (half * np.sin(face)[:, None])
    left, right = np.stack([px - fx, py - fy, z], -1), np.stack([px + fx, py + fy, z], -1)
    verts = np.stack([left, right], 2)                              # blade, step, side
    m = verts.shape[1]
    start = np.arange(count)[:, None] * m * 2
    step = np.arange(m - 1)[None] * 2
    faces = np.stack([start + step, start + step + 1, start + step + 3, start + step + 2], -1).reshape(-1, 4)
    pile = Pile()
    pile.verts, pile.faces, pile.count = [verts.reshape(-1, 3)], [faces], count * m * 2
    pile.uvs = [np.stack(np.broadcast_arrays(u[:, :, None], rnd.random(count)[:, None, None], ), -1).repeat(2, 2).reshape(-1, 2)]
    return pile.make("grass", material)


def plumes(material):
    """Silver grass: tall stems whose feathery heads stream in the wind."""
    pile = Pile()
    for k in range(84):
        y = rnd.uniform(5.5, 24)
        px = rnd.uniform(1080, 1640) if k % 5 else rnd.uniform(620, 1080)
        x, tall = (px - W / 2) / W * FIELD * y, rnd.uniform(1.15, 1.95)
        if 830 < px < 1100:                                          # nothing before the two people
            continue
        g, lean = float(ground(x, y)), rnd.uniform(.25, .6)
        stem, _ = smooth([(x, y, g), (x + tall * lean * .15, y, g + tall * .45), (x + tall * lean * .5, y, g + tall * .85), (x + tall * lean * 1.05, y, g + tall * 1.08)], 24)
        pile.tube(stem, np.linspace(.008, .003, 24), 5)
        for _ in range(120):
            i = int(rnd.uniform(.60, 1) * 23)
            long = rnd.uniform(.12, .34) * tall * .62
            rise, out = rnd.uniform(-.1, .75), rnd.normal(0, .25)
            q = stem[i]
            pile.strand([q, q + np.array([long * .35, out * long * .4, rise * long * .5]), q + np.array([long * .75, out * long * .8, rise * long * .45]), q + np.array([long * 1.1, out * long, rise * long * .1])],
                        .0042, 7, 1, 3, .3)
    return pile.make("plumes", material)


def people(material):
    """Two who have stopped to look up. One has a long coat and long hair, the other a sword on the back."""
    pile = Pile()
    for px, tall, coat in ((972, 1.86, True), (1034, 1.66, False)):
        x, y = (px - W / 2) / W * FIELD * AWAY, AWAY + (0 if coat else .4)
        g, h = float(ground(x, y)), tall / 1.8
        put = lambda a, b, c=0.0: np.array([x + a * h, y + c * h, g + b * h])
        for z in (-1, 1):
            pile.strand([put(.10 * z, 0), put(.11 * z, .45), put(.08 * z, .92)], .10 * h, 12, 1, 10, .9)
            pile.strand([put(.19 * z, 1.42), put(.26 * z, 1.16), put(.23 * z + (.02 if coat else 0), .86)], .075 * h, 12, 1, 8)
        body, _ = smooth([(*put(0, .85), .15), (*put(0, 1.10), .145), (*put(0, 1.36), .20), (*put(0, 1.48), .15), (*put(0, 1.56), .062)], 24)
        pile.tube(body[:, :3], body[:, 3] * h, 14, .7)
        skull, _ = smooth([(*put(-.01, 1.54), .06), (*put(-.02, 1.62), .10), (*put(-.03, 1.72), .118), (*put(-.03, 1.80), .09), (*put(-.03, 1.85), .02)], 16)
        pile.tube(skull[:, :3], skull[:, 3] * h, 14)
        if coat:
            for k in range(26):                                     # the coat: broad strips from the shoulders, the hem in the wind
                s = k / 25
                a = -.19 + .38 * s
                blow = .10 + .55 * s ** 1.4
                pile.strand([put(a, 1.46, -.10), put(a * 1.15 + blow * .06, 1.05, -.12), put(a * 1.35 + blow * .45, .60, -.12), put(a * 1.4 + blow * 1.05, .26 + .22 * s, -.1)], .055 * h, 14, .5, 6, .75)
            for k in range(22):
                s = k / 21
                pile.strand([put(-.03 + .05 * s, 1.80 - .1 * s, .02), put(.10, 1.72 - .10 * s), put(.30 + .1 * s, 1.60 - .16 * s), put(.62 + rnd.uniform(-.1, .1), 1.56 - .22 * s)], .034 * h, 14, .8, 5, .2)
        else:
            for k in range(16):
                b = k / 15 * 2.6 + .25
                pile.strand([put(-.03, 1.74), put(-.03 + .11 * math.cos(b), 1.74 + .12 * math.sin(b)), put(.03 + .20 * math.cos(b), 1.77 + .17 * math.sin(b))], .05 * h, 8, 1, 6, .3)
            pile.strand([put(-.30, 1.62, -.16), put(0, 1.18, -.16), put(.34, .66, -.16)], .036 * h, 12, .7, 6, .5)
            pile.strand([put(-.24, 1.46, -.16), put(-.20, 1.53, -.16), put(-.12, 1.58, -.16)], .03 * h, 6, 1, 6, .5)
            for k in range(8):                                      # a scarf
                pile.strand([put(.05, 1.52 - .01 * k), put(.22, 1.50 - .02 * k), put(.42, 1.46 - .02 * k + .03), put(.66, 1.50 - .035 * k)], .03 * h, 12, .5, 5, .3)
    pile.make("people", material)


# ------------------------------------------------------------------------------------------------ light and colour
def material(name, build):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nodes, links = m.node_tree.nodes, m.node_tree.links
    nodes.clear()
    out = nodes.new("ShaderNodeOutputMaterial")

    def node(kind, inputs=None, **fields):
        made = nodes.new("ShaderNode" + kind)
        for key, value in fields.items():
            setattr(made, key, value)
        for key, value in (inputs or {}).items():
            if hasattr(value, "links") and hasattr(value, "is_output"):
                links.new(value, made.inputs[key])
            else:
                made.inputs[key].default_value = value
        return made

    links.new(build(node), out.inputs["Surface"])
    return m


def colour(text, a=1.0):
    """An sRGB colour as Blender counts it."""
    rgb = [int(text[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return (*(c / 12.92 if c <= .04045 else ((c + .055) / 1.055) ** 2.4 for c in rgb), a)


def hazed(node, surface, low, high, most, tint):
    """The air in front of far things: thicker near the ground."""
    z = node("SeparateXYZ", {0: node("NewGeometry").outputs["Position"]}).outputs["Z"]
    part = node("MapRange", {"Value": z, "From Min": low, "From Max": high, "To Min": most, "To Max": .035}, interpolation_type="SMOOTHSTEP").outputs[0]
    return node("MixShader", {0: part, 1: surface, 2: node("Emission", {"Color": tint, "Strength": 1.0}).outputs[0]}).outputs[0]


def skin(node):
    uv = node("Mapping", {"Vector": node("TexCoord").outputs["UV"], "Scale": (2.6, 26, 1)}).outputs[0]
    scales = node("TexVoronoi", {"Vector": uv, "Scale": 1.0, "Randomness": .35}, feature="SMOOTH_F1").outputs["Distance"]
    bump = node("Bump", {"Height": scales, "Strength": .75, "Distance": .16}, invert=True).outputs[0]
    s = node("BsdfPrincipled", {"Base Color": colour("#2A1712"), "Roughness": .36, "Metallic": .25, "Normal": bump, "Specular IOR Level": .7}).outputs[0]
    return hazed(node, s, 3.0, 17.0, .30, colour("#8A3320"))


def mane(node):
    s = node("BsdfPrincipled", {"Base Color": colour("#3A1A12"), "Roughness": .45}).outputs[0]
    thin = node("BsdfTranslucent", {"Color": colour("#8E3A22")}).outputs[0]
    return hazed(node, node("MixShader", {0: .32, 1: s, 2: thin}).outputs[0], 3.0, 17.0, .30, colour("#8A3320"))


def blade(node):
    uv = node("SeparateXYZ", {0: node("TexCoord").outputs["UV"]}).outputs
    tone = node("Mix", {0: uv["Y"], 6: colour("#4A3A1C"), 7: colour("#7A5A2A")}, data_type="RGBA").outputs[2]          # 6, 7 and 2 are its colours
    lit = node("Mix", {0: uv["X"], 6: colour("#0A0706"), 7: tone}, data_type="RGBA").outputs[2]
    s = node("MixShader", {0: .55, 1: node("BsdfDiffuse", {"Color": lit}).outputs[0], 2: node("BsdfTranslucent", {"Color": lit}).outputs[0]}).outputs[0]
    shine = node("MixShader", {0: .06, 1: s, 2: node("BsdfGlossy", {"Color": colour("#FFC890"), "Roughness": .35}).outputs[0]}).outputs[0]
    away = node("CameraData").outputs["View Z Depth"]
    part = node("MapRange", {"Value": away, "From Min": 25.0, "From Max": 210.0, "To Min": 0.0, "To Max": .80}, interpolation_type="SMOOTHSTEP").outputs[0]
    return node("MixShader", {0: part, 1: shine, 2: node("Emission", {"Color": colour("#6E2A1B"), "Strength": 1.0}).outputs[0]}).outputs[0]


def feather(node):
    c = colour("#E8C49A")
    return node("MixShader", {0: .7, 1: node("BsdfDiffuse", {"Color": c}).outputs[0], 2: node("BsdfTranslucent", {"Color": c}).outputs[0]}).outputs[0]


def lamp(kind, place, aim, power, tint, size):
    from mathutils import Vector
    data = bpy.data.lights.new("lamp", kind)
    data.energy, data.color = power, colour(tint)[:3]
    if kind == "SUN":
        data.angle = size
    else:
        data.shape, data.size = "DISK", size
    thing = bpy.data.objects.new("lamp", data)
    thing.location = place
    thing.rotation_euler = (Vector(aim) - Vector(place)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.collection.objects.link(thing)


def main():
    given = sys.argv[sys.argv.index("--") + 1:]
    out, scale, samples = given[0], int(given[1]) if len(given) > 1 else 100, int(given[2]) if len(given) > 2 else 192
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    dragon(material("skin", skin), material("mane", mane), material("eye", lambda node: node("Emission", {"Color": colour("#FFB43C"), "Strength": 7.0}).outputs[0]))
    grass(material("blade", blade), 520000)
    plumes(material("feather", feather))
    people(material("people", lambda node: node("BsdfPrincipled", {"Base Color": colour("#1A0F0C"), "Roughness": .7}).outputs[0]))
    earth = Pile()
    x, y = np.meshgrid(np.linspace(-.6, .6, 160), np.geomspace(1.2, 320, 260))
    earth.grid(np.stack([x * y * FIELD, y, ground(x * y * FIELD, y) - .02], -1))
    earth.make("earth", material("earth", lambda node: blade(node)))

    sun = at(*SUN, 118)
    lamp("SUN", at(*SUN, 300) + [0, 0, 26], at(900, 640, 12), 5.2, "#FF9A5C", .10)                  # over the grass, from behind
    lamp("AREA", sun, at(1300, 300, 88), 52000, "#FF8A48", 16)                                      # inside the coil
    lamp("AREA", at(1130, -260, 128), at(1200, 200, 98), 42000, "#FFB074", 40)                      # an edge of light from above
    lamp("AREA", at(500, 60, 60), at(1150, 300, 100), 5200, "#8C6FA8", 40)                          # the last of the day on what faces us
    world = bpy.data.worlds.new("world")
    scene.world = world
    world.use_nodes = True
    tree = world.node_tree
    tree.nodes.clear()
    dim = tree.nodes.new("ShaderNodeBackground")
    dim.inputs[0].default_value, dim.inputs[1].default_value = colour("#4A2430"), .10
    tree.links.new(dim.outputs[0], tree.nodes.new("ShaderNodeOutputWorld").inputs[0])

    eye = bpy.data.cameras.new("eye")
    eye.sensor_width, eye.lens = 36, 36 / FIELD
    eye.shift_y, eye.clip_end = (HORIZON - H / 2) / W, 2000
    camera = bpy.data.objects.new("eye", eye)
    camera.location, camera.rotation_euler = (0, 0, EYE), (math.pi / 2, 0, 0)
    bpy.context.collection.objects.link(camera)
    scene.camera = camera

    scene.render.engine = "CYCLES"
    cycles = bpy.context.preferences.addons["cycles"].preferences
    for kind in ("OPTIX", "CUDA", "HIP", "METAL"):
        try:
            cycles.compute_device_type = kind
            cycles.get_devices()
            for device in cycles.devices:
                device.use = device.type != "CPU"
            scene.cycles.device = "GPU"
            break
        except TypeError:
            continue
    scene.cycles.samples, scene.cycles.use_denoising = samples, True
    scene.cycles.max_bounces, scene.cycles.transparent_max_bounces = 5, 4
    scene.render.resolution_x, scene.render.resolution_y, scene.render.resolution_percentage = W, H, scale
    scene.render.film_transparent = True
    scene.view_settings.view_transform = "Standard"
    scene.render.image_settings.file_format, scene.render.image_settings.color_mode, scene.render.image_settings.color_depth = "PNG", "RGBA", "16"
    scene.render.filepath = out
    bpy.ops.render.render(write_still=True)


main()
