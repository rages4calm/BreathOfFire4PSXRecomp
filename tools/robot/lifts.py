"""The two lifts of the Imperial Castle (map 49E): one goes from the first floor up, the other from the fifth down to the cellars."""
SHAFT, FLAGS = 0x49E, 0x8011B878
NAMES = "5 fl", "4 fl", "3 fl", "2 fl", "1 fl", "B1 fl", "B2 fl", "B3 fl"       # section by section
CAGES = ((6, 3), 1, {99: 0, 100: 1, 101: 2, 102: 3}, (0, 1, 2, 3, 4)), ((6, 7), 3, {103: 0, 104: 5, 105: 6, 106: 7}, (0, 4, 5, 6, 7))


def rides(g):
    """[(which cage, floor)] that can be taken from here. A cage has to be on this floor; without a flag it waits on the first."""
    s = g.state()
    if s["map"] != SHAFT:
        return []
    bits = g.read(FLAGS, 16)
    at = [next((floor for bit, floor in flags.items() if bits[bit // 8] >> bit % 8 & 1), 4) for _, _, flags, _ in CAGES]
    return [(n, floor) for n, (_, _, _, floors) in enumerate(CAGES) if at[n] == s["section"] for floor in floors if floor != s["section"]]


def ride(g, cage, floor):
    """Step into the corner of the cage and name the floor. True when the doors open there."""
    corner, way = CAGES[cage][:2]
    if not g.go(corner):
        return False
    was, g.wish = g.wish, NAMES[floor]
    g.step(40, *g.arrows(way))
    g.play_on(3000)
    g.wish = was
    for _ in range(30):                      # the cage is only ready again a moment later
        if rides(g):
            break
        g.step(10)
    s = g.state()
    return (s["map"], s["section"]) == (SHAFT, floor)
