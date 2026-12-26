"""Barrels and the like in the way: Cray pushes them by walking into them. Which ones, and in what order, is worked out
first, on the game's own rules for a step."""
from collections import deque

from ground import WAYS

FRONT = 0x8011AD88                           # who of the party walks in front, then the others
CRAY, BARREL, SLOPE = 2, 128, 0x442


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


def roll(g, ball, d):
    """One push at a snowball: it rolls three cells, or falls into a crack. Where it is then, None in a crack or when it stays."""
    here = lambda: {p["slot"]: (p["x"], p["z"]) for p in g.people() if p["type"] == BARREL}
    slot = next((n for n, at in here().items() if at == ball), None)
    dx, dz = WAYS[d]
    stand = ball[0] - dx, ball[1] - dz
    if slot is None or not (g.go(stand) and g.lead(CRAY) and g.go(stand)):
        return None
    for _ in range(40):
        g.step(5, *g.arrows(d))
        if here().get(slot) != ball or g.state()["at"] != stand:
            break
    for _ in range(30):                      # it rolls slowly
        was = here().get(slot)
        g.step(12)
        if here().get(slot) == was:
            break
    g.play_on(600)
    now = here().get(slot)
    return now and (round(now[0]), round(now[1])) if now != ball else None


def slope(g):
    """Ice Peak: one ball fills the crack in the passage, another the wide crack before the way out."""
    for ball, d, times in ((42, 6), 6, 1), ((38, 23), 6, 2), ((30, 23), 6, 2), ((24, 19), 4, 1), ((24, 22), 6, 5):
        for _ in range(times):
            ball = roll(g, ball, d)
            if not ball:
                break
    return g.leave(0x805) is not False       # the balls are back in their places after the next visit


def clear(g, cells):
    """Push things aside until one of these cells can be reached. True when it can."""
    if g.state()["map"] == SLOPE:
        return slope(g)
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


ISLAND, ORB = 0x48C, (8, 19, 0)              # Ershin's dream


def island(g):
    """An island turns past a ledge, and an orb at the ledge stops it and lets it go. It stops at four places: at three
    only the way around it can be reached, at the fourth the top as well."""
    for n in range(16):
        if not g.go(ORB):
            return False
        g.face(2)
        g.tap("CROSS", 4, 90)                # it goes on to the next stop
        if max(g.heights().values()) > 6:
            return True
        g.tap("CROSS", 4, 50 + 25 * (n % 5))
    return False
