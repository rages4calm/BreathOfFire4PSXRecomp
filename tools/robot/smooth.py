"""Checks smooth motion: is the picture drawn in between really half way between the two the game drew? No window on the screen.

    python tools/robot/smooth.py --disc "YOUR DISC.cue" --work FOLDER [--shape 32:9] STATE:BUTTON:FRAMES ...

FOLDER/states holds the saved states. In each, the button is held for that many frames and the last picture is looked at. When
the view only slides, every pixel of the picture in between must be found in one of the two others moved by half as much, or
unmoved (the leader and the panels). What is found nowhere is odd: a tear, or a piece that went somewhere else. While the view
turns or zooms, look at the pictures instead: FOLDER/smooth/STATE_0, _50 and _100. Needs numpy.
"""
import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image

import bof4
import options

SHARP = {"video.smooth_motion": "60", "video.internal_resolution": "4x", "video.geometry_correction": "true", "screen.gaps": "true"}


def moved(a, dx, dy):
    return np.roll(a, (dy, dx), (0, 1))


def apart(p, q):
    """How different each pixel of p is from the most similar one of q within two pixels."""
    return np.min([np.abs(p - moved(q, x, y)).max(2) for y in range(-2, 3) for x in range(-2, 3)], axis=0)


def slide(a, b):
    """How far b is a, moved: first roughly, then exactly."""
    inside, x, y = np.s_[40:-40:3, 40:-40:3], 0, 0
    for step, reach in (4, 8), (1, 4):
        _, x, y = min((float(np.abs(moved(a, i, k)[inside] - b[inside]).mean()), i, k)
                      for i in range(x - step * reach, x + step * reach + 1, step) for k in range(y - step * reach, y + step * reach + 1, step))
    return x, y


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--disc", type=Path, required=True)
    ap.add_argument("--work", type=Path, required=True)
    ap.add_argument("--exe", type=Path, default=options.ROOT / "build" / "debug" / "BreathOfFire4PSXRecomp.exe")
    ap.add_argument("--shape", default="4:3")
    ap.add_argument("scenes", nargs="+")
    a = ap.parse_args()
    out, bad = a.work.resolve() / "smooth", 0
    out.mkdir(exist_ok=True)
    options.write(a.work / "data", {**SHARP, "picture.shape": a.shape})
    with bof4.Game(a.exe, a.disc, a.work) as g:
        g.step(5)
        for scene in a.scenes:
            state, button, frames = (scene.split(":") + ["", ""])[:3]
            g.load(state)
            g.cmd("turbo", enabled=0)                # in a hurry it draws nothing in between
            g.step(30)
            before = g.cmd("draw_list")
            g.step(int(frames or 17), *[button] * bool(button))
            after, three = g.cmd("draw_list"), []
            for percent in 0, 50, 100:
                path = out / f"{state}_{percent}.png"
                g.cmd("draw_list", png=path.as_posix(), percent=percent)
                three.append(np.asarray(Image.open(path).convert("RGB")).astype(np.int16))
            first, half, last = three
            dx, dy = slide(first, last)
            seen = [moved(first, dx // 2, dy // 2), moved(last, dx // 2 - dx, dy // 2 - dy), first, last]
            odd = (np.min([apart(half, i) for i in seen], axis=0) > 48)[16:-16, 16:-16].mean() * 100
            shown, of = after["shown"] - before["shown"], after["frames"] - before["frames"]
            ok = shown >= of - 1 and odd < 0.05       # at the far sides uneven ground also tilts a little
            bad += not ok
            print(f"{'ok  ' if ok else 'BAD '} {scene}: {shown} of {of} pictures got one in between; the view slid by "
                  f"{dx / 4}, {dy / 4}; odd: {odd:.3f} %", after["last"], flush=True)
    return bad


if __name__ == "__main__":
    sys.exit(main())
