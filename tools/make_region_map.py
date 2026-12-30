#!/usr/bin/env python3
"""Write what the game of another country needs, here called japan: src/japan_where.inc and src/japan_code.inc (its addresses, for
src/bof4_where.h), game_japan.toml and title_japan.toml. Run tools/make_code_map.py --region japan first: aot/overlays_japan.json and
seeds/japan_funcs.txt are its work.

    python tools/make_region_map.py japan --usa "Breath of Fire IV (USA).cue" --disc "Breath of Fire IV (Japan).cue"

Both discs hold the same program, translated from the same source: the same files, the same pieces, nearly the same instructions. Each
piece of the American one is laid over its twin, instruction by instruction, with the addresses inside them left out. What lies where
in the one then says where it lies in the other. An address that this does not settle stops the tool. The output holds addresses, sizes
and hashes, and single instructions our code looks for; nothing else of the game.
"""
import argparse
import bisect
import collections
from concurrent.futures import ProcessPoolExecutor
import difflib
import hashlib
import json
from pathlib import Path
import re
import struct
import sys
import textwrap
import zlib

from make_code_map import ROOT, SECTOR, SLOTS, Disc, code_run, returns_in, starts, words

REGIONS = {"japan": {"id": "SLPS-02728", "exe": "SLPS_027.28", "say": "Japanese", "disc": "Breath of Fire IV - Utsurowazaru Mono (Japan)", "load": 0x800F0800}}
# Many programs of the game lie at the same address, at different times. Which one our source means, where the start of a function does
# not tell already.
MEANT = {
    **dict.fromkeys((0x801AA660, 0x801C6EC0, 0x801C79B8, 0x801C8390, 0x801C2924, 0x801B7284, 0x801B9858, 0x801C35CC), "AREAB000.EMI"),
    **dict.fromkeys((0x801AF694, 0x801AF9A8), "SYSTEM/SHOP.EMI"),
    **dict.fromkeys((0x801C3B1D, 0x801B86DC), "WORLD/AREAD075.EMI"),
    **dict.fromkeys((0x801F8A28, 0x801FA718, 0x801FA810), "SCENARIO/SCE04.EMI"),
    **dict.fromkeys((0x801F1428, 0x801F26B8, 0x801F26CE, 0x801F26D0, 0x801F26D4, 0x801F26D6), "WORLD/AREAM000.EMI"),
    **dict.fromkeys((0x801F7C0C, 0x801F7C1C), "WORLD/AREAE036.EMI"),
    **dict.fromkeys((0x801CCA50, 0x801CDAC0, 0x801CDDB0, 0x801D0AA0), "BATTLE/BTLEND.EMI"),
    **dict.fromkeys((0x801CE370, 0x801CFE5C, 0x801D9948), "BATTLE/BTLRET.EMI"), **dict.fromkeys((0x801CCFE0, 0x801CF29C), "SYSTEM/DEMO.EMI"),
}
# By hand: the memory our own code borrows. The American game leaves the space between the texts of a menu and the names free. The
# Japanese one is full there, but its lines take less room: no map or battle has any behind 80013700, and the next file goes to 80016000.
KNOWN = {"japan": {0x8001D000: 0x80013800, 0x8001D640: 0x80013E40, 0x8001D7E0: 0x80013FE0, 0x8001DF00: 0x80014700, 0x8001F000: 0x80015800,
                   0x801EB292: 0x801ECA75}}       # the texts of the main menu lie elsewhere; this is the line below "Save", the 18th


NAMES = 0x80021800                      # items, weapons, armor, accessories, skills
FOE = 0x801F5800, 0xA0, 0x108           # a battle's own part: its kinds of enemy, 8 letters and a number each


def low(w):
    return (w & 0xFFFF) - (w << 1 & 0x10000)


def shape(w):
    """An instruction without the address in it. Offsets from the stack stay."""
    op, base = w >> 26, w >> 21 & 31
    if op in (2, 3):
        return op << 26
    if op == 15 and 0x8000 <= w & 0xFFFF <= 0x8020:
        return w & 0xFFFF0000 | 0x8000
    if (op in (9, 13) or 32 <= op <= 46) and base != 29:
        return w & 0xFFFF0000
    return w


