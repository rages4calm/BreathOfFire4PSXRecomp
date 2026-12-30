#!/usr/bin/env python3
"""Write aot/overlays.json, every code file the game loads from the disc, and seeds/ghidra_funcs.txt, the
functions of the boot program.

    python tools/make_code_map.py --disc "path/to/Breath of Fire IV (USA).cue"
    python tools/make_code_map.py --region japan --disc "path/to/Breath of Fire IV (Japan).cue"
    python tools/make_code_map.py --disc ... --check path/to/funcs.tsv

Most of the game's code sits in EMI containers on the disc. Everything here is found in the disc's own
bytes: which entries hold code, where the code starts and ends inside them, and where its functions
start. The output holds names, addresses, sizes and hashes only.

--check compares the result with a function list of bof4-recomp (columns space, entry, min, max, name)
and prints the differences. Nothing of that list is written.
"""
import argparse
import bisect
import collections
import csv
import hashlib
import json
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[1]
SECTOR = 2048
JR_RA = 0x03E00008
# Where the game loads code. An entry is code when it goes to one of these and holds a function return.
SLOTS = (0x8003E000, 0x800F8800, 0x8018D800, 0x801AA000, 0x801CC800, 0x801E6800, 0x801EE800, 0x801F0800, 0x801F8800)
# The Japanese game is 32 KB bigger, for its letters. What lies in front of it lies that much lower.
JAPAN_SLOTS = tuple(s - 0x8000 if s < 0x801A0000 else s for s in SLOTS)
REGIONS = {None: ("SLUS-01324", "SLUS_013.24", SLOTS), "japan": ("SLPS-02728", "SLPS_027.28", JAPAN_SLOTS)}


