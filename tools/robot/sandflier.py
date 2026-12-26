"""The sandflier: from one end of a way through the desert to the other.

The way is a map of 22 x 22 squares, each 16 steps wide, in the ride's own code; which of the four ways is at 0x801F7C1C.
A square holds 0 for open sand, 0x38 for rock and anything else for a piece with walls. How those run shows in the little
map on the screen, where a dot is 4 steps: the robot reads it off the picture once and steers along the middle of the sand.
"""
import heapq
import math
import struct

RIDE = 0x824
PLACE, HEADING = 0x80119394, 0x801193CA      # x and z, a step is 0x10000; 0 is south, 0x400 east, of 0x1000
SPEED = 0x801F7BE4                           # what is added to x, and at +8 to z
MAP = 13, 125, 88                            # the little map on the screen: its corner and its size, a dot for 4 steps
RIM = 3                                      # what is drawn over its edge


def sand(game, picture):
    """The dots of the little map that are sand."""
    from PIL import Image
    im = Image.open(picture).convert("RGB")
    k = im.size[0] // 320
    dot = lambda x, y: im.getpixel(((MAP[0] + x) * k + k // 2, (MAP[1] + y) * k + k // 2))
    return {(x, y) for x in range(RIM, MAP[2] - RIM) for y in range(RIM, MAP[2] - RIM) if sum(dot(x, y)) < 330 and dot(x, y)[0] < 120}


def way(dots, start, goal=None):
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
    ends = [d for d in cost if any(v < RIM + 3 or v >= MAP[2] - RIM - 3 for v in d)]
    end = goal or max(ends, key=lambda d: math.dist(d, start))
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
            picture = game.shot("sandflier")
            here = round(x / 4), round(z / 4)
            dots = sand(game, picture) if picture else set()
            if len(dots) < 500:
                game.step(30)
                continue
            dots |= {(here[0] + a, here[1] + b) for a in range(-4, 5) for b in range(-2, 3)
                     if RIM <= here[0] + a < MAP[2] - RIM and RIM <= here[1] + b < MAP[2] - RIM}
            path = way(dots, min(dots, key=lambda d: math.dist(d, here)))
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
        keys += ["CIRCLE"] if abs(turn) < 500 else ["CROSS"] if abs(turn) > 900 and last and math.dist(last, (x, z)) > .6 else []
        still = still + 1 if last and math.dist(last, (x, z)) < .05 else 0
        if still > 60:                       # against a wall: turn on the spot, then on
            game.step(30, "LEFT" if turn > 0 else "RIGHT")
            game.step(30, "CIRCLE")
            still = 0
        last = x, z
        game.step(4, *keys)
        if getattr(game, "watch_ride", False) and game.frame % 120 < 4:
            log(f"  {game.frame} at {x:.1f},{z:.1f} way {at}/{len(path)} heading {game.u16(HEADING)} want {want:.0f} {keys}")
    return game.u16(0x8011C944) != RIDE
