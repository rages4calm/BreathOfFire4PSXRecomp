"""Checks the options that make the game easier or quicker: random battles, experience and money, the pace of battles and of
text. No window on the screen.

    python tools/robot/comfort.py --disc "YOUR DISC.cue" --work FOLDER [--fight STATE] [--walk STATE] [--talk STATE]

FOLDER/states holds the saved states: one in a battle the party can win, one on a map with random battles and room to walk,
one beside people who talk. Each setting starts the game once and is compared with the same moment as shipped. What has no
state is left out; --only checks one of them, as in --only pace.
"""
import argparse
import struct
from pathlib import Path

import bof4
import options

ZENNY, RECORD, EXP = 0x8011AD80, 0x98, 0x0C
TIMES = {"none": 0, "1x": 1, "2x": 2, "4x": 4, "8x": 8, "16x": 16}
OFTEN = {"none": 0, "quarter": 0.25, "half": 0.5, "1x": 1, "2x": 2, "4x": 4}
TICKS, PHASE, CLOCK = 0x80116B20, 0x8011DED4, 0x8011AD90     # steps of the game so far; 1: commands, 3: the round; hours, then minutes, seconds, steps


def purse(g):
    return [g.u32(bof4.SAVED + i * RECORD + EXP) for i in range(7)], g.u32(ZENNY)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", type=Path, required=True)
    p.add_argument("--work", type=Path, required=True)
    p.add_argument("--exe", type=Path, default=options.ROOT / "build" / "debug" / "BreathOfFire4PSXRecomp.exe")
    p.add_argument("--fight")
    p.add_argument("--walk")
    p.add_argument("--talk")
    p.add_argument("--only", choices=("prize", "often", "pace", "text"))
    a = p.parse_args()
    bad = []

    def check(what, right, seen):
        print(("ok   " if right else "BAD  ") + what, seen, flush=True)
        bad.extend([] if right else [what])

    def game(state, **chosen):
        options.write(a.work / "data", {f"comfort.{k}": v for k, v in chosen.items()})
        g = bof4.Game(a.exe, a.disc, a.work, load=state)
        g.cheat = True
        return g

    def won(**chosen):
        with game(a.fight, **chosen) as g:
            exp, zenny = purse(g)
            g.fight()
            g.step(60)
            after, much = purse(g)
            return [n - was for n, was in zip(after, exp)], much - zenny

    if a.fight and a.only in (None, "prize"):
        exp, zenny = won()
        check("a battle as shipped", any(exp) and zenny > 0, (exp, zenny))
        for e, z in ("none", "16x"), ("2x", "none"), ("8x", "4x"), ("4x", "2x"), ("16x", "8x"):
            got = won(exp=e, zenny=z)
            # the game rounds each member's share
            right = got[1] == zenny * TIMES[z] and all(abs(n - was * TIMES[e]) <= TIMES[e] for n, was in zip(got[0], exp))
            check(f"experience {e}, zenny {z}", right, got)

    def steps(**chosen):
        """How many of 200 steps are used up on the same walk, and whether a battle begins at the last one."""
        with game(a.walk, **chosen) as g:
            g.write(bof4.STEPS_LEFT, bytes([200]))
            for i in range(16):
                g.step(20, "UP" if i % 4 < 2 else "DOWN")
            used = 200 - g.u8(bof4.STEPS_LEFT)
            g.write(bof4.STEPS_LEFT, b"\1")
            for i in range(60):
                g.step(20, "UP" if i % 4 < 2 else "DOWN")
                if g.state()["mode"] == "battle":
                    return used, True
            return used, False

    if a.walk and a.only in (None, "often"):
        n, began = steps()
        check("random battles as shipped", began and 8 <= n < 50, (n, began))
        for often, by in OFTEN.items():
            if by != 1:
                got = steps(encounters=often)
                check(f"random battles {often}", abs(got[0] - n * by) < 2 and got[1] == bool(by), (*got, f"expected {n * by:g}"))

    def pace(speed):
        """In 120 blanks of the screen, so 2 seconds: steps while the party is given commands, steps in the round, and
        how far the play time went on in the round."""
        def clock():
            minutes, seconds, steps = g.read(CLOCK + 4, 3)
            return minutes * 1800 + seconds * 30 + steps

        with game(a.fight, battle_speed=speed) as g:
            for _ in range(200):
                if g.u8(PHASE) == 1:
                    break
                g.step(5)
            g.step(30)
            was = g.u32(TICKS)
            g.step(120)
            calm = g.u32(TICKS) - was
            for _ in range(200):
                if g.u8(PHASE) == 3:
                    break
                g.tap("CROSS", 3, 7)
            g.step(20)
            was, time = g.u32(TICKS), clock()
            g.step(120)
            return calm, g.u32(TICKS) - was, clock() - time, g.u8(PHASE) == 3

    if a.fight and a.only in (None, "pace"):
        for i, speed in enumerate(("1x", "2x", "3x", "4x")):
            calm, busy, time, still = got = pace(speed)
            check(f"battle speed {speed}", still and abs(calm - 60) < 2 and abs(busy - 60 * (i + 1)) < 4 and abs(time - 60) < 3, got)

    def reading(speed):
        """How many steps the first page of what somebody says takes, and the page."""
        with game(a.talk, text_speed=speed) as g:
            def tap(button, held, after):
                g.step(held, button)
                for _ in range(after):
                    if not g.state()["free"]:
                        break
                    g.step(1)
            g.tap = tap
            for who in (p["slot"] for p in g.people() if p["talks"] and p["type"] == 0):
                if g.talk(who) and g.state()["mode"] != "loading":
                    for frames in range(1, 1200):
                        g.step(1)
                        box = g.u32(bof4.BOX)
                        if box >> 16 == 0x8011 and g.u8(box) in (2, 3):
                            return frames / 2, g.text()
            return 0, ""

    if a.talk and a.only in (None, "text"):
        took, page = reading("original")
        check("text speed as shipped", len(page) > 30 and took > 20, (took, page))
        for speed, most in ("fast", took / 2), ("instant", took / 4):
            got = reading(speed)
            check(f"text speed {speed}", got[1] == page and 0 < got[0] <= most, got)
    print("all right" if not bad else f"{len(bad)} wrong")
    return bool(bad)


if __name__ == "__main__":
    raise SystemExit(main())
