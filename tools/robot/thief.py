"""Catching the thief in his hideout. He is as fast as the party, twice as fast when it is near, so running after him
is no use. But he is easy to foresee: this is his own code (801F0804 of map 0472) as a model, and a search for the way
to run that ends with him in reach. Checked against the game on 168 of his turns, all of them right.

He looks round at every cell he comes to, if the leader is within 8 cells. In his mind he walks 7 steps ahead four
times, each time with another order of preferred directions, turning back where it goes no further, and he takes the
walk that ends farthest from the leader."""
import struct
from collections import deque

HIDEOUT = 0x472
ORDERS = [((1, 0), (0, 1), (0, -1), (-1, 0)), ((-1, 0), (0, -1), (0, 1), (1, 0)),
          ((0, 1), (-1, 0), (1, 0), (0, -1)), ((0, -1), (1, 0), (-1, 0), (0, 1))]
WAYS = [(0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1)]
STEP = 4                                               # frames of the game for one cell at a dash
SLOW, FAST = 2, 4                                      # his speed, in eighths of a cell for each frame


def far(a, b):
    """The game's own quick distance (801541E0)."""
    a, b = sorted((abs(int(a)), abs(int(b))), reverse=True)
    b += b >> 1
    return a - (a >> 5) - (a >> 7) + (b >> 2) + (b >> 6)


def where(thief):
    """He is (cell, next cell, eighths of the way, speed)."""
    a, b, gone, _ = thief
    return a[0] + (b[0] - a[0]) * gone / 8, a[1] + (b[1] - a[1]) * gone / 8


class Model:
    def __init__(self, free, moves):
        """free: the cells he can use. moves: {cell: [(next cell, way)]} for the leader."""
        self.free, self.moves, self.known = free, moves, {}

    def walks(self, at, shut):
        """His four walks from this cell, as (where it ends, first step). None when he is shut in."""
        if (at, shut) not in self.known:
            self.known[at, shut] = self._walks(at, shut)
        return self.known[at, shut]

    def _walks(self, at, shut):
        out = []
        for order in ORDERS:
            path = [at]
            while len(path) < 8:
                x, z = path[-1]
                step = next((c for c in ((x + a, z + b) for a, b in order) if c in self.free and c not in shut and c not in path[:-1]), None)
                if step is None and len(path) == 1:
                    return None
                path.append(step or path[-2])
            last = max(i for i in range(8) if path[i] == at)
            out.append((path[7], path[last + 1] if last < 7 else at))
        return out

    def flee(self, leader, at, shut):
        """Where he goes next from this cell, and how fast; None: he stays."""
        away = far((leader[0] - at[0]) * 65536, (leader[1] - at[1]) * 65536)
        walks = self.walks(at, shut) if away <= 8 * 65536 else None
        if not walks:
            return None
        ends = [far((leader[0] - x) * 256, (leader[1] - z) * 256) for (x, z), _ in walks]
        step = walks[ends.index(max(ends))][1]
        return None if step == at else (step, SLOW if away > 4 * 65536 else FAST)

    def after(self, a, b, thief, frames=STEP):
        """The thief after so many frames of the leader's step from cell a to b."""
        at, to, gone, speed = thief
        for f in range(1, frames + 1):
            if to == at:
                new = self.flee((a[0] + (b[0] - a[0]) * f / STEP, a[1] + (b[1] - a[1]) * f / STEP), at, frozenset((a, b)))
                (to, speed), gone = new or (at, speed), 0
            if to != at:
                gone += speed
                if gone >= 8:
                    at, gone = to, 0
        return at, to, gone, speed

    def reach(self, a, b, way, thief):
        """Does CROSS get him on the frame the leader comes from a to b? Straight ahead or to either side, within a cell."""
        x, z = where(self.after(a, b, thief))
        return any(abs(b[0] + WAYS[(way + o) % 8][0] - x) < 1 and abs(b[1] + WAYS[(way + o) % 8][1] - z) < 1 for o in range(-2, 3))

    def plan(self, leader, thief, limit=400000):
        """The shortest way to get him: [(cell, thief)], with CROSS on the last cell. [] without one."""
        came, queue = {(leader, thief): None}, deque([(leader, thief)])
        while queue and len(came) < limit:
            s = queue.popleft()
            for cell, way in *self.moves.get(s[0], ()), (s[0], None):
                new = cell, self.after(s[0], cell, s[1])
                if way is not None and self.reach(s[0], cell, way, s[1]):
                    path = [new]
                    while s:
                        path.append(s)
                        s = came[s]
                    return path[::-1]
                if new not in came:
                    came[new] = s
                    queue.append(new)
        return []


