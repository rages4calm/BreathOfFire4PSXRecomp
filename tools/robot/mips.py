"""Run one of the game's own functions on a copy of its memory, without touching the game.

    cpu = Cpu(ram)                       # 2 MB, as read from the running game
    height = cpu.call(0x8014A8A0, position, layer)

Only plain arithmetic, memory and jumps: enough for questions like "how high is the ground here?".
"""
import struct

STACK, POCKET, END = 0x801FF000, 0x801FF800, 0xFFFFFFF0        # free memory near the top; an address no code has


def signed(v, bits=32):
    return v - (1 << bits) if v >> (bits - 1) & 1 else v


class Cpu:
    def __init__(self, ram):
        self.ram, self.scratch = bytearray(ram), bytearray(1024)

    def _at(self, a):
        a &= 0x1FFFFFFF
        if a < 0x200000:
            return self.ram, a
        if 0x1F800000 <= a < 0x1F800400:
            return self.scratch, a - 0x1F800000
        raise RuntimeError(f"address {a:08x}")

    def load(self, a, size):
        m, i = self._at(a)
        return int.from_bytes(m[i:i + size], "little")

    def store(self, a, size, v):
        m, i = self._at(a)
        m[i:i + size] = (v & ((1 << 8 * size) - 1)).to_bytes(size, "little")

    def words(self, *values):
        """Put these numbers somewhere in memory and say where: for functions that want a position or the like."""
        for i, v in enumerate(values):
            self.store(POCKET + 4 * i, 4, v)
        return POCKET

    def call(self, function, *arguments, limit=200000):
        r = [0] * 32
        r[29], r[31] = STACK, END
        r[4:4 + len(arguments)] = [a & 0xFFFFFFFF for a in arguments]
        hi, lo, gte = 0, 0, [0] * 32
        pc, then = function, function + 4
        for _ in range(limit):
            if pc == END:
                return signed(r[2])
            i = pc & 0x1FFFFF
            w = struct.unpack_from("<I", self.ram, i)[0]
            here, pc, then = pc, then, then + 4
            op, s, t, d = w >> 26, w >> 21 & 31, w >> 16 & 31, w >> 11 & 31
            imm = w & 0xFFFF
            off = imm - 0x10000 if imm > 0x7FFF else imm
            a, b, to, v = r[s], r[t], t, None
            if op == 0:
                f, sh, to = w & 63, w >> 6 & 31, d
                if f == 0: v = b << sh
                elif f == 2: v = b >> sh
                elif f == 3: v = signed(b) >> sh
                elif f == 4: v = b << (a & 31)
                elif f == 6: v = b >> (a & 31)
                elif f == 7: v = signed(b) >> (a & 31)
                elif f == 8: then = a
                elif f == 9: v, then = here + 8, a
                elif f == 16: v = hi
                elif f == 17: hi = a
                elif f == 18: v = lo
                elif f == 19: lo = a
                elif f in (24, 25):
                    p = signed(a) * signed(b) if f == 24 else a * b
                    lo, hi = p & 0xFFFFFFFF, p >> 32 & 0xFFFFFFFF
                elif f in (26, 27):
                    x, y = (signed(a), signed(b)) if f == 26 else (a, b)
                    if y:
                        q = abs(x) // abs(y) * (1 if (x < 0) == (y < 0) else -1)
                        lo, hi = q & 0xFFFFFFFF, (x - q * y) & 0xFFFFFFFF
                    else:
                        lo, hi = 0xFFFFFFFF if x >= 0 else 1, x & 0xFFFFFFFF
                elif f in (32, 33): v = a + b
                elif f in (34, 35): v = a - b
                elif f == 36: v = a & b
                elif f == 37: v = a | b
                elif f == 38: v = a ^ b
                elif f == 39: v = ~(a | b)
                elif f == 42: v = int(signed(a) < signed(b))
                elif f == 43: v = int(a < b)
                else: raise RuntimeError(f"{here:08x}: function {f}")
            elif op == 1:
                if t & 0x1E == 0x10:
                    r[31] = here + 8
                if (signed(a) >= 0) == bool(t & 1):
                    then = here + 4 + 4 * off
            elif op in (2, 3):
                if op == 3:
                    r[31] = here + 8
                then = here & 0xF0000000 | (w & 0x3FFFFFF) << 2
            elif op in (4, 5):
                if (a == b) == (op == 4):
                    then = here + 4 + 4 * off
            elif op in (6, 7):
                if (signed(a) <= 0) == (op == 6):
                    then = here + 4 + 4 * off
            elif op in (8, 9): v = a + off
            elif op == 10: v = int(signed(a) < off)
            elif op == 11: v = int(a < off & 0xFFFFFFFF)
            elif op == 12: v = a & imm
            elif op == 13: v = a | imm
            elif op == 14: v = a ^ imm
            elif op == 15: v = imm << 16
            elif op == 18 and s == 0: v = gte[d]
            elif op == 18 and s == 4: gte[d] = b
            elif op == 18 and w & 0x200003F == 0x2000006:      # which way round do three points go?
                (x0, y0), (x1, y1), (x2, y2) = ((signed(p & 0xFFFF, 16), signed(p >> 16, 16)) for p in gte[12:15])
                gte[24] = (x0 * y1 + x1 * y2 + x2 * y0 - x0 * y2 - x1 * y0 - x2 * y1) & 0xFFFFFFFF
            else:
                at = (a + off) & 0xFFFFFFFF
                n = at & 3
                if op == 32: v = signed(self.load(at, 1), 8)
                elif op == 33: v = signed(self.load(at, 2), 16)
                elif op == 34: v = b & ((1 << (24 - 8 * n)) - 1) | self.load(at - n, 4) << (24 - 8 * n)
                elif op == 35: v = self.load(at, 4)
                elif op == 36: v = self.load(at, 1)
                elif op == 37: v = self.load(at, 2)
                elif op == 38: v = b & ~(0xFFFFFFFF >> 8 * n) | self.load(at - n, 4) >> 8 * n
                elif op == 40: self.store(at, 1, b)
                elif op == 41: self.store(at, 2, b)
                elif op == 42: self.store(at - n, n + 1, b >> (24 - 8 * n))
                elif op == 43: self.store(at, 4, b)
                elif op == 46: self.store(at, 4 - n, b)
                elif op == 58: self.store(at, 4, gte[t])
                else: raise RuntimeError(f"{here:08x}: operation {op}")
            if v is not None and to:
                r[to] = v & 0xFFFFFFFF
        raise RuntimeError(f"{function:08x} did not end")
