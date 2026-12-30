"""The games within the game, played with the controller. play() is asked whenever nothing else is known to do, walk()
when the party can walk.

Where each one keeps its state comes from the documentation of bof4-recomp.
"""
import math
import struct

import angler
import crane
import cubes
import ferry
import herder
import mast
import sandflier
import ship
import storeroom
import swamp
import thief
import tower

CONTEST_CALL, CONTEST = 0x801FA718, 0x801FA810      # drinking in Sarai's tavern: +0 the phase (2: pick a drink), +4 the last one
BROKER_PHASES, BROKER = 0x801F26B4, 0x801F26D4      # guessing the price of what a man in Sarai knows
SAND = 0x41D                                        # looking for things in the sand with a shovel and a dog
BUSY = 0x801172AA                                   # bit 0x40: the direction buttons don't walk now; 0x800: the party is dizzy
WHEEL = 0x8011B898                                  # +2 wants a push, +3 got one, +4 strength left, +6 how fast
MIST, ALONE = 0x433, 8                              # the hexed middle of Chamba; what the one who goes alone says when talked to
PLAINS, RIDE, THINGS, YAW = 0x823, 0x801F7588, 0x801192CC, 0x8013818E       # +0 x, +8 z, +0x8C steps to the next fight
BEAMS = 0x430, 1
THRONE = 0x49D
FEN, SNAKE = (0x42D, 0x42E), 27
POND, BANK = (0x40A, 0), (33, 30)                    # logs on the water before the Oracle of Wind's house; from here onto the first one
BACK = 29, 51                                       # from here over the last one, back to where the pond is entered
TOLD, CHANGING = 0x8011B7E8, 0x80114870              # bit 31: the elders have told the way to Mt. Glom; 4: the map changes
BARE = SAND, crane.MAP, sandflier.RIDE, mast.SHIP, 0x22C             # the compass is away there without a menu being open
PAID, OFFER, DIGIT, PRICE = 0x801F26CE, 0x801F26D0, 0x801F26D6, 123


def contest(g):
    """The same drink twice in a row costs points; CIRCLE and TRIANGLE by turns win in six."""
    if g.u32(CONTEST_CALL) != g.there(0x801F8A28) or not 0 < g.u8(CONTEST) < 16:
        return False
    if g.u8(CONTEST) == 2:
        g.contest = getattr(g, "contest", 0) + 1
        g.tap("!CIRCLE" if g.contest % 2 else "!TRIANGLE", 4, 20)
    else:
        g.step(10)
    return True


def broker(g):
    """Offer what is missing to the price, digit by digit: UP adds one to it, LEFT goes to the next higher one."""
    if g.u32(BROKER_PHASES + 4) != g.there(0x801F1428) or g.u8(BROKER) != 1:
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
    g.tap("!CIRCLE", 4, 60)              # the same button on the Japanese disc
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


