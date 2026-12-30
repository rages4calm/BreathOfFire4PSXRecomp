"""The crane at the Sandflier Wharf: ten crates onto the ship, each on its marked square, in the order that brings the
extra points. The crane turns about one spot and its arm gets longer and shorter; both gain 4 of speed with every tick
a button is held, up to 32, and lose 2 with every tick it is not."""
import math
import struct

from mips import Cpu

MAP, THINGS = 0x820, 0x801192CC
OBJECT = 0x80149818                                     # (0, number): the crate is 17, the squares are 7 to 16
CENTRE, CRATE, SQUARES = (24, 21), 17, 7
RUNNING, READY = 2, 2                                   # what the game is at, and the crane: it waits for buttons


def look(g):
    b = g.read(THINGS, 0x480)
    half = lambda at: struct.unpack_from("<h", b, at)[0]
    word = lambda at: struct.unpack_from("<i", b, at)[0]
    dx, dz = CENTRE[0] - word(0x3B4) / 65536, word(0x3BC) / 65536 - CENTRE[1]        # the tip of the arm
    return dict(turn=half(0xFE), turning=half(0x23E), reach=math.hypot(dx, dz) * 256, reaching=-word(0x3C4),
                loaded=b[0xA2], carries=b[0xA3], at=b[0xA0], going=b[4] == RUNNING)


def stops(speed):
    """How far it still goes when the button is let go at this speed."""
    n = abs(speed) // 2
    return n * (n - 1) * (1 if speed > 0 else -1)


def push(at, speed, goal, held):
    """1, -1 or 0: which way to push so that it comes to rest nearest to the goal. `held` is on its way already."""
    faster = lambda v, way: max(-32, min(32, v + 4 * way)) if way else v - max(-2, min(2, v))
    speed = faster(speed, held)
    at += speed
    ends = {}
    for way in (0, 1, -1):
        v = faster(speed, way)
        ends[way] = abs(at + v + stops(v) - goal)
    return min(ends, key=ends.get)


def swing(g, x, z):
    """Bring the hook over this place."""
    turn = math.atan2(z - CENTRE[1], CENTRE[0] - x) * 2048 / math.pi
    reach = math.hypot(z - CENTRE[1], CENTRE[0] - x) * 256
    a = b = calm = 0
    for _ in range(400):
        c = look(g)
        a, b = push(c["turn"], c["turning"], turn, a), push(c["reach"], c["reaching"], reach, b)
        g.tick(1, *(["RIGHT"] if a > 0 else ["LEFT"] if a else []), *(["DOWN"] if b > 0 else ["UP"] if b else []))
        calm = 0 if a or b or c["turning"] or c["reaching"] else calm + 1
        if calm > 2 or not c["going"]:
            break


def load(g):
    """Play it. True when it was this game."""
    s = g.state()
    if s["map"] != MAP or s["mode"] != "field" or not look(g)["going"]:
        return False
    cpu = Cpu(g.memory())
    where = [cpu.call(g.there(OBJECT), 0, i) for i in range(CRATE + 1)]
    for _ in range(24):
        c = look(g)
        if g.state()["map"] != MAP or not c["going"] or c["loaded"] >= 10:
            break
        x, _, z = struct.unpack("<hhh", g.read(where[SQUARES + c["loaded"] if c["carries"] else CRATE] + 4, 6))
        swing(g, x / 8, z / 8)
        g.tick(2, "CIRCLE")
        for _ in range(400):                 # it waits until the hook hangs still, then goes down and up again
            g.tick(1)
            if (c := look(g))["at"] == READY or not c["going"]:
                break
    return True
