"""The Tower of Wind: ledges the party jumps from. With the wind it lands one floor higher, without it one lower. The map
keeps two lists of the ledges for each of its parts, where one stands and where one is in the air, in the same order."""
import struct

TOWER, STAIR, MILL = 0x453, 0x452, 0x1018
LEDGES = {0: (0x801F33F8, 0x801F332C), 3: (0x801F344C, 0x801F3380), 6: (0x801F34AC, 0x801F33E0)}
LEADER, PARTY = 0x801172AF, 0x80116FB0                 # +4 of a member: what they do, 14 on the stair
WIND, FLIES = 0x801F34E8, 0x8011B7B2                   # 1 while it blows, three seconds at a time; 15 while the party jumps


def ledges(g):
    """[(which, (x, z, floor), which way to jump)] that can be walked to from here."""
    s, out = g.state(), []
    if s["map"] != TOWER or s["section"] not in LEDGES:
        return out
    high = g.heights()
    stand, air = (_rows(g, at) for at in LEDGES[s["section"]])
    for n, ((x, z, w, h, up), (ax, az, *_)) in enumerate(zip(stand, air)):
        way = {(0, -1): 0, (1, 0): 2, (0, 1): 4, (-1, 0): 6}.get(((ax > x) - (ax < x), (az > z) - (az < z)))
        cells = [c for c, there in high.items() if x <= c[0] < x + w and z <= c[1] < z + h and abs(there - up) < 1]
        if cells and way is not None:
            out.append((n, cells[0], way))
    return out


def _rows(g, at):
    rows = []
    while (row := g.read(at + 12 * len(rows), 12))[:4] != b"\xff" * 4:
        h, w, z, x, up = struct.unpack_from("<4Bi", row)
        rows.append((x, z, w, h, up / 65536))
    return rows


def leap(g, cell, way, wind):
    """Jump from there with the wind (1) or without it (0). True when the party did."""
    if not g.go(cell):
        return False
    for blows in 1 - wind, wind:                       # from the moment it begins or ends, so that it lasts
        for _ in range(400):
            if g.u8(WIND) == blows:
                break
            g.step(1)
    g.step(8)
    for _ in range(20):
        g.step(4, *g.arrows(way))
        if g.u8(FLIES) == 15:
            break
    else:
        return False
    for _ in range(200):
        g.step(5)
        if g.u8(FLIES) != 15 or g.state()["mode"] != "field":
            break
    return True


def stair(g):
    """The stair around the outside goes from one door to another; RIGHT and LEFT walk along it, UP goes in."""
    s, still = g.state(), 0
    if s["map"] != STAIR or s["mode"] != "field" or s["field"] or g.u8(PARTY + g.u8(LEADER) * 0xFC + 4) != 14:
        return False
    g.along = getattr(g, "along", None) or ("RIGHT" if s["z"] > 7 else "LEFT")
    for _ in range(300):
        g.step(10, g.along if still < 3 else "UP")
        now = g.state()
        if now["map"] != STAIR or now["field"] == 4:   # through the door
            break
        if now["mode"] != "field" or now["field"]:
            return True                                # a fight half way: the same way after it
        still, s = still + ((now["x"], now["z"]) == (s["x"], s["z"])), now
    g.along = None
    return True


def sail(g):
    """The windmill on top: over its axle and out along the sail to the south, where a gondola hangs."""
    s = g.state()
    if s["map"] != MILL or getattr(g, "sailed", 0) > 1:
        return False
    g.sailed = getattr(g, "sailed", 0) + 1
    for way, there in (6, lambda s: s["x"] <= 2), (4, lambda s: s["z"] >= 24):
        for _ in range(60):
            s = g.state()
            if not s["free"] or there(s):
                break
            g.step(10, *g.arrows(way))
    return True
