"""The sandflier: from one end of a way through the desert to the other.

The way is a map of 22 x 22 squares, each 16 steps wide, in the ride's own code; which of the four ways is at 0x801F7C1C.
A square holds 0 for open sand, 0x38 for rock and anything else for a piece with walls. How those run was read once off the
little map on the screen, where a dot is 4 steps; it is see-through, so only a picture over light sand shows it well. The
robot steers along the middle of the sand.
"""
import heapq
import math
import struct

RIDE = 0x824
PLACE, HEADING = 0x80119394, 0x801193CA      # x and z, a step is 0x10000; 0 is south, 0x400 east, of 0x1000
SPEED = 0x801F7BE4                           # what is added to x, and at +8 to z
MAP = 13, 125, 88                            # the little map on the screen: its corner and its size, a dot for 4 steps
WAYS, WAY = 0x801F745C, 0x801F7C1C            # where each way is, and which one it is
SHAPES = """
ffff fff0 1111 000f eeee 1110 0001 000e eee0 fff1 111f eeef fffe 00ff ffff ffff
3333 0000 cccc ff00 0000 ffff ffff ffff 33ff 0000 0000 0000 cc00 cccc ffcc ff00
0000 - 0033 00ff - fffe fff1 1113 00ef eeec ff10 0001 000e 3331 001f eeef
fffe 1110 0001 ccce ffe0 - - ffcc 0000
""".split()                                   # of each piece: 16 dots in rows, a bit is 1 for sand


def sand(game):
    """The dots of the little map that are sand, without the sand all around it. A piece never seen: off the picture."""
    from PIL import Image
    pieces = game.read(game.u32(WAYS + 4 * game.u32(WAY)), 22 * 22)
    picture = Image.open(game.shot("sandflier")).convert("RGB") if any(SHAPES[p] == "-" for p in pieces) else None

    def is_sand(x, y):
        shape = SHAPES[pieces[y // 4 * 22 + x // 4]]
        if shape != "-":
            return int(shape, 16) >> (y % 4 * 4 + x % 4) & 1
        colour = picture.getpixel((MAP[0] + x, MAP[1] + y))
        return sum(colour) < 330 and colour[0] < 120
    inside = range(edge(game), MAP[2] - edge(game))
    return {(x, y) for x in inside for y in inside if is_sand(x, y)}


def edge(game):
    """How many dots along the edges are outside."""
    return 1 if game.u32(WAY) else 2


def way(dots, start, rim):
    """The dots from start to the far end of the way, along the middle of the sand."""
    near = [(dx, dy) for dx in range(-3, 4) for dy in range(-3, 4)]
    free = {d: min((max(abs(dx), abs(dy)) for dx, dy in near if (d[0] + dx, d[1] + dy) not in dots
                    and 0 <= d[0] + dx < MAP[2]), default=4) for d in dots}
    cost, came, queue = {start: 0}, {start: None}, [(0, start)]
    while queue:
        c, d = heapq.heappop(queue)
        if c > cost[d]:
            continue
        for dx in -1, 0, 1:
            for dy in -1, 0, 1:
                n = d[0] + dx, d[1] + dy
                if n in free and (new := c + math.hypot(dx, dy) * (1 + 12 / free[n] ** 2)) < cost.get(n, 1e9):
                    cost[n], came[n] = new, d
                    heapq.heappush(queue, (new, n))
    ends = [d for d in cost if any(v in (rim, MAP[2] - rim - 1) for v in d)]
    end = max(ends, key=lambda d: math.dist(d, start))
    path = [end]
    while came[path[-1]]:
        path.append(came[path[-1]])
    return path[::-1]


def drive(game, log=print, frames=60 * 240):
    """From the start of the ride to its end. True: the ride is over."""
    def place():
        x, _, z = struct.unpack("<3i", game.read(PLACE, 12))
        return x / 65536, z / 65536
    end, path, at, last, still = game.frame + frames, None, 0, None, 0
    while game.frame < end and game.u16(0x8011C944) == RIDE:
        x, z = place()
        if path is None:
            here, dots = (x / 4, z / 4), sand(game)
            path = way(dots, min(dots, key=lambda d: math.dist(d, here)), edge(game))
            while len(path) < 6:
                path.append(path[-1])
            log(f"sandflier: {len(path)} dots from {path[0]} to {path[-1]}")
        at = min(range(at, min(at + 12, len(path))), key=lambda i: math.dist((x / 4, z / 4), path[i]))
        ahead = path[min(at + 4, len(path) - 1)]
        if at >= len(path) - 5:              # out over the edge
            ahead = ahead[0] + 4 * (path[-1][0] - path[-6][0]), ahead[1] + 4 * (path[-1][1] - path[-6][1])
        want = math.atan2(ahead[0] * 4 + 2 - x, ahead[1] * 4 + 2 - z) / math.tau * 4096
        turn = (want - game.u16(HEADING) + 2048) % 4096 - 2048
        keys = [] if abs(turn) < 60 else ["LEFT" if turn > 0 else "RIGHT"]
        keys += ["!CIRCLE"] if abs(turn) < 500 else ["!CROSS"] if abs(turn) > 900 and last and math.dist(last, (x, z)) > .6 else []
        still = still + 1 if last and math.dist(last, (x, z)) < .05 else 0
        if still > 60:                       # against a wall: turn on the spot, then on
            game.step(30, "LEFT" if turn > 0 else "RIGHT")
            game.step(30, "!CIRCLE")
            still = 0
        last = x, z
        game.step(4, *keys)
        if getattr(game, "watch_ride", False) and game.frame % 120 < 4:
            log(f"  {game.frame} at {x:.1f},{z:.1f} way {at}/{len(path)} heading {game.u16(HEADING)} want {want:.0f} {keys}")
    return game.u16(0x8011C944) != RIDE
