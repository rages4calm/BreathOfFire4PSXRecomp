"""Visit the maps of the disc one after another and take a picture of each, to see that a picture option works everywhere.

    python tools/robot/tour.py --disc "YOUR DISC.cue" --work FOLDER --start STATE [--shape 32:9] [--only 1006 422] [--every 5]

STATE is a saved state, FOLDER/states/STATE.pst, in which the party can walk. The pictures go to FOLDER/tour, with a list of what
was seen in FOLDER/tour/list.txt. People and doors depend on the story, which a visit like this doesn't change.
"""
import argparse
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import atlas
import bof4

PACKETS, BUDGET, RUNS = 0x1F800064, 0x1F800076, 0x1F800090       # of the map, in this picture


def look(g, path):
    """The picture as the player sees it, sides and all."""
    try:
        g.cmd("screenshot_wide_hires", path=path.as_posix())
    except bof4.Stuck:
        g.cmd("screenshot_hires", path=path.as_posix())


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    for name in "disc", "work", "start":
        ap.add_argument("--" + name, required=True)
    ap.add_argument("--exe", default="build/debug/BreathOfFire4PSXRecomp.exe")
    ap.add_argument("--shape", default="32:9")
    ap.add_argument("--only", nargs="*", type=lambda t: int(t, 16), default=[])
    ap.add_argument("--every", type=int, default=1, help="only every so many sections")
    a = ap.parse_args()
    work = Path(a.work)
    (work / "data").mkdir(parents=True, exist_ok=True)
    (work / "data" / "bof4.ini").write_text(f"[picture]\nshape = {a.shape}\n")
    out = work / "tour"
    out.mkdir(exist_ok=True)
    places = {}
    for to in atlas.doors(a.disc).values():
        for number, section, *cell in to:
            if number != atlas.WORLD and (not a.only or number in a.only):
                places.setdefault((number, section), cell)
    todo = sorted(places)[::a.every]
    print(len(todo), "of", len(places), "places")
    g = None
    with open(out / "list.txt", "a", encoding="utf-8") as log:
        for number, section in todo:
            name, said = f"{number:04x}_{section}", ""
            try:
                if g is None:
                    g = bof4.Game(a.exe, a.disc, a.work)
                    g.step(5)
                g.load(a.start)
                g.step(4)
                g.warp(number, section, *places[number, section])
                end = time.time() + 40
                while time.time() < end and ((s := g.state())["map"] != number or s["mode"] == "loading"):
                    g.step(10)
                g.step(60)
                s = g.state()
                look(g, out / f"{name}.png")
                counts = [max(g.u16(at) for _ in range(3) if g.step(1) or True) for at in (PACKETS, BUDGET, RUNS)]
                said = f"{s['mode']} {s['map']:04x}.{s['section']} packets {counts[0]} of {counts[1]}, runs {counts[2]}"
            except (bof4.Stuck, OSError) as e:
                said = f"STUCK {e}"
                try:
                    g and g.close()
                except (bof4.Stuck, OSError):
                    pass
                g = None
            print(name, said)
            print(name, said, file=log, flush=True)
    if g:
        g.close()


if __name__ == "__main__":
    main()
