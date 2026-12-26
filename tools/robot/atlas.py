"""Which map leads where, read from the disc: the first step of the way from one map to another.

    python tools/robot/atlas.py "YOUR DISC.cue" 1021 20d       (map numbers in hex)
"""
import json
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from make_code_map import SECTOR, Disc

KINDS = dict(M=0x1000, S=0x200, D=0x400, E=0x800)
OVERLAY = 0x801F0800                         # where the part of a map with its data is loaded
WORLD, OUT = 0x805, (0x805, 0, 1)           # the world map, and how exits call it


def part(data, address):
    """One part of an EMI file: the one that is loaded at this address."""
    count, at = struct.unpack_from("<I", data, 0)[0], SECTOR
    for i in range(count):
        size, load = struct.unpack_from("<2I", data, 16 + 16 * i)
        if load == address:
            return data[at:at + size]
        at += (size + SECTOR - 1) // SECTOR * SECTOR
    return b""


def exits(data, maps):
    """The exits of each section of a map, as [[(map, section, x, z, facing), ...], ...]: where it leads and the cell there. `maps`: the
    numbers of all maps there are."""
    end, best = OVERLAY + len(data), (2, [])
    words = struct.unpack(f"<{len(data) // 4}I", data[:len(data) // 4 * 4])
    inside = lambda a: OVERLAY <= a < end

    def section(at):
        rows, at = [], at - OVERLAY
        while at + 2 <= len(data) and len(rows) < 64:
            to = struct.unpack_from("<H", data, at)[0]
            if to == 0xFFFF:
                return rows
            if to not in maps and to not in OUT or at + 12 > len(data):
                break
            x, z, facing = struct.unpack_from("<hhxB", data, at + 6)
            rows.append((WORLD if to in OUT else to, 0 if to in OUT else data[at + 2], x / 256, z / 256, facing))
            at += 12
        return None

    for i in range(len(words) - 15):         # the map's list of pointers: sixteen that point inside or nowhere, the first to its exits
        row = words[i:i + 16]
        good = sum(map(inside, row))
        if good <= best[0] or row[0] % 4 or not inside(row[0]) or not all(a == 0 or inside(a) for a in row):
            continue
        out, at = [], (row[0] - OVERLAY) // 4
        while at < len(words) and inside(words[at]) and len(out) < 16 and (rows := section(words[at])) is not None:
            out.append(rows)
            at += 1
        if any(out):
            best = good, out
    return best[1]


def doors(disc):
    """Every exit of every section on the disc: {(map, section): [(map, section, x, z, facing), ...]}."""
    d = Disc(Path(disc))
    files = {KINDS[m[1]] + int(m[2]): name for name in d.files if (m := re.search(r"/AREA([MSDE])(\d+)\.EMI$", name))}
    return {(number, section): to for number, name in files.items()
            for section, to in enumerate(exits(part(d.read(name), OVERLAY), files))}


def atlas(disc, keep=None):
    """{(map, section): [(map, section), ...]} for the whole disc. It takes a moment, so it can be kept in a file."""
    if keep and keep.exists():
        return {tuple(a): [tuple(b) for b in to] for a, to in json.loads(keep.read_text())}
    ways = {a: sorted({b[:2] for b in to}) for a, to in doors(disc).items()}
    if keep:
        keep.write_text(json.dumps([[a, to] for a, to in ways.items()]))
    return ways


def route(ways, here, to):
    """The maps on the shortest way from `here`, (map, section), to the map `to`; None without one. Not over the world map."""
    came, queue = {here: None}, [here]
    for at in queue:
        if at[0] == to:
            way = []
            while came[at]:
                way.insert(0, at)
                at = came[at]
            return way
        for n in ways.get(at, ()) if at[0] != WORLD else ():
            if n not in came:
                came[n] = at
                queue.append(n)
    return None


if __name__ == "__main__":
    ways = atlas(sys.argv[1])
    print(len(ways), "sections")
    way = route(ways, (int(sys.argv[2], 16), 0), int(sys.argv[3], 16))
    print(way and " ".join(f"{m:04x}.{s}" for m, s in way))
