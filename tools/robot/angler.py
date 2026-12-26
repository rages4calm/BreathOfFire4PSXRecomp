"""Fishing: a rod and a lure, a long throw, and the line kept just tight enough until the fish is ashore."""
LURE, SHOW = 0x801192D0, 0x8011936C          # what the lure is doing (6 in the water, 7 with a fish on it); which picture is up
PULL = 0x801C3AD6                            # how tight the line is; the yellow window goes from 64 to 112
BAG, FISH = 0x8011AD98, range(0x2D, 0x4C)    # the plain items, two bytes each: number, how many; the fish among them
KNOWN = {0x829: ((26, 30), 4)}               # where to stand and which way to look


def caught(g):
    """{fish: how many} in the bag."""
    raw = g.read(BAG, 256)
    return {raw[i]: raw[i + 1] for i in range(0, 256, 2) if raw[i] in FISH and raw[i + 1]}


def _equip(g):
    """The second rod and the first lure of the lists."""
    for button in ("SQUARE", "CROSS", "CROSS", "DOWN", "CROSS", "DOWN", "CROSS", "CROSS", "TRIANGLE", "TRIANGLE", "TRIANGLE"):
        g.tap(button, 3, 60 if button == "SQUARE" else 30)
    g.step(30)


def fish(g, throws=12):
    """Fish here until something is in the bag, then pack up. True when it is."""
    spot, way = KNOWN[g.state()["map"]]
    if not g.go(spot) or not g.face(way):
        return False
    _equip(g)
    had, n = sum(caught(g).values()), 0
    for _ in range(throws):
        g.tap("CROSS", 3, 260)                # he takes the rod; now the row of dots asks for the direction
        g.tap("CROSS", 2, 100)                # straight ahead; now the bar asks for the strength
        g.tap("CROSS", 2, 170)
        for _ in range(9000):
            if g.u8(SHOW) != 3:
                break
            n += 1
            if g.u8(LURE) == 7:
                g.step(1, *(["CROSS"] if g.u8(PULL) < 84 else []))
            else:
                g.step(4, *([] if n % 8 else ["CROSS"]))
        for _ in range(12):                  # what it was, how big, how many points
            g.tap("CROSS", 3, 30)
            if sum(caught(g).values()) > had:
                break
        if sum(caught(g).values()) > had:
            break
    for _ in range(20):
        if g.state()["free"]:
            break
        g.tap("TRIANGLE", 3, 40)
    return sum(caught(g).values()) > had


def supper(g):
    """The camp on the tidal flats: the party waits for the tide until there is a fish."""
    done = g.story().get(16, ())
    if g.state()["map"] != 0x829 or 7 not in done or 2 in done or caught(g) or getattr(g, "angled", 0) > 2:
        return False
    g.angled = getattr(g, "angled", 0) + 1
    return fish(g) or True
