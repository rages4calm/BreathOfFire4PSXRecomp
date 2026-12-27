"""Play a new game from power-on to where one can walk, with these settings, and say where it stops if it does.

    python tools/robot/new_game.py --disc "YOUR DISC.cue" --work EMPTY_FOLDER [--exe EXE] [id=value ...]
"""
import argparse
import sys
from pathlib import Path

import bof4
import options

ROOT = Path(__file__).resolve().parents[2]
STEP = 0x8011B7A4                                       # how far a scene is
PATIENCE = 1800                                         # frames without a new step or a new text


class Stands(Exception):
    pass


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", type=Path, required=True)
    p.add_argument("--work", type=Path, required=True)
    p.add_argument("--exe", type=Path, default=ROOT / "build" / "debug" / "BreathOfFire4PSXRecomp.exe")
    p.add_argument("--talk", action="store_true", help="print every step")
    p.add_argument("settings", nargs="*")
    a = p.parse_args()
    options.write(a.work / "data", dict(s.split("=", 1) for s in a.settings))
    with bof4.Game(a.exe, a.disc, a.work) as g:
        g.title()
        g.tap("LEFT", 4, 30)
        g.tap("CROSS", 4, 120)
        step, seen = g.step, {"what": None, "at": g.frame, "busy": False}

        def watch(frames=1, *buttons):
            step(frames, *buttons)
            if seen["busy"]:
                return
            seen["busy"] = True
            now = g.u16(bof4.GAME_MODE), f"{g.u16(bof4.MAP):04x}", g.u8(STEP), g.text()[:50]
            seen["busy"] = False
            if now != seen["what"]:
                seen.update(what=now, at=g.frame)
                if a.talk:
                    print(g.frame, *now, flush=True)
            if g.frame - seen["at"] > PATIENCE:
                raise Stands
        g.step = watch
        try:
            walks = g.play_on(20000)
        except Stands:
            walks, g.step = False, step
        if not walks:
            g.shot("stands")
            g.save("stands")
        print("ok   walks" if walks else "BAD  stands still", "at frame", g.frame, *seen["what"])
    return not walks


if __name__ == "__main__":
    sys.exit(main())
