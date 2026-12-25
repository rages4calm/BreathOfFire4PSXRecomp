"""Start the game hidden and silent, take a picture every so often, and say how much code ran uncompiled.

    python tools/robot/boot.py --disc "YOUR DISC.cue" --work SOME_FOLDER [--press 2700:START ...]
"""
import argparse
from pathlib import Path

import bof4

ROOT = Path(__file__).resolve().parents[2]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", type=Path, required=True)
    p.add_argument("--work", type=Path, required=True)
    p.add_argument("--exe", type=Path, default=ROOT / "build" / "debug" / "BreathOfFire4PSXRecomp.exe")
    p.add_argument("--frames", type=int, default=2700)
    p.add_argument("--every", type=int, default=300)
    p.add_argument("--press", nargs="*", default=["1800:START"], help="frame:BUTTON; the default skips the movie, to the title")
    a = p.parse_args()
    presses = sorted((int(f), b) for f, b in (x.split(":") for x in a.press))
    with bof4.Game(a.exe, a.disc, a.work) as g:
        shots = list(range(a.every, a.frames + 1, a.every))
        while shots or presses:
            if presses and (not shots or presses[0][0] <= shots[0]):
                at, button = presses.pop(0)
                g.step(max(0, at - g.frame))
                g.tap(button)
            else:
                g.step(max(0, shots.pop(0) - g.frame))
                screen = "on " if g.shot(f"{g.frame:06}") else "off"
                print(f"{g.frame:6} screen {screen} mode {g.u16(bof4.GAME_MODE)} "
                      f"map {g.u16(bof4.MAP_ID):04x}", flush=True)
        g.save("end")
        count, share, places = g.uncompiled()
        print(f"uncompiled: {count} instructions, {share:.3%}; most at", *(f"{pc} ({n})" for pc, n in places))


if __name__ == "__main__":
    main()
