"""The party's ship on the open sea. LEFT and RIGHT turn it, CIRCLE rows, TRIANGLE sends the boat ashore."""
import heapq
import math
import struct

SEA = 0x821
SHIP, LANDS = 0x80119404, 0x801F3D18         # +0xC x, +0x14 z; where one can go ashore: x, z, map, section, ... (16 bytes each)
SHIKK, LYP, HERB = 0, 1, 10                   # which of them; the herbs' island is there once someone has told about it (42.128)
HERBS = 0x238, 4


def _where(g):
    x, _, z = struct.unpack("<3i", g.read(SHIP + 0xC, 12))
    return x / 65536, z / 65536


def lands(g):
    """[(x, z, map, section)], the places where one can go ashore. The boat takes the party there from a cell away."""
    return list(struct.iter_unpack("<4H8x", g.read(LANDS, 16 * 12)))


def _course(g, start, to):
    """The cells from here to within one of there, over open water and away from the rocks where there is room."""
    w, h, codes = g.ground()
    near = [min((math.dist((0, 0), (a, b)) for a in range(-2, 3) for b in range(-2, 3)
                 if not (0 <= x + a < w and 0 <= z + b < h) or codes[(z + b) * w + x + a]), default=3) for z in range(h) for x in range(w)]
    came, queue = {start: None}, [(0, start)]
    cost = {start: 0}
    while queue:
        c, at = heapq.heappop(queue)
        if max(abs(at[0] - to[0]), abs(at[1] - to[1])) <= 1:
            break
        for a in (-1, 0, 1):
            for b in (-1, 0, 1):
                n = at[0] + a, at[1] + b
                if (a or b) and 0 <= n[0] < w and 0 <= n[1] < h and (near[n[1] * w + n[0]] > 0):
                    new = c + math.hypot(a, b) * (1 + 3 * max(0, 2.5 - near[n[1] * w + n[0]]))
                    if new < cost.get(n, 1e9):
                        cost[n], came[n] = new, at
                        heapq.heappush(queue, (new, n))
    else:
        return []
    out = []
    while at:
        out.append(at)
        at = came[at]
    return out[::-1]


def sail(g, to):
    """Row to this one of the lands and go ashore. True there, None when something began on the way."""
    (gx, gz, land, _), was, turn = lands(g)[to], _where(g), None
    course = _course(g, (int(was[0]), int(was[1])), (gx, gz))
    if not course:
        return False
    for _ in range(1500):
        s = g.state()
        if s["map"] != SEA or s["mode"] != "field":
            return s["map"] == land or None
        x, z = _where(g)
        if max(abs(int(x) - gx), abs(int(z) - gz)) <= 1:
            g.tap("TRIANGLE", 4, 90)
            if g.state()["map"] != SEA or g.state()["mode"] == "loading":
                return True
            g.play_on(300) if g.state()["mode"] == "message" else None
            continue
        i = min(range(len(course)), key=lambda i: math.dist((x, z), (course[i][0] + 0.5, course[i][1] + 0.5)))
        aim = course[min(i + 3, len(course) - 1)]
        want = math.atan2(aim[1] + 0.5 - z, aim[0] + 0.5 - x)
        if math.dist((x, z), was) > 0.02:    # which way it goes shows which way it points
            turn = (want - math.atan2(z - was[1], x - was[0]) + math.pi) % math.tau - math.pi
        was = x, z
        keys = ["CIRCLE"] if turn is None or abs(turn) < 1 else []
        if turn is not None and abs(turn) > 0.12:
            keys.append("RIGHT" if turn > 0 else "LEFT")
        g.step(8, *keys)
    return False


def pick(g):
    """The herbs on their island: Ryu cuts them with his sword."""
    s = g.state()
    if (s["map"], s["section"]) != HERBS or 12 in g.story().get(15, ()) or getattr(g, "cut", False):
        return False
    g.cut = True
    for p in g.people()[:2]:
        x, z = round(p["x"]), round(p["z"])
        for way, (a, b) in ((6, (1, 0)), (0, (0, 1)), (4, (0, -1)), (2, (-1, 0))):
            if (x + a, z + b) in g.reach() and g.skill((x + a, z + b), way, 0):
                g.play_on(900)
                if 12 in g.story().get(15, ()):
                    return True
    return True
