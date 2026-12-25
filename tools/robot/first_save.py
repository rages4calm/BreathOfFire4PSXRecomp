"""Play from power-on to the first save, close the game, start it again, load, and compare.

    python tools/robot/first_save.py --disc "YOUR DISC.cue" --work EMPTY_FOLDER
"""
import argparse
import struct
import sys
import time
from pathlib import Path

import bof4

ROOT = Path(__file__).resolve().parents[2]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", type=Path, required=True)
    p.add_argument("--work", type=Path, required=True)
    p.add_argument("--exe", type=Path, default=ROOT / "build" / "debug" / "BreathOfFire4PSXRecomp.exe")
    a = p.parse_args()
    if (a.work / "cards" / "card1.mcd").exists():
        sys.exit("This folder already has a memory card. Give an empty folder.")
    start = time.time()

    def say(what, g):
        s = g.state()
        print(f"{time.time() - start:5.0f} s  frame {g.frame:6}  map {s['map']:04x} at {s['at']}  {what}", flush=True)

    def must(done, what, g):
        g.shot(what.replace(" ", "_"))
        say(what if done else "FAILED: " + what, g)
        if not done:
            g.save("failed")
            sys.exit(1)

    with bof4.Game(a.exe, a.disc, a.work) as g:
        must(g.new_game(), "Nina can walk, beside the crashed ship", g)
        must(g.leave(bof4.WORLD) and g.play_on(), "on the world map", g)
        g.travel("Cliff")                    # the story stops her on the way, at the crater
        must(g.play_on(20000) and g.u16(bof4.MAP) == bof4.WORLD, "Ryu found, back on the world map", g)
        must(g.camp(), "in the tent", g)
        must(g.save_game(1), "saved", g)
        place, saved = g.state(), g.read(bof4.SAVED, bof4.SAVED_SIZE)
        print("uncompiled code: {:.3%}".format(g.uncompiled()[1]))
    with bof4.Game(a.exe, a.disc, a.work) as g:
        must(g.load_game(1), "loaded after a restart", g)
        again, loaded = g.state(), g.read(bof4.SAVED, bof4.SAVED_SIZE)
    same = all(place[k] == again[k] for k in ("map", "section", "x", "z", "layer", "leader"))
    differ = [bof4.SAVED + i for i in range(bof4.SAVED_SIZE) if saved[i] != loaded[i]]
    print("same place:", same, "| bytes that differ:", len(differ), "of", bof4.SAVED_SIZE, *(f"{d:08x}" for d in differ[:24]))
    party = [struct.unpack_from("<b", saved, 0x8011B6B4 - bof4.SAVED + i)[0] for i in range(6)]
    print("party:", party)
    sys.exit(0 if same else 1)


if __name__ == "__main__":
    main()
