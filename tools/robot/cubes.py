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
        g.tap("!CROSS" if forward else "!CIRCLE", 4, 40)
        if cubes() == was:
            return False
    g.step(240)
    return True


# --- the room of the Red Eye ----------------------------------------------------------------
EYE = 0x428, 1
DIE, CHEST = 33, 9
# two by two cells of the map each: 0 floor, F a hole, N a wall, T a pedestal or ledge one can step onto from the cube
FLOOR = "FF00F0F", "FF0000T", "FF0T00F", "FF00FNN", "T0000NN", "FFF00NN", "FF000NN", "NNNTNNN"
ROLL = {0: (0, -1, "UNDS"), 2: (1, 0, "UEDW"), 4: (0, 1, "USDN"), 6: (-1, 0, "UWDE")}       # where each side goes to


def roll(at, eye, goal):
    """How to roll the cube from here so that one can step onto the goal, [direction], the last one being that step. The eye is on
    the side U, D, N, S, E or W; it must never come up, as whoever stands on it gets hurt."""
    came, queue = {(at, eye): None}, [(at, eye)]
    while queue:
        now = (x, z), side = queue.pop(0)
        for way, (dx, dz, turn) in ROLL.items():
            n = x + dx, z + dz
            if n == goal:
                out = [way]
                while came[now]:
                    now, way = came[now]
                    out.insert(0, way)
                return out
            turned = turn[(turn.index(side) + 1) % 4] if side in turn else side
            if 0 <= n[0] < 7 and 0 <= n[1] < 8 and FLOOR[n[1]][n[0]] == "0" and turned != "U" and (n, turned) not in came:
                came[n, turned] = now, way
                queue.append((n, turned))
    return None


def eye(g):
    """Ride the cube to the pedestals, take what is on them, and ride back. False when this is another room or it has been done."""
    s = g.state()
    if (s["map"], s["section"]) != EYE or getattr(g, "eyed", False):
        return False
    g.eyed = True

    def cube():
        p = next(p for p in g.people() if p["kind"] == "thing" and p["type"] == DIE)
        return int(p["x"] * 256), int(p["z"] * 256)

    def press(way):                          # the first press may only turn the party round
        was = cube(), g.state()["at"]
        for _ in range(8):
            g.step(4, *g.arrows(way))
            g.step(50)
            if (cube(), g.state()["at"]) != was:
                return True
        return False
    side, last = "D", 4
    if not g.go((7, 14)):
        return False
    for goal in (3, 2), (6, 1), (3, 7):
        for _ in range(60):                  # onto the cube
            if not g.state()["free"]:
                break
            g.step(2, *g.arrows((last + 4) % 8))
        else:
            return False
        g.step(60)
        for last in roll(cube(), side, goal):
            was = cube()
            press(last)
            if cube() != was:
                turn = ROLL[last][2]
                side = turn[(turn.index(side) + 1) % 4] if side in turn else side
        for p in g.people():
            if g.state()["free"] and p["kind"] == "person" and (p["talks"] or p["type"] == CHEST) and (p["x"] // 2, p["z"] // 2) == goal:
                g.talk(p["slot"])
                g.play_on(600)
    return True


# --- the two stone lifts --------------------------------------------------------------------
LIFTS, LIFT = (0x429, 0), 124


def lifts(g):
    """Up to the north door of the third room and, with the treasure, down again: two blocks of stone go up and down by themselves.
    Wait in front of each until it stands at the party's height, step on, and it carries them over the edge. Once each way."""
    s = g.state()
    if (s["map"], s["section"]) != LIFTS:
        return False
    down, done = 1 in g.story().get(18, ()) and s["layer"] == 1, getattr(g, "lifted", set())
    if down in done or not down and s["layer"] == 1:
        return False
    g.lifted = done | {down}
    ways = [((12, 10), 12, 0, 0), ((2, 6), 2, -2, 0)] if not down else [((2, 3), 2, 4, 4), ((12, 7), 12, 4, 4)]
    for cell, x, height, way in ways:                       # where to wait, which block, its height there, which way to step
        if not g.go(cell):
            return False
        for _ in range(300):
            if next(p["h"] for p in g.people() if p["kind"] == "thing" and p["type"] == LIFT and p["x"] == x) == height:
                break
            g.step(4)
        for _ in range(40):
            g.step(4, *g.arrows(way))
            if not g.state()["free"]:
                break
        for _ in range(100):
            g.step(10)
            if g.state()["free"]:
                break
    return True
