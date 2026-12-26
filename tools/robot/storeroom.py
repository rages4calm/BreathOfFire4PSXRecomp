"""The storeroom at the Sandflier Wharf: jars to the north end, barrels to the south end, old barrels out of the way.
One jar and one barrel in their place and nothing left of the rest is enough."""
import barrels

ROOM, FLAGS = 0x20E, 0x801F2604              # one word for each of the twelve: 1 north end, 2 south end, 4 broken
JARS, OLD, NEW = range(0, 4), range(4, 8), range(8, 12)
ERSHIN = 5                                   # breaks what stands before them; Cray pushes


def front(g, who):
    for _ in range(6):
        g.play_on(600)
        if g.u8(barrels.FRONT) == who:
            return True
        g.tap("L2", 4, 40)
    return False


def flags(g, i):
    return g.u32(FLAGS + 4 * i)


def spot(g, i):
    return next(((round(p["x"]), round(p["z"]), p["layer"]) for p in g.people() if p["kind"] == "person" and p["slot"] == i), None)


def push(g, i, d):
    """One square this way."""
    x, z, n = spot(g, i)
    dx, dz = barrels.WAYS[d]
    if not front(g, barrels.CRAY) or not g.go((x - dx, z - dz, n)):
        return False
    for _ in range(30):
        g.step(5, *g.arrows(d))
        if g.state()["at"] != (x - dx, z - dz):
            break
    g.play_on(600)
    return spot(g, i) != (x, z, n)


def smash(g, i):
    """Break it. Something may be hiding inside, and then there is a fight first."""
    if flags(g, i) & 4 or not front(g, ERSHIN):
        return True
    x, z, n = spot(g, i)
    g.path((x, z))                           # reads the ground
    ground = g._ground[1]
    for d in range(0, 8, 2):
        dx, dz = barrels.WAYS[d]
        beside = x - dx, z - dz, n
        if ground.level(beside, (x, z, n)) and g.go(beside) and g.face(d):
            g.tap(g.button(2), 4, 60)
        g.play_on(20000)
        if flags(g, i) & 4:
            return True
    return False


def tidy(g):
    """Do the whole job. True when the foreman is happy with it."""
    done = g.story().get(5, ())
    if g.state()["map"] != ROOM or 26 not in done or 27 in done:
        return False
    if not flags(g, 1) & 1:
        push(g, 1, 0)
    if not flags(g, 10) & 2:
        push(g, 10, 0)
    for i in (*OLD, 0, 2, 3, 8, 9, 11):
        if i not in OLD or flags(g, i) & 3:  # an old barrel is in the way only at either end
            smash(g, i)
    return g.play_on(12000) and 27 in g.story()[5]
