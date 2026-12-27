"""Plays the same moments twice, once in the old 4:3 picture and once in a wide one, and compares the middle.

    python tools/robot/wide.py --disc "YOUR DISC.cue" --work FOLDER [--shape 48:9] [--set picture.light=true ...] [STATE ...]
    python tools/robot/wide.py --disc "YOUR DISC.cue" --work FOLDER --skills FIGHT [NUMBER ...]

The game does exactly the same both times, so the middle has to be the same too, picture by picture. Whatever is missing or wrong only in
the wide picture shows, even when it stands still, which the eyes (eyes.py) cannot see: every tree gone, a spell that ends in
coloured squares, a game that stops. FOLDER/states holds the saved states; without names all are visited, walking a little in each.
With --skills, FIGHT is a state in which the first fighter has just been asked for a command and knows a skill: every skill is cast from there.

FOLDER/wide/results.txt gets a line for each: how much of the middle was different at worst (0 to 100), and in which picture.
FOLDER/wide/NAME.png shows that moment, old and wide. Whatever stands at the edge of the screen, such as names and numbers, moves outwards, so
a few in a hundred are normal in a fight. Needs numpy and opencv-python.
"""
import argparse
import os
import shutil
import struct
import time
from pathlib import Path

import cv2
import numpy as np

import bof4
import options

WIDTH = {"4:3": 640, "16:9": 854, "21:9": 1120, "32:9": 1708, "48:9": 2560}
WALK = [("", 20)] + [(way, 10) for way in ("RIGHT", "DOWN", "LEFT", "UP") for _ in range(4)]
SAME = 40                                            # so much brighter or darker, nobody would call it the same


def look(g, to):
    before = g.cmd("present_shot_seq")["seq"]
    g.cmd("present_shot", path=to.as_posix())
    g.step(2)
    for _ in range(500):
        if g.cmd("present_shot_seq")["seq"] != before and (seen := cv2.imread(str(to))) is not None:
            high, wide = seen.shape[:2]
            old = high * 4 // 3
            return cv2.resize(seen[:, (wide - old) // 2:(wide + old) // 2], (320, 240), interpolation=cv2.INTER_AREA)
        time.sleep(0.01)
    raise bof4.Stuck("no picture came")


def walk(g, to):
    g.step(20)
    for way, frames in WALK:
        g.step(frames, *([way] if way else []))
        yield look(g, to)


def cast(g, to, number):
    g.step(40)
    for who in range(3):
        g.write(bof4.FIGHTERS + who * 0x1A4 + 0xB4, struct.pack("<H", 999))
        g.write(bof4.FIGHTERS + who * 0x1A4 + 0xB0, struct.pack("<I", 301))
    for button in ("DOWN", "CROSS", "CROSS", "CROSS"):
        g.tap(button, 4, 30)
    g.write(bof4.FIGHTERS + 0x13A, struct.pack("<B", number))
    g.tap("CROSS", 4, 30)
    g.tap("CROSS", 4, 8)
    for n in range(180):
        g.step(9)
        yield look(g, to)
        if g.u16(bof4.GAME_MODE) != 5 or (n > 12 and g.u8(bof4.BATTLE) == 1):
            return


def play(args, shape, jobs, out):
    """Everything in one shape; a place that is there is not visited again."""
    work = args.work / ("wide-" + shape.replace(":", ""))
    for d in ("states", "data", "cards"):
        (work / d).mkdir(parents=True, exist_ok=True)
    out.mkdir(parents=True, exist_ok=True)
    rows = {"video.internal_resolution": "1x", "picture.compass": "hidden", **dict(s.split("=", 1) for s in args.set)}
    options.write(work / "data", {**rows, "picture.shape": shape, "video.window_width": str(WIDTH[shape])})
    jobs = [j for j in jobs if not (out / f"{j[0]}.npz").exists()]
    while jobs:
        shutil.copy2(jobs[0][1], work / "states/go.pst")
        try:
            with bof4.Game(args.exe, args.disc, work, "go") as g:
                while jobs:
                    name, state, number = jobs.pop(0)
                    shutil.copy2(state, work / "states/go.pst")
                    g.load("go")
                    g.peace = True
                    seen = []
                    try:
                        for picture in walk(g, work / "now.png") if number is None else cast(g, work / "now.png", number):
                            seen.append(picture)
                    finally:
                        np.savez_compressed(out / f"{name}.npz", seen=np.array(seen))
        except Exception as e:  # noqa: BLE001
            print(shape, name, "stopped:", repr(e)[:160], flush=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--disc", type=Path, required=True)
    ap.add_argument("--work", type=Path, required=True)
    ap.add_argument("--exe", type=Path, default=options.ROOT / "build" / "debug" / "BreathOfFire4PSXRecomp.exe")
    ap.add_argument("--shape", default="16:9", choices=[s for s in WIDTH if s != "4:3"])
    ap.add_argument("--set", action="append", default=[], metavar="ID=VALUE")
    ap.add_argument("--skills", metavar="FIGHT")
    ap.add_argument("names", nargs="*")
    args = ap.parse_args()
    os.environ.setdefault("BOF4_NO_BOXES", "1")
    states = args.work / "states"
    if args.skills:
        jobs = [(f"skill{n}", states / f"{args.skills}.pst", n) for n in map(int, args.names or range(1, 256))]
    else:
        jobs = [(n, states / f"{n}.pst", None) for n in args.names or sorted(p.stem for p in states.glob("*.pst"))]
    top = args.work / "wide"
    folders = {s: top / (s.replace(":", "") + ("" if s == "4:3" else "".join(sorted(args.set)).translate(str.maketrans("", "", ":=/.")))) for s in ("4:3", args.shape)}
    for shape, folder in folders.items():
        play(args, shape, jobs, folder)
    lines = []
    for name, *_ in jobs:
        files = [f / f"{name}.npz" for f in folders.values()]
        if not all(f.exists() for f in files):
            lines.append((101, name, "no pictures"))
            continue
        old, wide = (np.load(f)["seen"] for f in files)
        n = min(len(old), len(wide))
        if not n or len(old) != len(wide):
            lines.append((100, name, f"{len(old)} pictures, wide {len(wide)}"))
            continue
        apart = (np.abs(old.astype(int) - wide).max(3) > SAME).mean((1, 2)) * 100
        worst = int(apart.argmax())
        lines.append((round(float(apart[worst]), 1), name, f"picture {worst} of {n}"))
        cv2.imwrite(str(top / f"{name}.png"), np.hstack([old[worst], wide[worst]]))
    lines.sort(reverse=True)
    (top / "results.txt").write_text("".join(f"{a}\t{b}\t{c}\n" for a, b, c in lines), encoding="utf-8")
    print(*lines[:25], sep="\n")


if __name__ == "__main__":
    main()
