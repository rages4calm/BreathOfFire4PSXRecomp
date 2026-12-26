"""Reads what the randomizer deals out from your own disc and writes src/bof4_places.inc.

    python tools/rando/tables.py "YOUR DISC.cue"

Only numbers: which thing lies in which chest and hiding place, what each kind of enemy leaves behind, what the shops sell and
who learns which spell at which level.
"""
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tools/robot")]
from atlas import KINDS, OVERLAY, part  # noqa: E402
from chests import chests, header  # noqa: E402
from make_code_map import Disc  # noqa: E402

FOES, FOE, FOE_SIZE = 0x801F5800, 0xA0, 0x108       # a battle's own part: eight groups of 20 bytes, then up to eight kinds of enemy
SHOPS, SHOP_COUNT = 0x801AF9A8, 41                  # in SHOP.EMI: how many, 0, then (which, kind) up to fifteen times
LEVELS = 0x8019BBF8                                 # in GAME.EMI: 100 rows of 8 bytes for each character, +6 and +7 what is learned
JOINS = {1: 5, 2: 7, 3: 13, 4: 20, 5: 3}            # the level somebody joins at; what lies before it is there from the start
HERE = {0x204: "Sarai", 0x205: "Kyria and its cave", 0x207: "Chamba", 0x20A: "Pabpab", 0x20D: "Mt. Glom", 0x211: "Wyndia", 0x212: "Wyndia",
        0x219: "Shikk", 0x21B: "Wyndia", 0x22C: "The ship", 0x237: "Njomo's house", 0x410: "Kyoin", 0x445: "Synesta", 0x446: "Synesta",
        0x460: "West Gate", 0x463: "Wharf", 0x48B: "Kyoin", 0x499: "Castle", 0x49A: "Castle", 0x4A8: "Castle"}


def maps(disc):
    return {KINDS[m[1]] + int(m[2]): name for name in disc.files if (m := re.search(r"/AREA([MSDE])(\d+)\.EMI$", name))}