def lay_over(a, b, k=6):
    """Runs (i, j, n) with a[i:i+n] == b[j:j+n], both rising: from groups of six that occur once, then in between them."""
    def once(x):
        seen = {}
        for i in range(len(x) - k + 1):
            group = tuple(x[i:i + k])
            seen[group] = -1 if group in seen else i
        return seen
    left, right = once(a), once(b)
    pairs = sorted((i, right[g]) for g, i in left.items() if i >= 0 and right.get(g, -1) >= 0)
    tails, last, before = [], [], [-1] * len(pairs)
    for n, (_, j) in enumerate(pairs):
        q = bisect.bisect_left(tails, j)
        before[n] = last[q - 1] if q else -1
        tails[q:q + 1], last[q:q + 1] = [j], [n]
    chain, n = [], last[-1] if last else -1
    while n >= 0:
        chain.append(pairs[n])
        n = before[n]
    runs, x, y = [], 0, 0

    def between(i, j):
        if i > x and j > y and (i - x) * (j - y) < 9_000_000:
            for m in difflib.SequenceMatcher(None, a[x:i], b[y:j], autojunk=False).get_matching_blocks():
                if m.size > 1:
                    runs.append((x + m.a, y + m.b, m.size))
    for i, j in reversed(chain):
        if i < x or j < y:
            continue
        while i > x and j > y and a[i - 1] == b[j - 1]:
            i, j = i - 1, j - 1
        between(i, j)
        n = 0
        while i + n < len(a) and j + n < len(b) and a[i + n] == b[j + n]:
            n += 1
        runs.append((i, j, n))
        x, y = i + n, j + n
    between(len(a), len(b))
    return runs


class Piece:
    def __init__(self, name, usa_at, usa, there_at, there, first, end, entries):
        """first, end: where its code lies in it, in bytes; the rest is tables and text."""
        self.name, self.usa_at, self.there_at, self.entries = name, usa_at, there_at, entries
        self.usa, self.there, self.code = words(usa), words(there), (usa_at + first, usa_at + end)
        self.runs = lay_over([shape(w) for w in self.usa], [shape(w) for w in self.there])
        self.begins = [r[0] for r in self.runs]
        self.known = sum(r[2] for r in self.runs) / max(1, len(self.usa))
        self.named = collections.defaultdict(collections.Counter)
        for a, b in self.names():
            self.named[a][b] += 1

    def holds(self, address):
        return self.usa_at <= address < self.usa_at + 4 * len(self.usa)

    def twin(self, address):
        i, odd = divmod(address - self.usa_at, 4)
        n = bisect.bisect(self.begins, i) - 1
        if n >= 0 and i < self.runs[n][0] + self.runs[n][2]:
            return self.there_at + 4 * (self.runs[n][1] + i - self.runs[n][0]) + odd
        return None

    def names(self):
        """Pairs of addresses that an instruction, or a pair of them, names in both."""
        high, end = {}, None
        for i, j, n in self.runs:
            if (i, j) != end:
                high = {}
            for k in range(n):
                a, b = self.usa[i + k], self.there[j + k]
                op, rs, rt, rd = a >> 26, a >> 21 & 31, a >> 16 & 31, a >> 11 & 31
                if op == 3:
                    yield 0x80000000 | (a & 0x3FFFFFF) << 2, 0x80000000 | (b & 0x3FFFFFF) << 2
                elif op == 15 and 0x8000 <= a & 0xFFFF <= 0x8020 and 0x8000 <= b & 0xFFFF <= 0x8020:
                    high[rt] = (a & 0xFFFF) << 16, (b & 0xFFFF) << 16
                elif op in (9, 13) or 32 <= op <= 46:
                    if rs in high:
                        yield (high[rs][0] | a & 0xFFFF, high[rs][1] | b & 0xFFFF) if op == 13 else (high[rs][0] + low(a), high[rs][1] + low(b))
                    if op <= 38:
                        high.pop(rt, None)
                elif op == 0 and a & 63 == 0x21 and (rs in high) != (rt in high):
                    high[rd] = high[rs if rs in high else rt]
                elif op == 0 and a & 63 not in (8, 0x11, 0x13, 0x18, 0x19, 0x1A, 0x1B):
                    high.pop(rd, None)
                elif op in (8, 10, 11, 12, 14):
                    high.pop(rt, None)
            end = i + n, j + n


def make(job):
    return Piece(*job)


