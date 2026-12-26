"""Which of the game's functions run while something happens? Plays short scenes from saved states and counts calls.

    python tools/robot/functions.py --disc "YOUR DISC.cue" --work FOLDER --out calls.json [SCENE ...]

FOLDER is one the robot has played in: its states/ must hold the states named in SCENES. The result is
{scene: {address: [times called, places it was called from]}}. A function that runs in "talk" but not in "still" has to do with talking.
"""
import argparse
import json
from pathlib import Path

import barrels
import bof4

ROOT = Path(__file__).resolve().parents[2]


def walk(g):
    g.run(4, 3)
    g.run(0, 3)


def turn(g):
    g.tap(g.button(5), 4, 90)
    g.tap(g.button(6), 4, 90)


def page(number):
    """Open the menu, go down to one of its pages, look into it and come back out."""
    def act(g):
        g.tap(g.button(3), 4, 240)
        for _ in range(number):
            g.tap("DOWN", 4, 16)
        g.tap("CROSS", 4, 90)
        for button in ("CROSS", "DOWN", "UP", "TRIANGLE", "TRIANGLE", "TRIANGLE"):
            g.tap(button, 4, 40)
        g.play_on(900)
    return act


def someone(x, z):
    """Talk to whoever stands nearest to this cell, and see it through."""
    def act(g):
        who = min((p for p in g.people() if p["talks"]), key=lambda p: abs(p["x"] - x) + abs(p["z"] - z))
        g.talk(who["slot"])
        g.play_on(6000)
    return act


def until_battle(g):
    """Walk into the scene in front of the tomb and read on until the fight begins."""
    g.go((20, 15))
    while g.state()["mode"] != "battle":
        g.tap("CROSS", 3, 9)


# scene: the saved state it starts from, what to do there, and what to do first without counting
SCENES = {
    "still": ("cliffs", lambda g: g.step(240)),
    "walk": ("camp", walk),                                    # no random battles there
    "turn": ("cliffs", turn),
    "menu": ("cliffs", lambda g: (g.tap(g.button(3), 4, 240), g.play_on(900))),
    "items": ("cliffs", page(0)),
    "abilities": ("cliffs", page(1)),
    "equip": ("cliffs", page(2)),
    "status": ("cliffs", page(3)),
    "order": ("cliffs", page(4)),
    "settings": ("cliffs", page(5)),
    "masters": ("campmenu", lambda g: ([g.tap("DOWN", 4, 16) for _ in range(3)], g.tap("CROSS", 4, 240), g.tap("CROSS", 4, 60), g.play_on(900))),
    "skills": ("campmenu", lambda g: ([g.tap("DOWN", 4, 16) for _ in range(2)], g.tap("CROSS", 4, 240), g.tap("CROSS", 4, 60), g.play_on(900))),
    "talk": ("p1free", lambda g: (g.talk(0), g.play_on(3000))),
    "door": ("camp", lambda g: (g.leave(0x21E), g.play_on(1500))),
    "tent": ("tent", lambda g: (g.go((4, 2)), g.face(0), g.tap("CROSS", 4, 120))),
    "rest": ("campmenu", lambda g: (g.tap("CROSS", 4, 60), g.tap("CROSS", 4, 60), g.play_on(3000))),
    "save": ("tent", lambda g: g.save_game(2)),
    "world": ("crater", lambda g: g.step(120, "DOWN")),
    "battle": ("battle0", lambda g: g.fight()),
    "special": ("battle0", lambda g: (g.tap("DOWN", 4, 30), g.tap("CROSS", 4, 60), g.tap("CROSS", 4, 60), g.tap("CROSS", 4, 60), g.fight())),
    "shop": ("sarai", someone(34, 34)),
    "inn": ("inn", lambda g: (g.talk(0), g.play_on(6000))),
    "contest": ("inn", someone(8, 4), lambda g: (g.leave(0x1000), g.play_on(3000), g.leave(0x201, 2), g.play_on(3000))),
    "broker": ("broker", lambda g: g.play_on(9000)),
    "meeting": ("road", lambda g: (g.road("RIGHT", 1, True), g.play_on(3000))),
    "handle": ("valley", lambda g: (g.use((27, 36), 2), g.play_on(3000))),
    "dig": ("dig", lambda g: (g.go((42, 15)), g.tap("CROSS", 4, 120))),
    "jump": ("outside", lambda g: g.go((48, 16))),
    "foulu": ("outside", lambda g: g.fight(), until_battle),
    "leader": ("valve5", lambda g: g.tap("L2", 4, 60)),        # someone else walks in front
    "group": ("boxB", lambda g: (g.tap("SELECT", 4, 90), g.play_on(900))),
    "wheel": ("wheel", lambda g: g.play_on(3000)),
    "drop": ("ledge", lambda g: g.go((21, 9))),
    "barrel": ("k2cray", lambda g: any(barrels.clear(g, e["cells"]) for e in g.exits() if not g.doors(e["cells"]))),
    "dizzy": ("wood_stuck", lambda g: g.play_on(300)),
    "stump": ("tracks", lambda g: (g.talk(2), g.play_on(3000))),
    "trail": ("follow", lambda g: g.step(240)),
    "tag": ("chase", lambda g: g.step(240)),
    "thief": ("thief", lambda g: g.play_on(20000)),
    "store": ("store", lambda g: g.play_on(20000)),
    "crane": ("crane3", lambda g: g.play_on(20000)),
    "title": (None, lambda g: g.title()),
    "load": (None, lambda g: g.load_game(1)),
}


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", type=Path, required=True)
    p.add_argument("--work", type=Path, required=True)
    p.add_argument("--exe", type=Path, default=ROOT / "build" / "debug" / "BreathOfFire4PSXRecomp.exe")
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("scenes", nargs="*", metavar="SCENE", help=" ".join(SCENES))
    a = p.parse_args()
    calls = {}
    for name in a.scenes or SCENES:
        state, act, *first = SCENES[name]
        with bof4.Game(a.exe, a.disc, a.work, load=state) as g:
            for prepare in first:
                prepare(g)
            g.cmd("call_hist_arm", lo="0x00010000", hi="0x00200000")
            start = g.frame
            act(g)
            g.step(1)
            seen = {}
            for lo in range(0x10000, 0x200000, 0x8000):       # in slices: one answer holds at most 4096 functions
                got = g.cmd("call_hist_dump", count=4096, lo=f"0x{lo:08x}", hi=f"0x{lo + 0x8000:08x}")
                for e in got["entries"]:
                    seen[e["func"][2:].lower()] = [e["entered"] + e["called"], [site[2:].lower() for site, _ in e["sites"]]]
            calls[name] = seen
            print(f"{name}: {len(seen)} functions in {g.frame - start} frames; ended in {g.state()['mode']}", flush=True)
            g.shot("functions_" + name)
    a.out.write_text(json.dumps(calls, indent=0), encoding="utf-8")


if __name__ == "__main__":
    main()