def plains(g):
    """Riding over the Golden Plains, 768 wide and long: UP rides on, LEFT and RIGHT turn. A ride ends at an edge or, in the
    middle, at thing number 2, the camp. South of the big stone is the way to Mt. Glom, once the elders have told about it."""
    if g.state()["map"] != PLAINS or g.state()["mode"] != "field":
        return False
    seen = g.rides_seen = getattr(g, "rides_seen", {})
    goals = dict(camp=[v / 65536 for v in struct.unpack("<3i", g.read(THINGS + 156 * 2 + 0x2C, 12))][::2],
                 glom=(384, 800), east=(800, 384), west=(-30, 384), north=(384, -30))
    story = lambda area, bit: g.u32(TOLD + 4 * (area - 6)) >> bit & 1
    # to the ruins with the stone from Tarhn; to Mt. Glom until the sword is made
    first = ["east"] if story(9, 3) else ["glom", "camp"] if story(6, 31) and not story(8, 11) else ["camp"]
    things = [struct.unpack("<3i", g.read(THINGS + 156 * i + 0x2C, 12)) for i in range(3, 9)]
    stones = [(x / 65536, z / 65536) for x, _, z in things if x and z and math.dist((x / 65536, z / 65536), goals["camp"]) > 20]
    goal = min(goals, key=lambda n: (seen.get(n, 0), n not in first, first.index(n) if n in first else 0))
    for n in range(1500):
        s = g.state()
        if s["map"] != PLAINS or s["mode"] != "field" or g.u32(RIDE + 0x8C) == 0:
            break
        if g.peace:
            g.write(RIDE + 0x8C, struct.pack("<I", 900))    # how far it is to the next fight
        x, z = (v / 65536 for v in struct.unpack("<3i", g.read(RIDE, 12))[::2])
        tx, tz = goals[goal]
        far = math.hypot(tx - x, tz - z)
        for sx, sz in stones:                               # one in the way is passed on the side it leaves open
            ahead, beside = ((sx - x) * (tx - x) + (sz - z) * (tz - z)) / far, ((sx - x) * (tz - z) - (sz - z) * (tx - x)) / far
            if 0 < ahead < min(far, 90) and abs(beside) < 30:
                side = -1 if beside > 0 else 1
                tx, tz = sx + side * 45 * (goals[goal][1] - z) / far, sz - side * 45 * (goals[goal][0] - x) / far
                break
        off = (round(math.atan2(tx - x, z - tz) / math.tau * 4096) - g.u16(YAW) + 2048) % 4096 - 2048
        if abs(off) > 48:
            g.step(max(2, min(60, abs(off) // 16)), "RIGHT" if off > 0 else "LEFT")
        else:
            g.step(20, "UP")
    if g.state()["map"] != PLAINS or g.u8(CHANGING) == 4:
        seen[goal] = seen.get(goal, 0) + 1
    return "on"                                             # it takes longer than anything else


def desert(g):
    """The sandflier's ride from one wharf to the other."""
    if g.u16(0x8011C944) != sandflier.RIDE or g.state()["mode"] != "field":
        return False
    sandflier.drive(g)
    return "on"


def sea(g):
    """The ship on the open sea: to the island with the herbs when they are wanted, else into the harbour of Lyp."""
    s, bits = g.state(), g.story().get(15, ())
    if (s["map"], s["section"]) == ship.HERBS:
        g.herbs = True
    if s["map"] != ship.SEA or s["mode"] not in ("field", "message"):
        return False
    if s["mode"] == "message":               # the help: its last line closes it
        for _ in range(4):
            g.tap("DOWN", 4, 12)
        g.tap("CROSS", 4, 60)
    elif 10 in bits and 12 not in bits and not getattr(g, "herbs", False):
        ship.sail(g, ship.HERB)
    else:
        ship.sail(g, ship.LYP)
    return True


def throne(g):
    """Fou-Lu calls Ryu up the hall. The scene goes on only when he walks there, though no compass shows that he can."""
    s = g.state()
    if s["map"] != THRONE or s["mode"] != "field" or s["x"] > 45 or not g.said or "Come hither" not in g.said[-1]:
        return False
    g.step(20, *g.arrows(2))
    return "on"


GAMES = [ferry.ride, herder.play, mast.contest, contest, broker, wheel, crane.load, plains, desert, throne]


def play(g):
    """False: nothing here to play. "on": it needs more time than usual."""
    return next((done for game in GAMES if (done := game(g))), False)


def beams(g):
    """The ruins east of the plains: three lamps throw beams that hurt and throw the party back. Cray turns the green one to
    the north and the yellow one to the south; that opens the way to the north door."""
    s = g.state()
    if (s["map"], s["section"]) != BEAMS or s["x"] > 5 or getattr(g, "beamed", False):
        return False
    g.beamed = True                          # once: when it fails, the robot looks about as always
    for lamp, way in ((5, 12), 4), ((8, 9), 0):
        if g.wade(lamp) is not True or not g.shove(lamp, way):
            return True
        g.walls.clear()                      # the beams go elsewhere now
        g._ground = None, None
    cells = [c for e in g.exits() if e["section"] == 0 for c in e["cells"]]
    g.wade(*(g.doors(cells) or cells))
    g.step(120)
    return True


def fen(g):
    """The swamp's second half: two giant snakes lie between the walkways and serve as bridges. Planks that creak send both on
    to their next place, on a round that never changes. So: go where one can, and when there is no way, walk about until they
    move; the places tried least come first."""
    s = g.state()
    far = (36, 38) if s["x"] < 24 else (10, 12)
    done = g.__dict__.setdefault("crossed", set())
    if s["map"] != FEN[0] or s["at"] not in ((11, 12), (35, 38)) or far in done:
        return False
    done.add(far)                            # once each way; later the robot looks about as always
    tried, end = {}, g.frame + 60 * 1200

    def lie():
        return tuple((round(p["x"]), round(p["z"])) for p in g.people() if p["kind"] == "thing" and p["type"] == SNAKE)
    while g.frame < end:
        if g.go(far) or g.state()["map"] != FEN[0]:
            break
        if not g.state()["free"]:            # a fight
            return True
        was = lie()
        for c in sorted(g._search()[0], key=lambda c: (tried.get((was, c), 0), math.dist(c[:2], far) + 50 * (c[2] != 2))):
            tried[was, c] = tried.get((was, c), 0) + 1
            if g.go(c) is None or lie() != was:
                break
        else:
            g.step(30)
    return True


def logs(g):
    """A log goes across its grain and stops at the bank or at another log; there one can step over. This is the way over the
    pond and back, with every log where it lies when the party comes in."""
    s, lie = g.state(), lambda: [(round(p["x"], 1), round(p["z"], 1)) for p in g.people() if p["kind"] == "thing" and p["type"] == 6][::2]
    if (s["map"], s["section"]) != POND:
        return False
    back = lie()[-1] == (27, 51) and g.go(BACK)
    if not back and (lie()[:5] != [(33, 29), (32, 23), (21, 22), (30, 16), (18, 17)] or not g.go(BANK)):
        return False

    def ride(way, there=lambda: False):
        still, was = 0, None
        for _ in range(60):
            g.step(6, *g.arrows(way))
            now = g.state()["x"], g.state()["z"]
            still = still + 1 if now == was else 0
            was = now
            if still > 11 or there():        # climbing onto a log takes a while
                break
        g.step(20)

    if back:
        for _ in range(3):
            ride(6, lambda: g.state()["free"] and g.state()["x"] < 24)
        return g.state()["free"] and g.state()["x"] < 26
    for way, *there in ((0,), (6, lambda: g.state()["x"] < 21), (0, lambda: g.state()["z"] < 20.9), (6, lambda: g.state()["x"] < 18.6),
                        (0, lambda: g.state()["z"] < 17),
                        (2,), (0,), (2,)):
        ride(way, *there)
    return g.state()["free"] and g.state()["x"] > 30


WIND = 0x80117378         # what makes it: which tunnel is calm (+3: 0 the north one, 1 the other), how long still (+7, two frames each)
TUNNELS = {(0x47B, 1): ((21, 3, 24, 15), (26, 6, 41, 18))}


def gust(g, s, cells):
    """In the caves under Wyndia the wind blows down one tunnel, then down the other, and carries everyone back out. How many
    of these cells the party can walk now: up to a tunnel, and into it at the start of a long lull."""
    def tunnel(c):
        return next((i for i, (x0, z0, x1, z1) in enumerate(TUNNELS[s["map"], s["section"]]) if x0 <= c[0] <= x1 and z0 <= c[1] <= z1), None)
    if (s["map"], s["section"]) not in TUNNELS or tunnel(s["at"]) is not None:
        return len(cells)
    n = next((i for i, c in enumerate(cells) if tunnel(c) is not None), None)
    if n == 0:
        for _ in range(600):
            if g.u8(WIND + 3) == tunnel(cells[0]) and g.u8(WIND + 7) > 85:
                break
            g.step(4)
    return n or len(cells)


HALL = 0x47C, 0          # three planks turn there like the hands of a clock, a quarter or two at a time, with rests
RESTING, OBJECT = 0x801F2EC0, 0x801172B0
SHORES = {(14, 9, 0): (1, 3, 2), (18, 5, 0): (1, 0, 4), (26, 8, 0): (2, 0, 4), (26, 16, 0): (2, 2, 0),
          (37, 12, 0): (3, 1, 6)}            # where one gets on and off: which plank, how it has to point, which way to step


def rides(s):
    """More steps for the path finder: from every place where one can get onto a plank to the others the planks lead to."""
    if (s["map"], s["section"]) != HALL:
        return {}
    return {a: [b for b in SHORES if b != a and (SHORES[a][0] == 1) == (SHORES[b][0] == 1)] for a in SHORES}


def ride(g, here, to):
    """Get on when the plank rests and points here, step over to the next one if need be, get off."""
    def aboard():
        return g.u8(0x80116FB0 + g.u8(0x801172AF) * 0xFC) & 0x10

    def step(plank, end, way):               # when the plank rests at this end
        for _ in range(900):
            if g.u8(RESTING) and (0x8000 - (g.u16(OBJECT + 0xC8 * plank + 0x62) ^ 0x8000) >> 10) + 3 & 3 == end:
                break
            g.step(2)
        for _ in range(12):
            g.step(4, *g.arrows(way))
            if g.u8(RESTING + 1):
                break
        for _ in range(200):
            g.step(4)
            if not g.u8(RESTING + 1):
                return

    (on, end, way), (off, other, back) = SHORES[here], SHORES[to]
    step(on, end, way)
    if not aboard():
        return False
    if on != off:                            # planks 2 and 3 meet when 2 points east and 3 west
        step(on, 1 if on == 2 else 3, 2 if on == 2 else 6)
    step(off, other, (back + 4) % 8)
    for _ in range(60):
        if not aboard() and g.state()["free"]:
            return g.state()["at"] == to[:2]
        g.step(4)
    return None


PASSAGE = 0x47C, 1       # one wind the length of it, and calm for 160 frames at a time
BLOWS, CLOCK = 0x801F2EC5, 0x80117698 + 9
NICHES = (16, 4, 20, 5), (20, 12, 21, 16), (15, 26, 16, 28), (14, 34, 15, 36), (21, 40, 22, 42), (19, 49, 20, 51), \
    (3, 45, 14, 54), (15, 64, 18, 66)        # where it doesn't reach: x, z up to x, z; from north to south


def niches(g, s, goals):
    """The passage with the wind, one niche at a time. True there, None when it didn't work out, False where nothing blows."""
    if (s["map"], s["section"]) != PASSAGE or not goals:
        return False
    def niche(x, z):
        return next((i for i, (x0, z0, x1, z1) in enumerate(NICHES) if x0 <= x < x1 and z0 <= z < z1), None)
    here, there = niche(*s["at"]), goals[0][1]
    if here is None or niche(*goals[0][:2]) == here:
        return False
    # the next niche on the way, unless the goal comes first; the way south begins and ends in the big one, 6
    order = [i for i in range(here - 1, -1, -1) if NICHES[i][3] > there] if there < s["at"][1] else \
        [i for i in range(here + 1, 7) if NICHES[i][1] < there]
    to = [(x, z) for x0, z0, x1, z1 in [NICHES[order[0]]] for x in range(x0, x1) for z in range(z0, z1)] if order and here != 7 else goals
    if here == 6 and to is not goals or order[:1] == [6]:
        to = to if here == 6 else [(13, 52), (13, 51), (12, 51)]
    way = g.path(*to)
    if not way:
        return None
    for _ in range(400):
        if not g.u8(BLOWS) and g.u8(CLOCK) > 74:
            break
        g.step(2)
    hurry(g, way, list(g.over))
    for _ in range(100):
        if g.state()["free"]:
            break
        g.step(10)
    return True


def hurry(g, way, cells):
    """Dash along a way without stopping at the corners."""
    g.quiet()
    at = still = 0
    while at < len(way) and still < 20:
        g.step(2, g.button(4), *g.arrows(way[at]))
        s, still = g.state(), still + 1
        if not s["free"]:
            break
        for i in range(at, min(at + 3, len(way))):       # the corner may already be behind us
            if max(abs(s["x"] - cells[i][0]), abs(s["z"] - cells[i][1])) < 0.5:
                at, still = i + 1, 0
    g.step(24)


WEAK = {(0x435, 2): ((19, 8), 2)}            # walls to break through, and where to stand: the ruins of En Jhou


def breach(g):
    """Ershin rams a weak wall. It counts as a person who says that it is weak, and is gone afterwards."""
    s = g.state()
    if (at := (s["map"], s["section"])) not in WEAK or at in getattr(g, "rammed", ()) or not any(p["kind"] == "person" for p in g.people()):
        return False
    g.rammed = {at, *getattr(g, "rammed", ())}           # once
    return g.bring(5) and g.skill(*WEAK[at], 5) or True


RIVER = 0x448


def boxes(g):
    """Cray pushes the first box on the river along the bank until it meets the second. Both together lead past the wall
    in the way. Nobody may stand on the box, so the three come from the side."""
    if g.state()["map"] != RIVER or not any(p["type"] == 128 and (p["x"], p["z"]) == (22, 11) for p in g.people()) or (22, 9) not in g.reach():
        return False
    g.bring(2)
    return g.lead(2) and all(g.go(cell) for cell in ((14, 8), (18, 9), (18, 10), (20, 10))) and g.shove((20, 10), 2)


LOCKS, FLAGS = 0x1015, 0x8011B878


def locks(g):
    """The basin between the gates of the locks. The first gate (flag 12) lets the water in, the middle one (14) lets it
    out, and each opens only while the other is shut. A raised gate is as high as the towers beside it, so it is also a way
    across. Boxes can be pushed from the ledges while the water is high (flag 15), and walked on from there while it is low:
    two pushes and all three of them make a bridge to the south bank."""
    if g.state()["map"] != LOCKS or (57, 19) in (reach := g.reach()):
        return False
    first, middle, high = (g.u32(FLAGS) >> n & 1 for n in (12, 14, 15))

    def boxes():
        return {(round(p["x"]), round(p["z"])) for p in g.people() if p["type"] == 128}

    def lever(cell, way):
        if not (g.go(cell) and g.face(way)):
            return False
        g.tap("CROSS", 4, 240)
        return True

    if (16, 7) not in reach:                 # still on the south bank, before the first gate
        return not first and lever((8, 20), 4)
    push = next(((cell, way) for box, cell, way in (((25, 13), (23, 12), 2), ((40, 15), (41, 14), 6)) if box in boxes()), None)
    if bool(high) != bool(push):             # the other gate has to be shut first
        return lever((16, 7), 0) if first or not middle and push else lever((32, 7), 0)
    before = boxes()
    return bool(push) and g.bring(2) and (g.shove(*push) or g.step(60) or boxes() != before)


def walk(g):
    if getattr(g, "playing", False):         # these walk about themselves
        return False
    g.playing = True
    try:
        return beams(g) or fen(g) or logs(g) or ship.pick(g) or angler.supper(g) or swamp.play(g) or trap(g) or dig(g) or breach(g) or boxes(g) or locks(g) or cubes.play(g) or cubes.eye(g) or cubes.lifts(g) or mist(g) or thief.catch(g) or storeroom.tidy(g) or tower.sail(g)
    finally:
        g.playing = False