class Where:
    def __init__(self, pieces, loads, known):
        self.pieces, self.loads, self.known, self.named = pieces, loads, known, collections.defaultdict(collections.Counter)
        for p in pieces:
            for a, count in p.named.items():
                self.named[a].update(count)

    @staticmethod
    def near(named, address):
        """What lies on both sides of it moved by the same distance, so this did too."""
        order = sorted(named)
        n = bisect.bisect(order, address)
        both = [(a, named[a].most_common(1)[0][0] - a) for a in order[max(0, n - 1):n + 1]]
        if len(both) == 2 and both[0][1] == both[1][1]:
            return address + both[0][1]
        return None

    def behind(self, address, function):
        """Where the call of `function` before this place comes back to. In the other game it has to be the same call."""
        there = self.find(function)[0]
        calls = [p for p in self.pieces if p.usa_at + 8 <= address < p.usa_at + 4 * len(p.usa) and p.usa[(address - p.usa_at) // 4 - 2] == 3 << 26 | function >> 2 & 0x3FFFFFF]
        found = {t for p in calls if (t := p.twin(address)) and p.there[(t - p.there_at) // 4 - 2] == 3 << 26 | (there or 0) >> 2 & 0x3FFFFFF}
        return (found.pop(), "behind its call") if len(found) == 1 else (None, f"calls {function:#x} in " + ", ".join(f"{p.name} -> {p.twin(address) or 0:#x}" for p in calls)[:200])

    def find(self, address):
        """(address there, how it is known), or (None, why not)."""
        if address in self.known:
            return self.known[address], "by hand"
        if address in MEANT:
            mine = [p for p in self.pieces if MEANT[address] in p.name]
            found = {t for p in mine if (t := p.named[address].most_common(1)[0][0] if p.named.get(address) else p.twin(address) if p.holds(address) and p.code[0] <= address < p.code[1]
                                         else self.near(p.named, address) or p.holds(address) and p.twin(address))}
            return (found.pop(), "meant") if len(found) == 1 else (None, f"{MEANT[address]}: {[hex(t) for t in found]}")
        begins = [p for p in self.pieces if address in p.entries]
        if begins:
            found = {p.twin(address) for p in begins}
            if len(found) == 1 and None not in found:
                return found.pop(), "a function"
            called = self.named[address].most_common(2) if address in self.named else []
            if called and (len(called) == 1 or called[0][1] > 20 * called[1][1]):
                return called[0][0], "called"
            return None, "functions of " + ", ".join(f"{p.name} -> {p.twin(address) or 0:#x}" for p in begins[:9])
        inside = [p for p in self.pieces if p.code[0] <= address < p.code[1]]
        if [p.name for p in inside] == ["boot"] and (found := inside[0].twin(address)):
            return found, "the boot program"
        if address in self.named:
            best = self.named[address].most_common(2)
            if len(best) == 1 or best[0][1] >= 20 * best[1][1]:
                return best[0][0], "data"
            return None, "named as " + ", ".join(f"{b:#x} ({n})" for b, n in best) + " by " + ", ".join(p.name for p in self.pieces if p.named.get(address))[:200]
        if len(self.loads.get(address, ())) == 1:
            return next(iter(self.loads[address])), "a file goes there"
        near = self.near(self.named, address)
        return (near, "between") if near else (None, "in " + ", ".join(p.name for p in inside)[:200] if inside else "nothing near it says")


def emi(data):
    """What a file of the game holds: (number, where it goes, bytes)."""
    at = SECTOR
    for i in range(struct.unpack_from("<I", data)[0]):
        size, load, number = struct.unpack_from("<III", data, 16 + 16 * i)
        yield number, load, data[at:at + size]
        at += (size + SECTOR - 1) // SECTOR * SECTOR


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("region", choices=REGIONS)
    for name in ("usa", "disc"):
        p.add_argument("--" + name, type=Path, required=True)
    p.add_argument("--list", action="store_true", help="say of every address how it was found")
    a = p.parse_args()
    region, about = a.region, REGIONS[a.region]
    usa, there = Disc(a.usa), Disc(a.disc)
    boots = usa.read("SLUS_013.24"), there.read(about["exe"])
    entry, load, size = [struct.unpack_from("<I", b, 16)[0] for b in boots], [struct.unpack_from("<I", b, 24)[0] for b in boots], [struct.unpack_from("<I", b, 28)[0] for b in boots]
    assert load[1] == about["load"]
    code = [b[SECTOR + e - 8 - l:] for b, e, l in zip(boots, entry, load)]
    ends = [4 * (returns_in(words(c))[-1] + 2) for c in code]
    jobs = [("boot", entry[0] - 8, code[0][:ends[0]], entry[1] - 8, code[1][:ends[1]], 0, ends[0],
             {int(x, 16) for x in re.findall(r"^0x\w+", (ROOT / "seeds/ghidra_funcs.txt").read_text(), re.M)})]
    loads, seen = collections.defaultdict(set), set()
    for name in sorted(usa.files):
        if not name.endswith(".EMI"):
            continue
        mine, theirs = list(emi(usa.read(name))), list(emi(there.read(name)))
        # The other one has a part more here and there: its letters.
        same = difflib.SequenceMatcher(None, [n for n, _, _ in mine], [n for n, _, _ in theirs], autojunk=False)
        pairs = [(mine[i], theirs[j]) for op, i, i2, j, j2 in same.get_opcodes() if op == "equal" or op == "replace" and i2 - i == j2 - j for i, j in zip(range(i, i2), range(j, j2))]
        for (n, to, body), (_, to2, body2) in pairs:
            loads[to].add(to2)
            if to in SLOTS and struct.pack("<I", 0x03E00008) in body and returns_in(words(body)) and (to, body, to2, body2) not in seen:
                seen.add((to, body, to2, body2))
                first, end = code_run(body, to, set())
                jobs.append((f"{name}#{n}", to, body, to2, body2, first, end, starts(body, to, first, end)))
    with ProcessPoolExecutor(6) as pool:
        pieces = list(pool.map(make, jobs, chunksize=4))
    total = sum(len(q.usa) for q in pieces)
    print(f"{len(pieces)} pieces, {sum(q.known * len(q.usa) for q in pieces) / total:.2%} of {total} words laid over")

    where, table, open_, how_many = Where(pieces, loads, KNOWN[region]), {}, [], collections.Counter()
    left_out = re.compile(r"^#ifndef BOF4_" + region.upper() + r"\n.*?^#(?:else|endif)\b", re.M | re.S)
    source = {path: left_out.sub(lambda m: "\n" * m[0].count("\n"), path.read_text(encoding="utf-8")) for path in sorted((ROOT / "src").glob("*.*")) + [ROOT / "game.toml", ROOT / "title.toml"]}
    for path, text in source.items():
        for number, line in enumerate(text.splitlines(), 1):
            if line.lstrip().startswith("#") or line.startswith(("load_address", "entry_pc", "stack_base")):
                continue
            wanted = [(int(x, 16), None) for x in re.findall(r"\bus\((0x[0-9A-Fa-f]{8})\)" if path.suffix != ".toml" else r"\b0x80[01][0-9A-Fa-f]{5}\b", line)]
            wanted += [(int(x, 16), int(y, 16)) for x, y in re.findall(r"\bbehind\((0x[0-9A-Fa-f]{8}), (0x[0-9A-Fa-f]{8})\)", line)]
            for address, function in wanted:
                if address | bool(function) in table:
                    continue
                found, how = where.behind(address, function) if function else where.find(address)
                address |= bool(function)               # odd: a place a function comes back to
                found = found and found | bool(function)
                if found is None:
                    open_.append(f"{address:#x} {path.name}:{number} {how}")
                else:
                    table[address] = found
                    how_many[how] += 1
                    if a.list:
                        print(f"{address:#x} {found:#x} {found - address:+#x} {how} {path.name}:{number}")
    said = {}
    for path, text in source.items():
        for at, index, word in re.findall(r"\bcode\((0x[0-9A-F]{8}), (\d), (0x[0-9A-F]{8})\)", text):
            at, index, word = int(at, 16), int(index), int(word, 16)
            reads = {q.there[(t - q.there_at) // 4 + index] for q in pieces if q.holds(at) and (t := table.get(at)) and q.there_at <= t < q.there_at + 4 * len(q.there) - 16
                     and q.usa[(at - q.usa_at) // 4 + index] == word and shape(q.there[(t - q.there_at) // 4 + index]) == shape(word)}
            if len(reads) == 1:
                said[at, index] = reads.pop()
            else:
                open_.append(f"{at:#x} {path.name} code {index}, {word:#x}: {len(reads)} readings {[hex(r) for r in reads]}")
    print(len(table), "addresses and", len(said), "instructions settled,", len(set(open_)), "open;", dict(how_many))
    print(*sorted(set(open_)), sep="\n")

    there.image.seek(0)
    sums, crc, length = {k: hashlib.new(k) for k in ("md5", "sha1", "sha256")}, 0, 0
    while part := there.image.read(1 << 22):
        crc, length = zlib.crc32(part, crc), length + len(part)
        for h in sums.values():
            h.update(part)
    sums = {k: h.hexdigest() for k, h in sums.items()} | {"crc32": f"{crc:08x}"}
    folder, exe = f"build/disc_{region}", about["exe"]
    settings = {"id": f'"{about["id"]}"', "exe": f'"{folder}/{exe}"', "disc": f'"{folder}/{about["disc"]}.cue"',
                "load_address": f'"{load[1]:#010x}"', "entry_pc": f'"{entry[1]:#010x}"', "text_size": f'"{size[1]:#010x}"',
                "bin_name": f'"{about["disc"]} (Track 1).bin"', "cue_name": f'"{about["disc"]}.cue"', "boot_exe": f'"{exe}"',
                "known_sizes": f"[{length}]", **{"known_" + k: f'["{v}"]' for k, v in sums.items()}, "seeds": f'"seeds/{region}_funcs.txt"'}
    section, lines = "", [f"# Written by tools/make_region_map.py from game.toml: the {about['say']} game, {about['id']}. Do not edit.", ""]
    for line in (ROOT / "game.toml").read_text(encoding="utf-8").splitlines():
        if line.startswith("["):
            section = line
        key = line.split(" = ")[0]
        if key == "out_dir":
            line = f'out_dir = "{folder if section == "[prepare_disc]" else f"build/generated/{region}"}"'
        elif settings.get(key):
            line = f"{key} = {settings[key]}"
        elif line.startswith("#"):
            continue
        else:
            line = re.sub(r"\b0x80[01][0-9A-Fa-f]{5}\b", lambda m: f"0x{table[int(m[0], 16)]:08X}" if int(m[0], 16) in table and section.startswith("[widescreen") else m[0], line)
        if line or lines[-1]:
            lines.append(line)
    (ROOT / f"game_{region}.toml").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    sites = [table[int(x, 16)] for x in re.findall(r"0x[0-9A-F]{8}", re.search(r"native_idle_wait_sites = .*", (ROOT / "title.toml").read_text(encoding="utf-8"))[0])]
    (ROOT / f"title_{region}.toml").write_text("# Written by tools/make_region_map.py. The rest is that of title.toml.\n"
        'inherits = "title.toml"\n\n[title]\nexecutable = "BreathOfFire4' + region.title() + '"\ngame_config = "game_' + region + '.toml"\n\n[build]\n'
        'definitions = ["BOF4_' + region.upper() + '"]\nnative_idle_wait_sites = [' + ", ".join(f'"0x{x:08X}"' for x in sites) + "]\n", encoding="utf-8", newline="\n")
    (ROOT / f"src/{region}_where.inc").write_text(f"/* Written by tools/make_region_map.py: an address of the American game, and where the same lies in the {about['say']} one. */\n"
        + "".join(f"{{0x{x:08X}, 0x{y:08X}}},\n" for x, y in sorted(table.items())), encoding="utf-8", newline="\n")
    (ROOT / f"src/{region}_code.inc").write_text(f"/* Written by tools/make_region_map.py: an instruction in the American game, by its place, and what the {about['say']} one has there. */\n"
        + "".join(f"{{0x{x:08X}, {i}, 0x{w:08X}}},\n" for (x, i), w in sorted(said.items())), encoding="utf-8", newline="\n")
    # Our own pages are in English and their letters know no Japanese: there the names of things and enemies are the American ones.
    game = next(body for _, to, body in emi(usa.read("BIN/SYSTEM/INIT.EMI")) if to == NAMES)

    def called(kind, which):
        lists = struct.unpack_from("<I", game, 4 * kind)[0]
        at = lists + struct.unpack_from("<H", game, lists + 2 * which)[0]
        return game[at:game.index(b"\0", at)].decode("ascii", "replace").strip()
    counts = [struct.unpack_from("<H", game, struct.unpack_from("<I", game, 4 * kind)[0])[0] // 2 for kind in range(5)]
    foes = collections.defaultdict(collections.Counter)
    for name in sorted(usa.files):
        for _, to, body in emi(usa.read(name)) if name.endswith(".EMI") else ():
            for at in range(FOE[1], len(body) - FOE[2] + 1, FOE[2]) if to == FOE[0] else ():
                if body[at] and body[at + 8]:
                    foes[body[at + 8]][body[at:at + 8].split(b"\0")[0].decode("ascii", "replace").strip()] += 1
    quoted = lambda names: textwrap.fill(", ".join(json.dumps(n).replace(" ", "\0") for n in names), 160, initial_indent="    ", subsequent_indent="    ",
                                         break_long_words=False, break_on_hyphens=False).replace("\0", " ")
    (ROOT / f"src/{region}_names.inc").write_text("/* Written by tools/make_region_map.py: what the American game calls things, by kind and number, and enemies by number. */\n"
        + "".join(f"const char *const kThings{kind}[] = {{\n{quoted(called(kind, i) for i in range(n))}}};\n" for kind, n in enumerate(counts))
        + f"const char *const kFoes[256] = {{\n{quoted(foes[i].most_common(1)[0][0] if i in foes else '' for i in range(256))}}};\n", encoding="utf-8", newline="\n")
    if open_:
        sys.exit(1)


if __name__ == "__main__":
    main()
