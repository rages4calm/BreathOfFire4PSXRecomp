"""Finds what is wrong only in our picture: the same play, drawn by the graphics card and by the exact renderer, compared.

    python tools/test/renderers.py --disc "YOUR DISC.cue" --work FOLDER [--exe GAME.exe] [--pictures 160] STATE.pst ...

Both runs begin at the same saved state and get the same buttons. The two renderers spread grain differently and round differently, so
not dots are compared but the average colour of blocks of 16 by 16. The upper strip is left out: the exact renderer shows a message there.
FOLDER/NAME.png shows the worst moment, the graphics card's picture left, the exact one right. The swirl at the start of a fight always
differs: it blurs its own picture again and again. Needs numpy and Pillow.
"""
import argparse
import os
import shutil
import sys
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import train  # noqa: E402

BLOCK, STRIP, OTHER = 16, 5, 30                      # dots; blocks left out at the top; how much of 255 counts as another colour


def picture(path):
    data = path.read_bytes()
    wide, high = map(int, data.split(b"\n", 3)[1].split())
    return np.frombuffer(data, np.uint8, offset=len(data) - wide * high * 3).reshape(high, wide, 3)


def blocks(p):
    high, wide = p.shape[0] // BLOCK, p.shape[1] // BLOCK
    return p[:high * BLOCK, :wide * BLOCK].astype(float).reshape(high, BLOCK, wide, BLOCK, 3).mean((1, 3))[STRIP:]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--disc", type=Path, required=True)
    ap.add_argument("--work", type=Path, required=True)
    ap.add_argument("--exe", type=Path, default=ROOT / "build" / "debug" / ("BreathOfFire4PSXRecomp" + (".exe" if os.name == "nt" else "")))
    ap.add_argument("--pictures", type=int, default=160, help="how long to play from each state")
    ap.add_argument("--every", type=int, default=5, help="compare every so many pictures")
    ap.add_argument("states", nargs="+", type=Path)
    a = ap.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    bad = 0
    for state in a.states:
        seen = []
        for renderer in "opengl", "software":
            own = a.work.resolve() / f"{os.getpid()}-{renderer}"
            shutil.rmtree(own, ignore_errors=True)
            own.mkdir()
            train.play(a.exe.resolve(), a.disc.resolve(), own, state.resolve(), {}, a.pictures, 7,
                       ("--renderer", renderer, "--capture-out", str(own / "seen"), "--capture-from", "6", "--capture-to", str(a.pictures - 1),
                        "--capture-every", str(a.every), "--capture-format", "ppm"))
            seen.append(sorted((own / "seen").rglob("*.ppm")))
        if not seen[0] or len(seen[0]) != len(seen[1]):
            print(f"{state.stem}: FAILED, {len(seen[0])} and {len(seen[1])} pictures", flush=True)
            bad += 1
            continue
        worst, many = (0, None), 0
        for ours, exact in zip(*map(lambda side: map(picture, side), seen)):
            other = int((np.abs(blocks(ours) - blocks(exact)).max(2) > OTHER).sum())
            many += other > 1
            if other > worst[0]:
                worst = other, np.concatenate([ours, exact], 1)
        if many:
            Image.fromarray(worst[1]).save(a.work / f"{state.stem}.png")
            bad += 1
        print(f"{state.stem}: {f'{many} of {len(seen[0])} pictures differ, up to {worst[0]} blocks' if many else 'ok'}", flush=True)
    print(f"{bad} of {len(a.states)} to look at")
    sys.exit(bad > 0)


if __name__ == "__main__":
    main()
