"""Where one can walk: the game's own rules for a step, for finding a way across a map.

A place is (x, z, floor). The kinds of ground, the edges between them and the ledges to jump from follow the
documentation of bof4-recomp; heights and stairs are asked of the game's own code (mips.py).
"""
import struct

from mips import Cpu

WAYS = (0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1)      # x, z; the game counts them like this
SECTION, BLOCK = 0x8011C946, 0x8011C954
HEIGHT, NEXT, OTHER_FLOOR = 0x8014A8A0, 0x80153A3C, 0x80153958      # (position, floor): how high; (from, to, way, 1): the place next to it;
                                                             # (position, floor, code): where stairs or a jump come out


class Ground:
    def __init__(self, ram, there=lambda address: address):
        """there: where the game that runs has what the American one has at an address."""
        self.cpu, self.floors, self.heights, self.there = Cpu(ram), {}, {}, there
        self.block, self.section = self.cpu.load(there(BLOCK), 4), self.cpu.load(there(SECTION), 1)

    def floor(self, n):
        """One floor as (width, height, codes)."""
        if n not in self.floors:
            load, b = self.cpu.load, self.block
            shape = b + load(b + 0xC4 + 4 * (self.section + n), 4)
            grid = b + load(b + 4 + 4 * load(shape, 1), 4)
            w, h = 2 * load(grid, 2), 2 * load(grid + 2, 2)
            at = (b + load(b + 0xA4 + 4 * load(shape + 1, 1), 4)) & 0x1FFFFF
            self.floors[n] = w, h, bytes(self.cpu.ram[at:at + w * h])
        return self.floors[n]

    def code(self, p):
        w, h, codes = self.floor(p[2])
        return codes[p[1] * w + p[0]] if 0 <= p[0] < w and 0 <= p[1] < h else 0x10

    def height(self, p):
        if p not in self.heights:
            self.heights[p] = self.cpu.call(self.there(HEIGHT), self.cpu.words(p[0] << 16, 0, p[1] << 16), p[2])
        return self.heights[p]

    @staticmethod
    def edge(a, b):
        """Whether ground a and ground b may touch in a step."""
        if b in (0x10, 0x12, 0x13, 0x30, 0x50, 0xA3, 0xFF) or b >> 4 == 4:
            return False
        for one, kind in (0x2F, 10), (0x2E, 11), (0x2D, 7), (0x2C, 14), (0x2B, 12):
            if a == one and b >> 4 == kind or b == one and a >> 4 == kind:
                return False
        return not (a == 0xA3 and b >> 4 == 7 or a >> 4 == 7 and b == 0x2D or a >> 4 == b >> 4 == 2 and (a ^ b) & 1)

    def level(self, a, b):
        return self.code(b) in (0x11, 0xA4) or abs(self.height(a) - self.height(b)) <= 0x10000

    def beside(self, p, d):
        """The place one step from here, on another floor when this is a stair or a ladder that leads there."""
        code, (dx, dz) = self.code(p), WAYS[d]
        if (code >> 4 == 12 or code >> 4 == 7 and code & 8) and d == (code & 3) * 2:
            cpu = self.cpu
            at = cpu.words(p[0] << 16, 0, p[1] << 16, p[2], 0, 0, 0, 0)
            cpu.call(self.there(NEXT), at, at + 16, d, 1)
            return p[0] + dx, p[1] + dz, cpu.load(at + 28, 1)
        return p[0] + dx, p[1] + dz, p[2]

    def jump(self, p, d):
        """0xE0 to 0xE3 is a ledge to jump from; the low bits say which way, bit 3 that the far side is another floor. A
        jump is three cells long, and from 0xE4, a stepping stone, it goes on for three more."""
        dx, dz = WAYS[d]
        for here in p, (p[0] + dx, p[1] + dz, p[2]):     # onto a ledge one has to jump; where one lands may be the next
            code = self.code(here)
            if code >> 4 != 14 or code == 0xE4 or (code & 3) * 2 != d:
                continue
            x, z, n = here
            for _ in range(8):
                x, z = x + 3 * dx, z + 3 * dz
                if code & 8:
                    at = self.cpu.words(x << 16, 0, z << 16, n)
                    self.cpu.call(self.there(OTHER_FLOOR), at, n, code)
                    n = self.cpu.load(at + 12, 1)
                code = self.code((x, z, n))
                if code != 0xE4:
                    return (x, z, n) if code >> 4 not in (1, 15) else None

    def steps(self, p, goals, shut, walls):
        """The places next to this one that can be walked to, each with its direction (8 more for a jump, 16 for a ladder).
        `goals` may be exits and the like, which are not walked over otherwise."""
        a = self.code(p)

        def side(by, b):
            c = self.code(by)
            return by[:2] not in goals and by not in goals and self.edge(a, c) and c >> 4 != 10 and self.level(p, by) and \
                not (c >> 4 == self.code(b) >> 4 == 7 or c >> 4 == self.code(b) >> 4 == 2 and (c ^ self.code(b)) & 1)

        for d in range(8):
            if (p, d) in walls:
                continue
            if d % 2 == 0 and (to := self.jump(p, d)):
                yield to, d + 8
                continue
            n = self.beside(p, d)
            if a >> 4 == 11 and (a & 3) * 2 == d:
                yield n, d + 8               # 0xB0 to 0xB3: a drop to hop down, never up again
                continue
            if a >> 4 == self.code(n) >> 4 == 7 and (a & 3) * 2 == d and abs(self.height(p) - self.height(n)) > 0x10000:
                yield n, d + 16              # 0x70 to 0x73: the foot or the head of a ladder, the low bits say where to
                continue
            if self.code(n) >> 4 == 13 and self.height(n) >= self.height(p):
                continue                     # a slope to slide down, too steep to walk up
            if n[:2] not in goals and n not in goals:
                c = self.code(n)             # 0x11 and 0xF0 to 0xF2 can't be stood on, but a diagonal step may cut past them
                if n in shut or c in (0x11, 0xF0, 0xF1, 0xF2) or c >> 4 == 10 or c >> 4 == 14 and (d % 2 or (c & 3) * 2 == d) or not self.edge(a, c) or not self.level(p, n):
                    continue
            if d % 2 and not (side(self.beside(p, d - 1), n) and side(self.beside(p, (d + 1) % 8), n)):
                continue
            yield n, d
