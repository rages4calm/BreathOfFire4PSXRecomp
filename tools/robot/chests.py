"""Every chest on the disc: its number, where it stands and what is in it.

    python tools/robot/chests.py "YOUR DISC.cue"

A map's data has one list of who and what is there (pointer +0x10 of its header), read by 801DFDE8: records whose length hangs
on their first byte, between questions about the story. A chest is a record of kind 9: number, 0, x, z, direction, kind of
thing (0 item, 1 weapon, 2 armor, 3 accessory, 255 money), which one, how many, 0. Money is the last two together.
"""
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from atlas import KINDS, OVERLAY, part
from make_code_map import Disc

RECORD = bytes((13, 13, 13, 13, 13, 13, 13, 12, 7, 10, 20, 20, 20, 3, 2, 2, 2, 2, 2, 2, 13, 13))      # 801E3408
WORDS = {6: 2, 12: 0, 14: 2}                 # how many bytes a question has behind it; one when it is not here
CHEST, END, ALWAYS = 9, 0xFF, 255


def records(data, at):
    """The records of a list, or None when it is none."""
    out = []
    while at < len(data) and len(out) < 1000:
        c = data[at]
        if c == END:
            return out
        if c >= 0xF8:
            at += 2 if c < 0xFA else 1
        elif c >= 0xF0:
            at += 1
            for _ in range(2 if c in (0xF1, 0xF2, 0xF4, 0xF5) else 1):
                at += 1 + WORDS.get(data[at], 1) if at < len(data) else 1
        elif c < len(RECORD):
            out.append((at, data[at:at + RECORD[c]]))
            at += RECORD[c]
        else:
            return None
    return None


def header(data):
    """The sixteen pointers a map's data begins with, wherever they are in it."""
    words, end = struct.unpack(f"<{len(data) // 4}I", data[:len(data) // 4 * 4]), OVERLAY + len(data)
    inside = lambda a: OVERLAY <= a < end
    lists = lambda a: not a or a % 4 == 0 and inside(words[(a - OVERLAY) // 4])
    for strict in True, False:
        best = 2, None
        for i in range(len(words) - 15):
            row = words[i:i + 16]
            good = sum(map(inside, row))
            if (good < best[0] or not inside(row[0]) or not lists(row[0]) or not all(a == 0 or inside(a) for a in row)
                    or strict and not all(lists(row[n]) for n in (2, 3, 5, 14)) or row[4] and records(data, row[4] - OVERLAY) is None):
                continue
            best = good, row
        if best[1]:
            return best[1]
    return None


def chests(disc):
    """[(map, address of the record, number, x, z, kind, which, how many)], those without a number of their own left out."""
    d, out = Disc(Path(disc)), []
    files = {KINDS[m[1]] + int(m[2]): name for name in d.files if (m := re.search(r"/AREA([MSDE])(\d+)\.EMI$", name))}
    for number, name in sorted(files.items()):
        data = part(d.read(name), OVERLAY)
        row = header(data) if data else None
        for at, r in records(data, row[4] - OVERLAY) if row and row[4] else ():
            if r[0] == CHEST and r[1] != ALWAYS:
                out.append((number, OVERLAY + at, r[1], r[3], r[4], *r[6:9]))
    return out


if __name__ == "__main__":
    found = chests(sys.argv[1])
    for number, at, n, x, z, kind, which, many in sorted(found, key=lambda r: r[2]):
        print(f"{n:3} map {number:04X} at ({x}, {z}), {at:08X}: " + (f"{which | many << 8} zenny" if kind == 255 else f"kind {kind}, number {which:#04x}, {many}"))
    table = re.search(r"kPlaces = \{(.*?)\n\};", (Path(__file__).resolve().parents[2] / "src/bof4_guide.cpp").read_text(encoding="utf-8"), re.S)[1]
    listed = [int(n) for row in re.findall(r"\{([\d, ]+)\}", table) for n in row.split(",")]
    print(len({r[2] for r in found}), "chests;", "the guide lists each once" if sorted(listed) == sorted({r[2] for r in found}) else "THE GUIDE'S LIST IS WRONG")