def model(g, slot):
    """The model for the map as it is now. The leader keeps off the cells next to a barrel: he would push it."""
    s, came = g.state(), g._search()[0]
    ground, floor = g._ground[1], s["layer"]
    width, height, codes = ground.floor(floor)
    shut = {(round(p["x"]), round(p["z"])) for p in g.people() if p["kind"] == "person" and p["slot"] != slot}
    near = {(x + a, z + b) for x, z in shut for a, b in ((0, 1), (1, 0), (0, -1), (-1, 0))}
    free = {(x, z) for x in range(width) for z in range(height) if not codes[z * width + x]} - shut
    closed, walls = {(x, z, floor) for x, z in shut}, g.walls.get(g._ground[0], set())
    moves = {c: [(n[:2], d) for n, d in ground.steps((*c, floor), (), closed, walls) if n[2] == floor and d < 8 and n[:2] in free - near]
             for c in {p[:2] for p in came if p[2] == floor} | free}
    return Model(free, moves)


def catch(g):
    bits, s = g.story().get(5, ()), g.state()
    if (s["map"], s["section"]) != (HIDEOUT, 1) or 22 not in bits or 23 in bits or not s["free"]:
        return False
    slot = next((p["slot"] for p in g.people() if p["kind"] == "person" and p["type"] == 1), None)
    if slot is None:
        return False
    base = g.PEOPLE + 200 * slot

    def thief():
        o = g.read(base, 200)
        x, z, a, b = (struct.unpack_from("<i", o, k)[0] / 65536 for k in (12, 20, 0x9C, 0xA4))
        to, gone = (round(a), round(b)), abs(a - x) + abs(b - z)
        if not o[0x4E]:
            return (round(x), round(z)), (round(x), round(z)), 0, SLOW
        return (to[0] - (x < a) + (x > a), to[1] - (z < b) + (z > b)), to, round((1 - gone) * 8), FAST if o[0x4F] == 5 else SLOW

    if not g.u8(base + 6):                   # he has not seen the party yet; the game explains itself first
        x, z = thief()[0]
        g.go((x, z + 2), (x, z - 2), (x + 2, z), (x - 2, z))
        return True
    g.tick()
    m, plan, way = model(g, slot), [], None            # way: the direction held, None: standing
    for _ in range(4000):
        s = g.state()
        if not s["free"]:
            return True
        if s["x"] % 1 or s["z"] % 1:
            g.tick(1, *held)
            continue
        g.quiet()
        here, him = (int(s["x"]), int(s["z"])), thief()
        # a dash fixes its next step on the way in, so the step after that is the one to choose
        to = next((c for c, d in m.moves[here] if d == way), here)
        if to != here and m.reach(here, to, way, him):
            g.tick(3, *held)
            g.tick(1, *held, "CROSS")
            g.tick(2)
            way = None
            continue
        then = m.after(here, to, him) if to != here else him
        plan = plan[plan.index((to, then)):] if (to, then) in plan else m.plan(to, then)
        if len(plan) < 2:
            return False
        new = next((d for c, d in m.moves[to] if c == plan[1][0]), None)
        held = (g.button(4), *g.arrows(new)) if new is not None else ()
        if to == here:                       # from a stand it takes a moment
            for _ in range(12):
                g.tick(1, *held)
                now = g.state()
                if new is None or (now["x"], now["z"]) != (s["x"], s["z"]):
                    break
        else:
            g.tick(1, *held)
        way = new
    return False
