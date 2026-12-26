"""The covered wagons at the checkpoint before Shikk: from the roof of the house the party hops over them on to the gate.

The hops go to fixed places in one line, x 22: rows 30, 26, 22 and then the gate at 18 (scripts 0 to 3 of the map, header +0x0C;
its function 3 looks whether a wagon stands there). One wagon stands right from the start and cannot be moved, one rolls
north and south only, one east and west only."""
GATE, WAGON = 0x101F, 128
START = 22, 35, 1                                         # the edge of the roof
ALONG, ACROSS = 4, 1                                      # which of the wagons rolls north and south, and which one east and west


def places(g):
    """The middle cell of each wagon, by its number."""
    return {p["slot"]: (int(p["x"]), int(p["z"])) for p in g.people() if p["type"] == WAGON}


def roll(g, wagon, to):
    """Push it until it stands there."""
    for _ in range(40):
        x, z = places(g)[wagon]
        dx, dz = (to[0] > x) - (to[0] < x), (to[1] > z) - (to[1] < z)
        if not dx and not dz:
            return True
        g.shove((x - 2 * dx, z - 2 * dz), {(0, -1): 0, (1, 0): 2, (0, 1): 4, (-1, 0): 6}[dx, dz])
        g.play_on(600)
        if places(g)[wagon] == (x, z):
            return False
    return False


def over(g):
    """Over the gate. True on the far side."""
    if not (roll(g, ALONG, (22, 22)) and roll(g, ACROSS, (22, 26)) and g.go(START)):
        return False
    g.jump(0)
    g.play_on(2000)
    return g.state()["at"][1] < 20
