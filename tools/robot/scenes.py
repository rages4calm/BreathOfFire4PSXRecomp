"""Finds what is wrong only in our picture in the story's scenes: each is drawn by the graphics card and by the exact renderer, and compared.

    python tools/robot/scenes.py --disc "YOUR DISC.cue" --work FOLDER [--part 0/2] [--frames 3000] STATE.pst ...

From each saved state the robot plays on (see explore.py) until the story moves or the frames are used up. While a scene, a fight or a text
runs, it keeps a picture every few frames. The second run gets the same buttons and the same writes from a list, so both show the same moments.
The states explore.py saves at every step of the story are what this is for. How the pictures are compared, and why the swirl at the start of
a fight always differs, is in tools/test/renderers.py, which plays on without going anywhere. Needs numpy and Pillow.

FOLDER/STATE_FRAME_MODE_MAP_BLOCKS.png shows up to three of the worst moments, the graphics card's picture left, the exact one right.
"""
import argparse
import os
import shutil
import sys
import time
from pathlib import Path

import numpy as np
from PIL import Image

import bof4
import explore

sys.path.insert(0, str(explore.ROOT / "tools" / "test"))
from renderers import blocks, OTHER  # noqa: E402

LOOKS = "read_ram", "frame", "present_shot", "present_shot_seq"          # commands that change nothing
PAGE = 4096


class Done(Exception):
    pass


class Game(bof4.Game):
    """Keeps a list of all that was done to the game, and asks for memory a page at a time: thousands of small questions took half the time."""

    def __init__(self, renderer, *args):
        self.tape, self.pages = None, {}
        popen = bof4.subprocess.Popen
        bof4.subprocess.Popen = lambda argv, **k: popen([*argv, "--renderer", renderer], **k)
        try:
            super().__init__(*args)
        finally:
            bof4.subprocess.Popen = popen

    def cmd(self, command, **fields):
        if command not in LOOKS:
            self.pages.clear()
            if self.tape is not None:
                self.tape.append((command, fields))
        return super().cmd(command, **fields)

    def read(self, address, size):
        first, last = address // PAGE, (address + size - 1) // PAGE
        if last > first + 1 or address & 0x1FFFFFFF >= 0x200000:
            return super().read(address, size)
        for page in range(first, last + 1):
            if page not in self.pages:
                self.pages[page] = super().read(page * PAGE, PAGE)
        return b"".join(self.pages[page] for page in range(first, last + 1))[address % PAGE:][:size]

    def save(self, *_, **__):
        """The robot saves at every step of the story; here nobody needs it."""

    def picture(self, path):
        was = self.cmd("present_shot_seq")["seq"]
        self.cmd("present_shot", path=path.as_posix())
        self.step(2)
        for _ in range(400):
            if self.cmd("present_shot_seq")["seq"] != was:
                return
            time.sleep(.001)


def film(a, state, renderer, tape=None):
    """What was seen, {frame: (picture, mode, map)}, and the list of all that was done. With a list it does that again and nothing else."""
    own = a.work / f"{os.getpid()}-{renderer}"
    shutil.rmtree(own, ignore_errors=True)
    (own / "states").mkdir(parents=True)
    shutil.copy(state, own / "states" / "go.pst")
    seen = {}
    with Game(renderer, a.exe, a.disc, own, "go") as g:
        first = g.frame
        if tape is not None:
            for command, fields in tape:
                if command == "seen":
                    path = own / f"{g.frame - first:06}.png"
                    g.picture(path)
                    seen[g.frame - first] = path, *fields
                else:
                    reply = g.cmd(command, **fields)
                    g.frame = reply["frame"] if command == "step" else g.frame
            return seen, tape
        g.cheat, begin, step, last = True, g.story(), g.step, g.frame

        def watch(frames=1, *buttons):
            nonlocal last
            while frames > 0:
                step(min(frames, a.every), *buttons)
                frames -= a.every
                if g.frame - first >= a.frames:
                    raise Done
                if g.frame - last < a.every:
                    continue
                last, s = g.frame, g.state()
                if not s["free"] and s["mode"] != "menu":
                    tape, g.tape = g.tape, None              # taking the picture steps the game, too: one entry for both
                    tape.append(("seen", (s["mode"], s["map"])))
                    path = own / f"{g.frame - first:06}.png"
                    g.step = step
                    g.picture(path)
                    g.step, g.tape = watch, tape
                    seen[g.frame - first] = path, s["mode"], s["map"]
                elif s["free"] and g.frame - first > 300 and g.story() != begin:
                    raise Done
        g.step, g.tape = watch, []
        try:
            explore.Explorer(g, log=lambda *_, **__: None).play(3)
        except (Done, bof4.Stuck):
            pass
        done, g.tape, g.step = g.tape, None, step
    return seen, done


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--disc", type=Path, required=True)
    ap.add_argument("--work", type=Path, required=True)
    ap.add_argument("--exe", type=Path, default=explore.ROOT / "build" / "debug" / ("BreathOfFire4PSXRecomp" + (".exe" if os.name == "nt" else "")))
    ap.add_argument("--frames", type=int, default=3000, help="how long to play from each state at most")
    ap.add_argument("--every", type=int, default=24, help="look every so many frames")
    ap.add_argument("--part", default="0/1", help="0/2 and 1/2 share the work between two of these")
    ap.add_argument("states", nargs="+", type=Path)
    a = ap.parse_args()
    a.work = a.work.resolve()
    a.work.mkdir(parents=True, exist_ok=True)
    part, parts = map(int, a.part.split("/"))
    bad, states = 0, a.states[part::parts]
    for state in states:
        ours, tape = film(a, state, "opengl")
        if not ours:
            print(f"{state.stem}: no scene", flush=True)
            continue
        exact, _ = film(a, state, "software", tape)
        if ours.keys() != exact.keys():
            print(f"{state.stem}: FAILED, the two runs went different ways", flush=True)
            bad += 1
            continue
        hits = []
        for frame, (path, mode, place) in ours.items():
            both = [np.asarray(Image.open(p).convert("RGB")) for p in (path, exact[frame][0])]
            other = int((np.abs(blocks(both[0]) - blocks(both[1])).max(2) > OTHER).sum())
            if other > 2:
                hits.append((other, frame, f"{mode}_{place:x}", both))
        shown = []
        for other, frame, where, both in sorted(hits, key=lambda h: -h[0]):
            if len(shown) < 3 and all(abs(frame - f) > 200 for f in shown):
                shown.append(frame)
                Image.fromarray(np.concatenate(both, 1)).save(a.work / f"{state.stem}_{frame:05}_{where}_{other}.png")
        bad += bool(hits)
        print(f"{state.stem}: {f'{len(hits)} of {len(ours)} pictures differ, up to {max(h[0] for h in hits)} blocks' if hits else f'ok, {len(ours)} pictures'}", flush=True)
    print(f"{bad} of {len(states)} to look at")
    sys.exit(bad > 0)


if __name__ == "__main__":
    main()
