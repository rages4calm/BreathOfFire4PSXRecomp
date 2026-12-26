"""Barrels and the like in the way: Cray pushes them by walking into them. Which ones, and in what order, is worked out
first, on the game's own rules for a step."""
from collections import deque

from ground import WAYS

FRONT = 0x8011AD88                           # who of the party walks in front, then the others
CRAY, BARREL = 2, 128


def around(ground, start, shut, walls, goals=()):
    came, queue = {start}, deque([start])
    while queue:
        for n, _ in ground.steps(queue.popleft(), goals, shut, walls):
            if n not in came:
                came.add(n)
                queue.append(n)
    return came


def plan(g, cells, never=(), most=4000):
    """The pushes that open the way to one of these cells: [(barrel at, direction)], [] when it is open, None without a way."""
    g._search()
    ground, s = g._ground[1], g.state()
    walls = g.walls[g._ground[0]]
    people = [p for p in g.people() if p["kind"] == "person" and p["flags"] & 8]
    spot = lambda p: (round(p["x"]), round(p["z"]), p["layer"])
    boxes = frozenset(spot(p) for p in people if p["type"] == BARREL)
    others = {spot(p) for p in people if p["type"] != BARREL}
    seen, queue = set(), deque([((*s["at"], s["layer"]), boxes, [])])
    while queue and len(seen) < most:
        at, boxes, done = queue.popleft()
        shut = boxes | others
        came = around(ground, at, shut, walls, set(cells))
        if any(p[:2] in cells for p in came):
            return done
        if (key := (min(came), boxes)) in seen:
            continue
        seen.add(key)
        for b in boxes:
            for d in range(0, 8, 2):
                (dx, dz), n = WAYS[d], b[2]
                to, code = (b[0] + dx, b[1] + dz, n), ground.code((b[0] + dx, b[1] + dz, n))
                if (b[0] - dx, b[1] - dz, n) in came and to not in shut and (b, d) not in never and code >> 4 not in (1, 10, 15) \
                        and ground.edge(ground.code(b), code) and ground.level(b, to):
                    queue.append((b, boxes - {b} | {to}, done + [(b, d)]))
    return None


def clear(g, cells):
    """Push things aside until one of these cells can be reached. True when it can."""
    never = set()
    for _ in range(40):
        todo = plan(g, cells, never)
        if not todo:
            return todo is not None
        for _ in range(6):
            if g.u8(FRONT) == CRAY:
                break
            g.tap("L2", 4, 40)
        else:
            return False                     # Cray is not with them
        (b, d), (dx, dz) = todo[0], WAYS[todo[0][1]]
        if not g.go((b[0] - dx, b[1] - dz, b[2])):
            return False
        for _ in range(30):
            g.step(5, *g.arrows(d))
            if g.state()["at"] != (b[0] - dx, b[1] - dz):
                break
        g.step(40)
        if g.state()["at"] != b[:2]:
            never.add((b, d))
    return False
