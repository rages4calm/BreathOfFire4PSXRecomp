"""The contest with Iggy on the mast of the ship (map 081F). He only gives way when he is rammed from behind, and he always turns to face
you; so jump on his head, which makes him dizzy, come down behind him and run at his back until he is off."""
import struct

SHIP = 0x81F
CLOCK, ME, HE = 0x801FD012, 0x801FD020, 0x801FD024          # the time left; pointers to the two of them
STORY = 0x8011B7D0 + 4 * 14                                   # bit 16: it is to be; 17: it is won. The voyage is on the same map
FULL = 3600                                                   # two minutes
AWAY = {3: -1, 7: 1}                                          # which way along the mast somebody faces
LOW, HIGH, PUSH = 0.5, 11.5, 3.4                              # the ends of the mast; how far a push carries him
AIR = 38                                                      # frames from the jump to his head
SPEEDS = {0: (), 0.047: ("WAY",), 0.078: ("WAY", "SQUARE")}   # cells a frame


def on(g):
    """Is the contest running? "soon": it is still being explained."""
    if g.u16(0x8011C944) != SHIP or g.u32(STORY) >> 16 & 3 != 1 or not 0x80100000 <= g.u32(ME) < 0x80200000 or not 0x80100000 <= g.u32(HE) < 0x80200000:
        return False
    return "soon" if g.u16(CLOCK) == FULL else 0 < g.u16(CLOCK) < FULL


def contest(g):
    """For minigames.py: explained once, then played."""
    now = on(g)
    if now == "soon":
        g.tap("DOWN", 4, 20)                                 # "read the instructions again?": no
        g.tap("CROSS", 4, 60)
    elif now and play(g):
        g.tap("CROSS", 4, 60)                                # he falls, and there is talk
    return now and "on"


def one(g, pointer):
    at = g.u32(pointer)
    block = g.read(at, 0x50)
    x, up = struct.unpack_from("<2i", block, 12)
    return x / 65536, up / 65536, block[4], block[0x4D]        # place, height, what is going on, facing


def play(g, steps=4000):
    """True when he is off the mast."""
    before = None
    for _ in range(steps):
        if on(g) is not True:
            break
        (x, up, busy, _), (his, _, does, faces) = one(g, ME), one(g, HE)
        if does == 6:
            return True
        way, far, moves = 1 if his > x else -1, abs(his - x), (his - before) / 2 if before else 0
        before = his
        to = ("RIGHT", "LEFT")[way > 0]
        good = way < 0 if his < LOW + PUSH else way > 0 if his > HIGH - PUSH else True      # would a push from here help?
        land = his + way * 2                                                                # behind him, after a jump on his head
        if busy:
            g.step(2, to)
        elif AWAY.get(faces) == way:                                                        # his back
            g.step(2, *((to, "SQUARE") if good else ()))
        elif LOW < land < HIGH:
            short = {far - AIR * (speed - way * moves): buttons for speed, buttons in SPEEDS.items()}
            fits = [m for m in short if 0.1 < m < 0.7]                                      # he mostly comes a step nearer meanwhile
            if fits:
                g.step(4, "CROSS", *(to if b == "WAY" else b for b in short[fits[0]]))
            else:
                g.step(2, to if far > 2.4 else ("LEFT", "RIGHT")[way > 0])
        else:
            g.step(2, to, "SQUARE")                                                         # let him win some ground
    return False
