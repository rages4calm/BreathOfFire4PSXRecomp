"""Writes tools/apworld/bof4/data.py: every place with the item the original has there, so that Archipelago needs no disc.

    python tools/apworld/gen_data.py DISC.cue|DISC.chd             write it
    python tools/apworld/gen_data.py DISC.cue --check              only say whether it is up to date

The places come from src/bof4_places.inc, the list the game itself is built with. When each can be reached first, and
whether it stays open until the end, comes from stages.json: tools/robot/reach.py walked every map it could get to at each
gate of the story. Of the disc only the names of things are taken."""
from __future__ import annotations

import json
import re
import struct
import sys
from collections import Counter
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tools/robot")]
from atlas import part  # noqa: E402
from make_code_map import Disc  # noqa: E402

OUT = HERE / "bof4/data.py"
BASE, MONEY, UNIT, KEYS, ONE_MORE = 0x0B4F0000, 0x400, 20, 0x600, 0x1000
CHEST, HIDDEN, KEY = 1, 2, 4
NAMES = 0x80021800                      # items, weapons, armor, accessories
KEY_PLACES = {1: ("Wind Flute", "Wyndia", 1), 2: ("Bond", "Shyde", 2), 3: ("Bead", "Tomb", 3), 4: ("Bead", "Tomb", 3),
              5: ("Blue Charm", "Castle", 5), 6: ("Yellow Charm", "Castle", 6), 7: ("Red Charm", "Castle", 7)}
SHORT = {"Tomb and the woods there": "Tomb", "Chek and its dreams": "Chek", "Pung'tap and the tower": "Pung'tap", "Kyria and its cave": "Kyria",
         "Woods": "Woods near Kyria"}


def main() -> None:
    game = part(Disc(Path(sys.argv[1])).read("BIN/SYSTEM/INIT.EMI"), NAMES)

    def name(kind: int, which: int, many: int = 1) -> str:
        if kind == 255:
            return f"{which + 256 * many} Zenny"
        table = struct.unpack_from("<I", game, 4 * kind)[0]
        at = table + struct.unpack_from("<H", game, table + 2 * which)[0]
        return game[at:game.index(b"\0", at)].decode("ascii").strip() + (f" x{many}" if many > 1 else "")

    source = (ROOT / "src/bof4_places.inc").read_text(encoding="utf-8")
    places = re.findall(r"\{([01]), (\d+), \{(\d+), (\d+), (\d+)\}, 0x([0-9A-F]+)\}", source.split("kFoes")[0])
    maps = {int(m, 16): text for m, text in re.findall(r'\{0x([0-9A-F]+), "([^"]+)"\}', source.split("kMapNames")[1])}
    stages = json.loads((HERE / "stages.json").read_text(encoding="utf-8"))
    rows, names = [], {}
    for hidden, number, kind, which, many, map_ in places:
        kind, which, many = int(kind), int(which), int(many)
        id_ = MONEY + (which + 256 * many) // UNIT if kind == 255 else (many - 1) * ONE_MORE + (kind << 8) + which
        names[id_] = name(kind, which, many)
        town = maps[int(map_, 16)]
        rows.append([HIDDEN if hidden == "1" else CHEST, int(number), f"{SHORT.get(town, town)} - {'Hidden' if hidden == '1' else 'Chest'}: {names[id_]}", id_])
    for key, (what, where, item) in KEY_PLACES.items():
        names[KEYS + item] = what
        rows.append([KEY, key, f"{where} - Story: {what}", KEYS + item])
    again, seen = Counter(r[2] for r in rows), Counter()
    for r in rows:
        if again[r[2]] > 1:
            seen[r[2]] += 1
            r[2] += f" {seen[r[2]]}"
    if len({r[2] for r in rows}) != len(rows) or len(set(names.values())) != len(names):
        raise SystemExit(f"two places or two items share a name: {[n for n, c in Counter(names.values()).items() if c > 1]}")
    body = ['"""Made by tools/apworld/gen_data.py. Do not edit."""', "", "# item number: name", "ITEMS: dict[int, str] = {"]
    body += [f"    0x{i:04X}: {json.dumps(names[i])}," for i in sorted(names)]
    body += ["}", "", "# id, name, the story's stretch it can be reached from, can be missed, the item the original has there",
             "LOCATIONS: list[tuple[int, str, int, bool, int]] = ["]
    for kind, number, text, item in sorted(rows):
        stage, missable = (number - 1, False) if kind == KEY else stages[" ch"[kind] + str(number)]
        body.append(f"    (0x{BASE + (kind << 12) + number:08X}, {json.dumps(text)}, {stage}, {bool(missable)}, 0x{item:04X}),")
    text = "\n".join(body + ["]", ""])
    if "--check" in sys.argv:
        if OUT.read_text(encoding="utf-8") != text:
            raise SystemExit("data.py is out of date: run gen_data.py")
        print("data.py is up to date")
        return
    OUT.write_text(text, encoding="utf-8", newline="\n")
    print(f"{OUT}: {len(rows)} places, {sum(', True, ' in line for line in body)} of them only for things nobody needs")


if __name__ == "__main__":
    main()
