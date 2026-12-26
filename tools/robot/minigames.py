"""The games within the game, played with the controller. play() is asked whenever nothing else is known to do, walk()
when the party can walk.

Where each one keeps its state comes from the documentation of bof4-recomp.
"""
import crane
import storeroom
import thief

CONTEST_CALL, CONTEST = 0x801FA718, 0x801FA810      # drinking in Sarai's tavern: +0 the phase (2: pick a drink), +4 the last one
BROKER_PHASES, BROKER = 0x801F26B4, 0x801F26D4      # guessing the price of what a man in Sarai knows
SAND = 0x41D                                        # looking for things in the sand with a shovel and a dog
BUSY = 0x801172AA                                   # bit 0x40: the direction buttons don't walk now; 0x800: the party is dizzy
WHEEL = 0x8011B898                                  # +2 wants a push, +3 got one, +4 strength left, +6 how fast
MIST, ALONE = 0x433, 8                              # the hexed middle of Chamba; what the one who goes alone says when talked to
BARE = SAND, crane.MAP                              # the compass is away there without a menu being open
PAID, OFFER, DIGIT, PRICE = 0x801F26CE, 0x801F26D0, 0x801F26D6, 123


def contest(g):
    """The same drink twice in a row costs points; CIRCLE and TRIANGLE by turns win in six."""
    if g.u32(CONTEST_CALL) != 0x801F8A28 or not 0 < g.u8(CONTEST) < 16:
        return False
    if g.u8(CONTEST) == 2:
        g.contest = getattr(g, "contest", 0) + 1
        g.tap("CIRCLE" if g.contest % 2 else "TRIANGLE", 4, 20)
    else:
        g.step(10)
    return True


def broker(g):
    """Offer what is missing to the price, digit by digit: UP adds one to it, LEFT goes to the next higher one."""
    if g.u32(BROKER_PHASES + 4) != 0x801F1428 or g.u8(BROKER) != 1:
        return False
    missing, offer, digit = PRICE - g.u16(PAID), g.u16(OFFER), g.u8(DIGIT)
    if missing <= 0 or offer == missing:
        g.tap("CROSS", 4, 30)
    elif missing // 10 ** digit % 10 != offer // 10 ** digit % 10:
        g.tap("UP", 4, 8)
    else:
        g.tap("LEFT", 4, 8)
    return True


def wheel(g):
    """The flywheel at the dam. Every half turn it wants a push, and a push is a circle on the direction buttons, five
    presses evenly spaced. There is strength for 32; speed 7 is enough for the switch (CIRCLE), at 10 there is a gift."""
    s = g.state()
    if (s["map"], s["section"], s["x"], s["z"]) != (0x405, 2, 7, 1.5) or s["free"]:
        return False
    if g.u8(WHEEL + 4) != 32:                # not started: it is set when the turning begins
        g.step(10)
        return True
    n = 0
    for _ in range(2000):
        if g.u8(WHEEL + 6) >= 16 or not g.u8(WHEEL + 4):
            break
        if g.u8(WHEEL + 2):                  # it wants a push
            g.step(2, ("UP", "RIGHT", "DOWN", "LEFT")[n % 4])
            n += 1
        else:
            g.step(1)
    g.tap("CIRCLE", 4, 60)
    return True


def dig(g):
    """The part for the sandflier lies where the dog stops: (42, 15), from the map's own code (0x801F0F7C)."""
    bits = g.story().get(4, ())
    if g.state()["map"] != SAND or 16 not in bits or 19 in bits or not g.go((42, 15)):
        return False
    g.tap("CROSS", 4, 60)
    return True


def mist(g):
    """Two valves have to be turned at once, one in the mist and one on the roofs. Of two crates one is always down: the
    one at (18, 14) when someone stands on it, else the one at (10, 14), and that one shuts the way through the mist."""
    bits = g.story().get(3, ())
    if g.state()["map"] != MIST or 8 not in bits or 9 in bits:
        return False

    def send(alone, *cells):
        for _ in range(12):
            there = any(p["kind"] == "person" and p["message"] == ALONE and (p["x"], p["z"]) != (0, 0) for p in g.people())
            if there == alone:               # the other group has the say
                g.tap("SELECT", 4, 90)
            elif g.go(*cells):
                return True
            g.play_on(2000)
            g.step(30)
        return False

    near, far = ([(x + i, 14 + j, 0) for i in (0, 1) for j in (0, 1)] for x in (18, 10))
    ways = (False, *near), (True, (9, 14, 0)), (False, (14, 12, 0)), (True, *far), (False, (18, 20, 0))
    if not all(send(*w) for w in ways) or not send(True, (13, 28, 1)) or g.use((13, 28, 1), 2) is False:
        return False
    g.play_on(6000)
    return send(False, (19, 30, 0)) and g.use((19, 30, 0), 2)


def trap(g):
    """A foot caught in a trap, or dizzy from a rock on a rope: shake it off with the direction buttons. The message
    comes the first time only."""
    if not g.u16(BUSY) & 0x840 or not g.state()["free"]:
        return False
    for i in range(80):
        g.step(3, ("LEFT", "RIGHT", "UP", "DOWN")[i % 4])
        if not g.u16(BUSY) & 0x840:
            break
    return not g.u16(BUSY) & 0x840


GAMES = [contest, broker, wheel, crane.load]


def play(g):
    return any(game(g) for game in GAMES)


def walk(g):
    if getattr(g, "playing", False):         # these walk about themselves
        return False
    g.playing = True
    try:
        return trap(g) or dig(g) or mist(g) or thief.catch(g) or storeroom.tidy(g)
    finally:
        g.playing = False
