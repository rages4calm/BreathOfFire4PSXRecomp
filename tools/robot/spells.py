"""Casts every great spell in a wide picture and looks for things at the sides that come and go.

    python tools/robot/spells.py --disc "YOUR DISC.cue" --work FOLDER [--shape 32:9] [--part 0/2] [SPELL ...]

FOLDER/states/battle0.pst is a saved state in a fight, at the first person's turn. The game knows nothing of the sides: this port makes
a sky, a light or a cloud wider for them, and must do so in every picture or in none. So it counts how often something changes there at
one go while the pictures before and after are calm and the middle, which the game itself drew, hardly changes. A new scene does that
once; a piece that is wide in one picture and not in the next does it again and again.

FOLDER/spells/NUMBER.png shows the pictures around the first of them. Needs numpy and opencv-python.
"""
import argparse
import struct
import sys
import time
from pathlib import Path

import cv2
import numpy as np

import bof4
import options

SPELLS = 61, 62, 63, 64, 65, 66, 67, 68, 70, 71, 72, 74, 75, 206, 240, 245
HIGH, OFTEN = 120, 3                                 # the pictures are kept this high; what comes and goes more often than this is no new scene


def film(a, own, number):
    across, up = map(int, a.shape.split(":"))
    options.write(own / "data", {"picture.shape": a.shape, "video.window_width": str(round(240 * across / up)), "picture.compass": "hidden"})
    (own / "states").mkdir(parents=True, exist_ok=True)
    (own / "states" / "go.pst").write_bytes((a.work / "states" / "battle0.pst").read_bytes())
    out, reel = [], own / "reel.png"
    with bof4.Game(a.exe, a.disc, own, "go") as g:
        g.step(30)
        f = bof4.FIGHTERS
        for who in range(3):
            g.write(f + who * 0x1A4 + 0xB4, struct.pack("<H", 999))
            g.write(f + who * 0x1A4 + 0xB0, struct.pack("<I", 301))
        for key in ("DOWN", "CROSS", "CROSS", "CROSS"):
            g.tap(key, 4, 30)
        g.write(f + 0x13A, struct.pack("<B", number))
        g.tap("CROSS", 4, 30)
        g.tap("CROSS", 4, 8)
        for _ in range(a.steps // 2):
            was = g.cmd("present_shot_seq")["seq"]
            g.cmd("present_shot", path=reel.as_posix())
            g.step(2)
            for _ in range(200):
                if g.cmd("present_shot_seq")["seq"] != was:
                    break
                time.sleep(.001)
            m = cv2.imread(str(reel), cv2.IMREAD_GRAYSCALE)
            out.append(out[-1] if m is None else cv2.resize(m, (round(m.shape[1] * HIGH / m.shape[0]), HIGH), interpolation=cv2.INTER_AREA))
    return np.stack(out).astype(np.int16)


def jumps(film):
    """The pictures behind which something at the sides comes by itself, and those behind which it goes."""
    high, wide = film.shape[1:]
    side = (wide - high * 4 // 3) // 2
    part = max(side // 4, min(side, 20))                 # wide enough that one enemy who moves is not half of it
    step = np.diff(film, axis=0).astype(np.float32)
    middle = np.abs(step[:, :, side:wide - side]).mean((1, 2))
    comes, goes = set(), set()
    for left in [*range(0, side - part + 1, part), *range(wide - side, wide - part + 1, part)]:
        s = step[:, :, left:left + part]
        c, way = np.abs(s).mean((1, 2)), s.mean((1, 2))
        for i in range(2, len(c) - 2):                   # two each way: some scenes move only in every second picture
            if c[i] > 1.5 and c[i] > 2.5 * max(c[i - 2], c[i - 1], c[i + 1], c[i + 2], middle[i]):
                (comes if way[i] > 0 else goes).add(i)
    return sorted(comes), sorted(goes)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--disc", type=Path, required=True)
    ap.add_argument("--work", type=Path, required=True)
    ap.add_argument("--exe", type=Path, default=options.ROOT / "build" / "debug" / "BreathOfFire4PSXRecomp.exe")
    ap.add_argument("--shape", default="32:9")
    ap.add_argument("--steps", type=int, default=1500, help="how long to look at each")
    ap.add_argument("--part", default="0/1", help="0/2 and 1/2 share the work between two of these")
    ap.add_argument("--keep", action="store_true", help="also keep the films, small and grey, as NUMBER.npz")
    ap.add_argument("spells", nargs="*", type=int)
    a = ap.parse_args()
    part, parts = map(int, a.part.split("/"))
    out = a.work.resolve() / "spells"
    out.mkdir(parents=True, exist_ok=True)
    bad = 0
    for number in (a.spells or SPELLS)[part::parts]:
        seen = film(a, out / f"game{part}", number)
        if a.keep:
            np.savez_compressed(out / f"{number}.npz", new=seen.astype(np.uint8))
        comes, goes = jumps(seen)
        times = min(len(comes), len(goes))               # what only comes is a scene that fades in
        wrong = times > OFTEN
        bad += wrong
        if wrong:
            cv2.imwrite(str(out / f"{number}.png"), np.vstack(seen[max(0, comes[1] - 1):comes[1] + 7]).astype(np.uint8))
        print("LOOK" if wrong else "ok  ", number, times, comes[:12], goes[:12], flush=True)
    return bad


if __name__ == "__main__":
    sys.exit(main())
