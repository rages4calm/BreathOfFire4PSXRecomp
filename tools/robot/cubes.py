"""The floor of coloured cubes in the First Emperor's Tomb: map 0x427, section 1 (AREAD039).

Three red and three blue cubes lie on a floor of ten by ten cells round a pedestal. Each switch at the edge moves every cube of
its row or column by one cell, forward with CROSS and back with CIRCLE, unless something is in the way. Three of one colour
between the pedestal and the north side make a bridge, and so do three between it and the west or the east side."""
import heapq
import itertools

ROOM = 0x427, 1
CUBE = 32
BLOCKS = {(8, 10), (9, 10), (8, 11), (9, 11), (4, 10), (4, 11), (13, 10), (13, 11), (8, 6), (9, 6)}
NORTH = [(8, 7), (8, 8), (8, 9)], [(9, 7), (9, 8), (9, 9)]
SIDES = [(5, 10), (6, 10), (7, 10)], [(5, 11), (6, 11), (7, 11)], [(10, 10), (11, 10), (12, 10)], [(10, 11), (11, 11), (12, 11)]
# a switch: where to stand, which way to look, the row or column it moves, and that direction
SWITCHES = ([((2, z), 2, 1, z, (1, 0)) for z in range(6, 16, 2)] + [((15, z), 6, 1, z, (-1, 0)) for z in range(7, 17, 2)]
            + [((x, 17), 0, 0, x, (0, -1)) for x in range(4, 14)])


def push(cubes, axis, line, step):
    """Where the cubes are after a push. They go one after the other, and a cell is only free once the one before has left it."""
    taken, out = set(cubes), list(cubes)
    for i, c in enumerate(cubes):
        n = c[0] + step[0], c[1] + step[1]
        if c[axis] == line and n not in taken and n not in BLOCKS and 4 <= n[0] < 14 and 6 <= n[1] < 16:
            taken.add(n)
            out[i] = n
    return tuple(out)


def solve(cubes, most=400000):
    """The pushes that build both bridges: [(switch, forward)]. The cubes in the game's order, red ones first."""
    def far(state):                          # how many cells are missing at least
        def to(three, bridges):
            return min(sum(abs(a[0] - b[0]) + abs(a[1] - b[1]) for a, b in zip(three, p)) for b in bridges for p in itertools.permutations(b))
        return min(to(state[:3], NORTH) + to(state[3:], SIDES), to(state[3:], NORTH) + to(state[:3], SIDES))
    best, came, queue = {cubes: 0}, {}, [(far(cubes), cubes)]
    while queue and len(best) < most:
        _, state = heapq.heappop(queue)
        if not far(state):
            out = []
            while state in came:
                state, how = came[state]
                out.insert(0, how)
            return out
        for n, (_, _, axis, line, (dx, dz)) in enumerate(SWITCHES):
            for forward in (True, False):
                new = push(state, axis, line, (dx, dz) if forward else (-dx, -dz))
                if new != state and best[state] + 1 < best.get(new, 1e9):
                    best[new], came[new] = best[state] + 1, (state, (n, forward))
                    heapq.heappush(queue, (best[new] + 1.5 * far(new), new))
    return None


def play(g):
    """Build both bridges. False when this is another room or they are there already."""
    def cubes():
        return tuple((int(p["x"] * 512), int(p["z"] * 512)) for p in g.people() if p["kind"] == "thing" and p["type"] == CUBE)
    s = g.state()
    if (s["map"], s["section"]) != ROOM or getattr(g, "cubed", False) or len(cubes()) != 6:
        return False
    g.cubed = True
    for n, forward in solve(cubes()) or ():
        cell, way, *_ = SWITCHES[n]
        was = cubes()
        if not g.go(cell) or not g.face(way):
            return False
        g.tap("CROSS" if forward else "CIRCLE", 4, 40)
        if cubes() == was:
            return False
    g.step(240)
    return True