class Disc:
    def __init__(self, cue):
        track = cue.parent / re.search(r'FILE "([^"]+)"', cue.read_text())[1]
        self.path, self.image = track, track.open("rb")
        root = self.sectors(16, 1)
        self.files = dict(self._walk(*struct.unpack_from("<I4xI", root, 158)))

    def sectors(self, lba, count):
        self.image.seek(lba * 2352)
        raw = self.image.read(count * 2352)
        return b"".join(raw[i + 24:i + 24 + SECTOR] for i in range(0, len(raw), 2352))

    def _walk(self, lba, size, path=""):
        data, at = self.sectors(lba, (size + SECTOR - 1) // SECTOR), 0
        while at < len(data):
            length = data[at]
            if not length:
                at = (at // SECTOR + 1) * SECTOR
                continue
            where, extent = struct.unpack_from("<I4xI", data, at + 2)
            name = data[at + 33:at + 33 + data[at + 32]]
            if name not in (b"\0", b"\1"):
                name = path + name.decode("ascii").split(";")[0]
                if data[at + 25] & 2:
                    yield from self._walk(where, extent, name + "/")
                else:
                    yield name, (where, extent)
            at += length

    def read(self, name):
        lba, size = self.files[name]
        return self.sectors(lba, (size + SECTOR - 1) // SECTOR)[:size]


def words(body):
    return struct.unpack(f"<{len(body) // 4}I", body[:len(body) // 4 * 4])


def plausible(word):
    """Could a compiler have written this instruction? Pointers and small numbers decode too, so be strict."""
    op, rs, rt, rd, sa, fn = word >> 26, word >> 21 & 31, word >> 16 & 31, word >> 11 & 31, word >> 6 & 31, word & 63
    if word == 0:
        return True
    if op == 0:
        if fn in (0x00, 0x02, 0x03):
            return rs == 0 and rd != 0
        if fn in (0x04, 0x06, 0x07, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x2A, 0x2B):
            return sa == 0 and rd != 0
        if fn == 0x08:
            return word & 0x1FFFC0 == 0 and rs != 0
        if fn == 0x09:
            return rt == 0 and sa == 0 and rs != 0
        if fn in (0x10, 0x12):
            return rs == rt == sa == 0 and rd != 0
        if fn in (0x11, 0x13):
            return word & 0x1FFFC0 == 0
        if fn in (0x18, 0x19, 0x1A, 0x1B):
            return rd == sa == 0
        return fn == 0x0D
    if op == 1:
        return rt in (0, 1, 0x10, 0x11)
    if op in (2, 3):
        return 0x80010000 <= 0x80000000 | (word & 0x3FFFFFF) << 2 < 0x80200000
    if op in (4, 5):
        return True
    if op in (6, 7):
        return rt == 0
    if op == 0x0F:
        return rs == 0 and rt != 0
    if 8 <= op <= 0x0E:
        return rt != 0
    if op in (0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x28, 0x29, 0x2A, 0x2B, 0x2E):
        return rs != 0
    return op in (0x10, 0x12, 0x32, 0x3A)


def calls(image):
    return {0x80000000 | (w & 0x3FFFFFF) << 2 for w in image if w >> 26 == 3}


def returns_in(image):
    """`jr ra` with a possible instruction after it that is no jump. Pictures hold the same number by chance."""
    return [i for i, w in enumerate(image[:-1]) if w == JR_RA and plausible(image[i + 1]) and image[i + 1] >> 26 not in range(1, 8)]


def code_run(body, load, called):
    """[start, end) of the code in one file. A file is: its number, tables and text, code, data."""
    image = words(body)
    returns = returns_in(image)
    # The first function starts where something points to or calls, and reads as code up to its return.
    back = returns[0]
    while back > 1 and plausible(image[back - 1]):
        back -= 1
    named = {(w - load) // 4 for w in image if w % 4 == 0 and load < w < load + len(body)}
    named |= {(t - load) // 4 for t in called | calls(image) if load < t < load + len(body)}
    named |= {i for i in range(back, returns[0]) if image[i] & 0xFFFF8000 == 0x27BD8000}
    first = min((i for i in named if back <= i <= returns[0]), default=back)
    # A last function that never returns: it ends at its last jump.
    last = after = returns[-1] + 2
    if after < len(image) and image[after] & 0xFFFF8000 == 0x27BD8000:
        while after < len(image) and plausible(image[after]):
            if image[after] >> 26 == 2 or image[after] >> 16 == 0x1000:
                last = after + 2
            after += 1
    return first * 4, last * 4


def starts(body, load, first, end):
    """Function starts: whatever this file calls, and what follows a return, unless a branch leads across that place."""
    image = words(body)[:end // 4]
    called = {(t - load) // 4 for t in calls(image[first // 4:]) if load + first <= t < load + end} | {first // 4}
    found = set(called)
    for i in returns_in(words(body)):
        after = i + 2
        while after < len(image) and image[after] == 0:
            after += 1                                         # nops the linker put between two functions
        if first // 4 <= i and after < len(image):
            found.add(after)
    for i in range(first // 4 + 2, len(image)):                # a stack frame after a jump: the function before never returns
        if image[i] & 0xFFFF8000 == 0x27BD8000 and (image[i - 2] >> 26 == 2 or image[i - 2] >> 16 == 0x1000):
            found.add(i)
    # Branches stay inside their function, so a place that one crosses is no start. Neither are the ends of a jump table.
    crossed = set()
    order = sorted(found)
    for i in range(first // 4, len(image)):
        op = image[i] >> 26
        if op in (1, 4, 5, 6, 7):
            low, high = sorted((i, i + 1 + (image[i] & 0xFFFF ^ 0x8000) - 0x8000))
        elif op == 2:
            to = ((image[i] & 0x3FFFFFF) * 4 + 0x80000000 - load) // 4
            if not first // 4 <= to < len(image):
                continue
            low, high = sorted((i, to))
        else:
            continue
        crossed.update(order[bisect.bisect_right(order, low):bisect.bisect_right(order, high)])
    return {load + 4 * i for i in found - (crossed - called)}


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", type=Path, required=True)
    p.add_argument("--region", choices=[r for r in REGIONS if r])
    p.add_argument("--out", type=Path)
    p.add_argument("--seeds", type=Path)
    p.add_argument("--check", type=Path)
    a = p.parse_args()
    serial, program, slots = REGIONS[a.region]
    a.out = a.out or ROOT / "aot" / (f"overlays_{a.region}.json" if a.region else "overlays.json")
    a.seeds = a.seeds or ROOT / "seeds" / (f"{a.region}_funcs.txt" if a.region else "ghidra_funcs.txt")
    disc = Disc(a.disc)

    images = {}
    for name in sorted(disc.files):
        if not name.endswith(".EMI"):
            continue
        data = disc.read(name)
        count, _, magic = struct.unpack_from("<II8s", data)
        assert magic == b"MATH_TBL", name
        at = SECTOR
        for i in range(count):
            size, load, number = struct.unpack_from("<III", data, 16 + 16 * i)
            body = data[at:at + size]
            if load in slots and struct.pack("<I", JR_RA) in body and returns_in(words(body)):
                assert number == words(body)[0], (name, i)     # every code file starts with its own number
                images.setdefault((load, body), {"file": name, "at": at, "number": number})
            at += (size + SECTOR - 1) // SECTOR * SECTOR

    exe = disc.read(program)
    entry, _, boot_load, boot_size = struct.unpack_from("<IIII", exe, 16)
    boot = exe[SECTOR:SECTOR + boot_size]
    called = calls(words(boot))
    for load, body in images:
        called |= calls(words(body))

    merged = {}
    for (load, body), image in images.items():
        first, end = code_run(body, load, called)
        image["run"] = load + first, load + end
        image["starts"] = starts(body, load, first, end)
        # Files that differ only in their tables share their code: one entry, with the function starts of all of them.
        extent = merged.setdefault((load + first, body[first:end]), {"file": image["file"], "at": image["at"] + first, "starts": set()})
        extent["starts"] |= image["starts"]
    extents = [{"file": e["file"], "address": hex(e["at"]), "size": hex(len(code)), "load_addr": hex(load),
                "sha256": hashlib.sha256(code).hexdigest(), "entries": [hex(s) for s in sorted(e["starts"])]}
               for (load, code), e in merged.items()]
    extents.sort(key=lambda e: (e["file"], int(e["address"], 16)))

    # The boot program: data, then code from two words before its entry point to its last return.
    first = entry - 8 - boot_load
    code = boot[first:(returns_in(words(boot))[-1] + 2) * 4]
    end = first + len(code)
    elsewhere = {t for image in images for t in calls(words(image[1])) if entry <= t < boot_load + end}
    functions = starts(boot, boot_load, first, end)
    functions |= {t for t in elsewhere if t % 4 == 0 and any(words(boot)[(t - boot_load) // 4 - k] == JR_RA for k in (2, 3, 4))}
    if a.check:
        images[boot_load, boot] = {"number": -1, "run": (boot_load + first, boot_load + end), "starts": functions}
        check(a.check, images)
        del images[boot_load, boot]
    a.seeds.parent.mkdir(parents=True, exist_ok=True)
    a.seeds.write_text(f"# Function starts of {program}, written by tools/make_code_map.py\n" +
                       "".join(f"0x{f:08X}\n" for f in sorted(functions)), encoding="utf-8", newline="\n")
    print(f"boot program: code {boot_load + first:#x} to {boot_load + end:#x}, {len(functions)} function starts -> {a.seeds}")

    disc.image.seek(0)
    profile = {
        "schema": "psxrecomp AOT methods v1",
        "game_id": serial,
        "disc_hashes": {"sha1": hashlib.file_digest(disc.image, "sha1").hexdigest()},
        "static_output": f"build/generated/{a.region or 'game'}/overlays_static.c",
        "cross_image_call_roots": True,
        "strict_bounds": True,
        "images": [{"method": "fixed_address_extents", "allow_missing": True, "extents": extents}],
        "expected_records": len(extents),
    }
    a.out.parent.mkdir(parents=True, exist_ok=True)
    text = json.dumps(profile, indent=1)
    text = re.sub(r'\[\s+("0x[^\]]*?)\s+\]', lambda m: "[" + re.sub(r"\s+", " ", m[1]) + "]", text)
    a.out.write_text(text + "\n", encoding="utf-8", newline="\n")
    print(f"{len(images)} code files, {len(extents)} different pieces of code, {sum(int(e['size'], 16) for e in extents)} bytes, "
          f"{sum(len(e['entries']) for e in extents)} function starts -> {a.out}")


def check(path, images):
    known = collections.defaultdict(list)
    with path.open(newline="") as f:
        for row in csv.DictReader(f, delimiter="\t"):
            if row["space"].startswith("ov_") or row["space"] == "ram" and row["entry"] >= "80139598" and row["entry"] < "80172be0":
                _, slot, number = row["space"].split("_") if row["space"] != "ram" else ("", "800f8800", "-1")
                if not re.match("caseD|switchD|default|LAB_", row["name"]):      # labels, not functions
                    known[int(slot, 16), int(number)].append(tuple(int(row[c], 16) for c in ("entry", "min", "max")))
    ours = {(load, image["number"]): (image, body) for (load, body), image in images.items()}
    print(f"files: {len(ours)} here, {len(known)} in the list, {len(set(known) - set(ours))} of the list missing here")
    tally, shown = collections.Counter(), collections.Counter()

    def note(kind, text):
        tally[kind] += 1
        if shown[kind] < 12:
            shown[kind] += 1
            print(f"  {kind}: {text}")

    for key, functions in sorted(known.items()):
        if key not in ours:
            continue
        image, _ = ours[key]
        (start, end), name = image["run"], f"{key[0]:08x}_{key[1]:03d}"
        low, high = min(f[1] for f in functions), max(f[2] for f in functions) + 1
        if low < start:
            note("starts too late", f"{name} {start:#x}, list {low:#x}")
        if low > start:
            note("starts earlier than the list", f"{name} {start:#x}, list {low:#x}")
        if high > end:
            note("ends too early", f"{name} {end:#x}, list {high:#x}")
        entries = {f[0] for f in functions if start <= f[0] < end}
        order = sorted(functions)
        tally["starts in both"] += len(entries & image["starts"])
        for e in sorted(entries - image["starts"]):
            note("start only in the list", f"{name} {e:#x}")
        for e in sorted(image["starts"] - entries):
            i = bisect.bisect_right(order, (e, 1 << 40, 0)) - 1
            inside = i >= 0 and order[i][0] < e <= order[i][2]
            note("start only here, inside a listed function" if inside else "start only here, between listed functions", f"{name} {e:#x}")
    print("\n".join(f"{n:6} {kind}" for kind, n in tally.most_common()))


if __name__ == "__main__":
    main()
