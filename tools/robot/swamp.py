"""The swamp in the jungle: eight logs float there, all four cells long and lying east to west. Whoever walks on one rolls it
north or south; at another log or at the bank one steps over. The way is worked out from where the logs lie."""
from collections import deque

MAP, LOG = 0x450, 65
OBJECTS, LEADER = 0x80116FB0, 0x801172AF
RIDING, MUD = 0x12, 0x40
WAYS = {0: (0, -1), 2: (1, 0), 4: (0, 1), 6: (-1, 0)}


def _logs(g):
    """Where the logs lie: (slot, x, z). A log covers the cells x + 1 to x + 4 of row z."""
    return [(p["slot"], round(p["x"]), p["z"] + 0.25) for p in g.people() if p["kind"] == "thing" and p["type"] == LOG]


def _on(g):
    """The log the leader stands on, once standing still there."""
    o = g.read(OBJECTS + g.u8(LEADER) * 0xFC, 16)
    return o[8] if tuple(o[4:7]) == (RIDING, 1, 0) else None


def way(g, to):
    """From where the party stands to one of these cells: [(cell to go to, direction), direction, ...], or None."""
    w, h, codes = g.ground()
    logs = _logs(g)
    xs = [x for _, x, _ in logs]

    def walk(x, z):
        return 0 <= x < w and 0 <= z < h and codes[z * w + x] >> 4 in (0, 10, 12, 14)

    def moves(zs, i):
        x, z = xs[i], zs[i]
        for d, (a, b) in WAYS.items():
            other = next((k for k in range(len(xs)) if k != i and zs[k] == z + b and abs(x + a - xs[k]) <= 3), None)
            shore = [((x + 5 if a > 0 else x), z)] if a else [(x + k, z + b) for k in (2, 3, 1, 4)]
            land = next((c for c in shore if walk(*c)), None)
            if other is not None and not (a and land):
                yield d, (zs, other)
            elif land:
                yield d, land
            elif b and all(0 <= z + b < h and codes[(z + b) * w + x + k] == MUD for k in (1, 2, 3, 4)):
                yield d, (zs[:i] + (z + b,) + zs[i + 1:], i)

    zs, came, queue = tuple(round(z) for _, _, z in logs), {}, deque()
    for c in sorted(g.reach()):
        for i, x in enumerate(xs):
            for d, (a, b) in WAYS.items():
                if c[1] + b == zs[i] and x + 1 <= c[0] + a <= x + 4 and (zs, i) not in came:
                    came[zs, i] = None, (c, d)
                    queue.append((zs, i))
    while queue:
        at = queue.popleft()
        for d, n in moves(*at):
            if n not in came:
                came[n] = at, d
                if n in to:
                    out = []
                    while n:
                        n, d = came[n]
                        out.append(d)
                    return out[::-1]
                if isinstance(n[0], tuple):  # a log; at another bank the search ends
                    queue.append(n)
    return None


def cross(g, *to):
    """Over the logs to one of these cells. True there."""
    plan = way(g, set(to))
    if not plan:
        return False
    (cell, first), rest = plan[0], plan[1:]
    if not g.go(cell):
        return False
    for _ in range(100):                     # getting on takes a moment
        if _on(g) is not None:
            break
        g.step(4, *(g.arrows(first) if g.state()["free"] else ()))
    else:
        return False
    for d in rest:
        was = _logs(g), _on(g)
        g.step(4, *g.arrows(d))
        for _ in range(100):                 # until the log lies still, or the party stands on the next one, or on land
            if g.state()["free"] or _on(g) is not None and all(z % 1 == 0 for _, _, z in _logs(g)):
                if g.state()["free"] or (_logs(g), _on(g)) != was:
                    break
                g.step(4, *g.arrows(d))
            else:
                g.step(4)
        else:
            return False
    g.step(20)
    return g.state()["free"] and g.state()["at"] in to


WEST, EAST, CHEST = ((13, 25), (13, 26), (13, 27)), ((32, 18), (32, 19)), (28, 22)


def play(g):
    """Over the swamp, by way of the treasure on a log. Once each way; later the robot looks about as always."""
    s = g.state()
    if s["map"] != MAP:
        g.waded = False
    if s["map"] != MAP or not s["free"] or getattr(g, "waded", False):
        return False
    g.waded = True                           # only when just come in
    done, side = g.__dict__.setdefault("swamped", set()), "west" if s["x"] < 16 else "east"
    if side in done:
        return False
    done.add(side)
    if side == "east" and not (g.go((36, 18)) and g.jump(6)):
        return True
    if cross(g, CHEST):
        for p in g.people():
            if p["kind"] == "person" and p["type"] == 9 and (round(p["x"]), round(p["z"])) == (30, 21):
                g.talk(p["slot"])
                g.play_on(600)
    cross(g, *(WEST if side == "east" else EAST))
    return True
