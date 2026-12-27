"""Chasing the chickens of Pauk, and later the wild pigs, into the coop: maps 0x843 and the like (AREAE067).

Whoever is chased strolls about at random while the party is more than five cells off. Nearer than that they run: of four
short ways out they take the one that ends farthest from the party, which in the open is straight away from it along the
longer of the two axes. So stand behind them, on the side away from where they should go."""
import heapq

FIELDS = 0x843,
COOP = [(x, z) for x in range(27, 30) for z in range(26, 30)]          # in here they are caught
WAYS = (0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1)
OPEN = 0x00, 0x20, 0x21, 0x22


def _way(start, goals, cost, ways, last=None, turn=0):
    """The cheapest way from a cell to one of the goals, as directions. `turn`: what it costs to go on in another one."""
    best, came, queue = {(start, last): 0}, {}, [(0, start, last)]
    while queue:
        c, at, last = heapq.heappop(queue)
        if at in goals:
            out = []
            while (at, last) in came:
                out.insert(0, last)
                at, last = came[at, last]
            return out
        if c > best[at, last]:
            continue
        for i in ways:
            n = at[0] + WAYS[i][0], at[1] + WAYS[i][1]
            if (more := cost(at, n, i)) is not None and c + more + (last not in (None, i)) * turn < best.get((n, i), 1e9):
                best[n, i], came[n, i] = c + more + (last not in (None, i)) * turn, (at, last)
                heapq.heappush(queue, (best[n, i], n, i))
    return []


def play(g, frames=20000):
    """Drive the first of them home. True when the game is over."""
    if g.state()["map"] not in FIELDS or not (who := _quarry(g)):
        return False
    w, h, codes = g.ground()
    free = {(i % w, i // w) for i, code in enumerate(codes) if code in OPEN}
    began, push = g.frame, None
    while g.frame - began < frames and g.state()["map"] in FIELDS and g.state()["free"] and (who := _quarry(g)):
        s, there = g.state(), (round(who[0]), round(who[1]))
        # every turn means walking round them, so few of those
        way = _way(there, set(COOP), lambda at, n, i: 1 if n in free else None, (0, 2, 4, 6), push, 8)
        if not way:
            g.step(8)
            continue
        push = way[0]
        dx, dz = WAYS[push]

        def behind(c):                       # where the party drives them the right way
            along, across = (there[0] - c[0]) * dx + (there[1] - c[1]) * dz, abs((c[0] - there[0]) * dz) + abs((c[1] - there[1]) * dx)
            return along > across + 1

        def walk(at, n, i):
            if n not in free or i % 2 and not ((at[0], n[1]) in free and (n[0], at[1]) in free):
                return None
            near = (n[0] - there[0]) ** 2 + (n[1] - there[1]) ** 2 < 36
            return (1.4 if i % 2 else 1) + 12 * (near and not behind(n))

        spots = {(there[0] - i * dx, there[1] - i * dz) for i in (2, 3)} & free or {(there[0] - dx, there[1] - dz)}
        at = round(s["x"]), round(s["z"])
        path = _way(at, spots, walk, range(8))
        if not path:
            g.step(4)
            continue
        g.step(4, *g.arrows(path[0]), g.button(4))
    return g.frame != began                  # not our turn yet: whoever asked must let time pass


def _quarry(g):
    return next(((p["x"], p["z"]) for p in g.people() if p["kind"] == "person" and p["slot"] == 0 and (p["x"], p["z"]) != (0, 0)), None)