def hiding_places(disc):
    """[(map, address of the record, number, kind, which, how many)]. The map's list of places to search is pointer +0x14 of its header:
    a list for each section, of 8 bytes for each place: x, z, direction, length, kind and which (or an amount of money), number, and how
    many; the upper half of the last byte says what it is: 0 a thing, 1 money, anything else a text or a script."""
    out, seen = [], set()
    for number, name in sorted(maps(disc).items()):
        data = part(disc.read(name), OVERLAY)
        row = header(data) if data else None
        if not row or not row[5]:
            continue
        end = min(a for a in [OVERLAY + len(data), *row] if a > row[5])
        for i in range(min(32, (end - row[5]) // 4)):
            at = struct.unpack_from("<I", data, row[5] - OVERLAY + 4 * i)[0] - OVERLAY
            if at + OVERLAY and not 0 <= at < len(data):
                break
            while 0 <= at <= len(data) - 8 and data[at] != 0xFF:
                kind, which, n, many = data[at + 4:at + 8]
                if many < 0x20 and n not in seen:
                    seen.add(n)
                    out.append((number, OVERLAY + at, n, *((255, kind, which) if many & 0x10 else (kind, which, many))))
                at += 8
    return out


def foes(disc):
    """[(number, health, kind, which, kind, which)]: the same number is used for a boss and for a common enemy, never with the same health."""
    out = {}
    for name in sorted(disc.files):
        data = part(disc.read(name), FOES) if name.startswith("BIN/BWORLD/") else b""
        for at in range(FOE, len(data) - FOE_SIZE + 1, FOE_SIZE):
            q = data[at:at + FOE_SIZE]
            if any(q[8:]) and any(q[0x38:0x40]):
                key = struct.unpack_from("<H", q, 8)[0], struct.unpack_from("<I", q, 0x28)[0]
                things = q[0x39], q[0x38], q[0x3D], q[0x3C]
                assert out.setdefault(key, things) == things, key
    return [(*k, *v) for k, v in sorted(out.items())]


def group_marks(disc):
    """A checksum (FNV-1a) of the eight groups of every map with fights: so the game knows groups that have been mixed already."""
    marks = set()
    for name in sorted(disc.files):
        data = part(disc.read(name), FOES) if name.startswith("BIN/BWORLD/") else None
        if data:
            h = 0xCBF29CE484222325
            for c in data[:FOE]:
                h = (h ^ c) * 0x100000001B3 % 2 ** 64
            marks.add(h % 2 ** 32)
    return sorted(marks)


def lines(rows, n):
    return "\n".join("    " + " ".join(rows[i:i + n]) for i in range(0, len(rows), n))


def main(path):
    disc = Disc(Path(path))
    guide = (ROOT / "src/bof4_guide.cpp").read_text(encoding="utf-8")
    listed = re.findall(r'\{"([^"]+)", \{([\d, ]+)\}\}', re.search(r"kPlaces = \{(.*?)\n\};", guide, re.S)[1])
    name_of = {int(n): name for name, numbers in listed for n in numbers.split(",")}
    once = {}                                       # the same chest is in the lists of a map before and after something happens there
    for number, _, n, _, _, kind, which, many in chests(path):
        assert once.setdefault(n, (n, number, kind, which, many))[2:] == (kind, which, many), n
    there = sorted(once.values())
    here = sorted((n, number, kind, which, many) for number, _, n, kind, which, many in hiding_places(disc))
    names = {number: name_of[n] for n, number, *_ in there}
    names.update({number: names.get(number) or HERE[number] for _, number, *_ in here})
    shop = part(disc.read("BIN/SYSTEM/SHOP.EMI"), 0x801AA000)[SHOPS - 0x801AA000:]
    data = disc.read("BIN/SYSTEM/GAME.EMI")
    count, at, levels = struct.unpack_from("<I", data)[0], 2048, None
    for i in range(count):
        size, load = struct.unpack_from("<2I", data, 16 + 16 * i)
        if load <= LEVELS < load + size:
            levels = data[at + LEVELS - load:]
        at += (size + 2047) // 2048 * 2048
    spells = [(who, level, slot - 6, levels[800 * who + 8 * level + slot]) for who, joins in JOINS.items() for slot in (6, 7) for level in range(joins, 99)
              if levels[800 * who + 8 * level + slot]]
    known = [(who, levels[800 * who + 8 * level + 6]) for who, joins in JOINS.items() for level in range(joins) if levels[800 * who + 8 * level + 6]]
    text = f"""/* Where things lie in the original game, as numbers: the randomizer's raw material, written by tools/rando/tables.py. The number of a
 * place is the bit the save keeps for it. Kinds: 0 item, 1 weapon, 2 armor, 3 accessory, 255 money ({{255, low, high}}). */
const Bof4Place kPlaces[] = {{   /* hidden?, number, {{kind, which, how many}}, map */
{lines([f"{{{h}, {n}, {{{kind}, {which}, {many}}}, 0x{number:X}}}," for h, rows in ((0, there), (1, here)) for n, number, kind, which, many in rows], 5)}
}};
const Bof4Map kMapNames[] = {{
{lines([f'{{0x{number:X}, "{name}"}},' for number, name in sorted(names.items())], 5)}
}};
const Bof4Foe kFoes[] = {{       /* number, health, the two things it can leave behind */
{lines([f"{{0x{n:X}, {health}, {{{{{a}, {b}, 1}}, {{{c}, {d}, 1}}}}}}," for n, health, a, b, c, d in foes(disc)], 5)}
}};
const uint32_t kGroupMarks[] = {{
{lines([f"0x{m:08X}," for m in group_marks(disc)], 14)}
}};
const uint8_t kShopGoods[kRandoShops][kRandoShopSize] = {{
{chr(10).join("    {" + ", ".join(map(str, shop[32 * s:32 * s + 2 + 2 * shop[32 * s]])) + "}," for s in range(SHOP_COUNT))}
}};
const Bof4Learned kLearned[] = {{  /* who, level, 1: only once the story has woken Ershin, spell */
{lines([f"{{{who}, {level}, {slot}, {spell}}}," for who, level, slot, spell in spells], 9)}
}};
const uint8_t kKnown[][2] = {{     /* who, spell: before joining */
{lines([f"{{{who}, {spell}}}," for who, spell in known], 14)}
}};
"""
    (ROOT / "src/bof4_places.inc").write_text(text, encoding="utf-8", newline="\n")
    print(len(there), "chests,", len(here), "hiding places,", len(foes(disc)), "kinds of enemy,", len(spells), "spells")


if __name__ == "__main__":
    main(sys.argv[1])
