"""The seven story items of Archipelago in the running game: the robot plays the story up to the point where the game hands one over,
finds the way shut without it, walks away, and goes on once it came.

    python tools/test/ap/story_test.py GAME.exe DISC.cue WORK 1:STATE 2:STATE ... [--early] [--minutes 15] [--port 38290]

1 Wind Flute, 2 Bond, 3 and 4 the Beads, 5 Blue Charm, 6 Yellow Charm, 7 Red Charm; the state is one from a little before that point, made
by the robot (tools/robot). With --early the item is sent first. goal:STATE plays the end of the story, from the last scenes: only the
credits may count as the goal."""
from __future__ import annotations

import sys
import time

import ap_test as T
from ap_test import BLOCK, KEY, Game, Room, check

import atlas
from bof4 import MAP
from explore import Explorer

ITEM = {1: 7, 2: 43, 3: 42, 4: 42, 5: 21, 6: 22, 7: 23}
NAME = {1: "Wind Flute", 2: "Bond", 3: "first Bead", 4: "second Bead", 5: "Blue Charm", 6: "Yellow Charm", 7: "Red Charm"}
SENT = {1: 1, 2: 2, 3: 3, 4: 3, 5: 5, 6: 6, 7: 7}
WAY = {1: 0x1017, 2: 0x222}                          # where the way is that it opens
INSIDE = {3: (61, 0x426), 4: (61, 0x426), 5: (53, 0x4AE), 6: (53, 0x4AF), 7: (53, 0x49D)}     # the place on the world map too
SAYS = {1: "Only the Wind Flute opens the Tower of Wind", 2: "Nobody sells a sandflier without the Bond"}
STORY, TOMB, CREDITS = 0x8011B7D0, 0x8011B878, 0x48F
PASSED = {                                           # and how it is known that it opened
    1: lambda g: g.u16(MAP) == 0x45B, 2: lambda g: g.u32(STORY + 4 * 14) >> 2 & 1,
    3: lambda g: g.u8(TOMB + 157 // 8) >> 157 % 8 & 1, 4: lambda g: g.u8(TOMB + 158 // 8) >> 158 % 8 & 1,
    5: lambda g: g.u16(MAP) == 0x4AE, 6: lambda g: g.u16(MAP) == 0x4AF, 7: lambda g: g.u16(MAP) in (0x49D, 0x498)}


def node(g: Game, to: int) -> int | None:
    """The place on the world map that leads to a map: where one comes out of it again."""
    x, z = next(((x, z) for (number, _), rows in atlas.doors(T.A.disc).items() if number == to for there, _, x, z, _ in rows if there == atlas.WORLD), (None, None))
    if x is None:
        return None
    return min(g.places().items(), key=lambda p: abs(p[1]["x"] - x) + abs(p[1]["z"] - z))[0]


def play(g: Game, minutes: float, done, plan=()) -> bool:
    """The robot goes on by itself until done()."""
    robot = Explorer(g, "ap", log=lambda text, **_: g.told_to.append(text))
    robot.ways, robot.plan = {a: list(to) for a, to in WAYS.items()}, list(plan)
    robot.recall(T.Path(T.A.work) / "lifts.json")
    robot.keep = None
    options, end = robot.options, time.time() + 60 * minutes

    class Done(Exception):
        pass

    def watched():
        g.been.append(g.u16(MAP))
        if done():
            raise Done
        return options()
    robot.options = watched
    try:
        robot.play(minutes)
    except Done:
        return True
    except T.Stuck as error:
        print("    stuck:", str(error)[:100], g.told_to[-3:])
    except OSError:
        if time.time() < end:
            raise
    return done()


def one(n: int, state: str, early: bool) -> None:
    print(f"{NAME[n]}, from {state}{', sent early' if early else ''}", flush=True)
    room = Room("--place", f"{KEY | n}=3")              # a MultiVitamin lies there; the test itself sends the item
    with Game(state) as g:
        g.cheat, g.been, g.told_to = True, [], []
        g.told("connected as Ryu")
        had = g.keys().count(ITEM[n])
        if early:
            room.order(f"send {0x600 + SENT[n]}")
            check("it comes", g.soon(lambda: g.keys().count(ITEM[n]) == had + 1), g.keys())
        reached = lambda: g.u16(BLOCK + 8) >> (n - 1) & 1  # noqa: E731
        check("the story comes to its point", play(g, T.A.minutes, reached), (hex(g.u16(MAP)), g.told_to[-3:]))
        g.save(f"gate{n}{'e' * early}")
        check("the place is told", g.soon(lambda: room.has(f"Ryu check {KEY | n} "), 30))
        if early:
            check("the game itself gives no second one", g.keys().count(ITEM[n]) == had + 1, g.keys())
        else:
            check("the game itself gives nothing", g.keys().count(ITEM[n]) == had, g.keys())
        plan = [(node(g, WAY[n]), WAY[n])] if n in WAY else [INSIDE[n]]
        if not early:
            here = lambda: SAYS[n] in g.written() if n in SAYS else False  # noqa: E731
            play(g, 9 if n in SAYS else 3, lambda: here() or PASSED[n](g), plan)
            if n in SAYS:
                check("the way is shut, and the player is told what for", here() and not PASSED[n](g), (g.told_to[-3:], [hex(m) for m in g.been[-4:]]))
            play(g, 1, lambda: PASSED[n](g))
            check("it stays shut", not PASSED[n](g), g.told_to[-3:])
            check("and the player can walk about", g.play_on(3000), g.state())
            g.save(f"shut{n}")
            room.order(f"send {0x600 + SENT[n]}")
            check("it comes", g.soon(lambda: g.keys().count(ITEM[n]) == had + 1), (g.keys(), g.state(), g.read(BLOCK, 14).hex(), [line for line in g.written().splitlines() if line.startswith("[ap]")][-6:]))
        check("the way is open", play(g, T.A.minutes, lambda: PASSED[n](g), plan), (g.told_to[-3:], [hex(m) for m in g.been[-4:]]))
        check("nothing went wrong meanwhile", "dispatch miss" not in g.written().lower())
        print("   ", g.told_to[-1][:150] if g.told_to else "", flush=True)
    room.stop()


def goal(state: str) -> None:
    print(f"The goal, from {state}", flush=True)
    room = Room()
    with Game(state) as g:
        g.cheat, before = True, None
        g.told("connected as Ryu")
        g.write(BLOCK, b"A4")                                # only scenes from here on: the notes that walking about would have begun
        g.step(120)
        for _ in range(400):
            if g.u16(MAP) == CREDITS:
                break
            before = room.has("status 30")
            g.tap("CROSS", 4, 60)
        check("the story comes to the credits, and there was no goal before them", g.u16(MAP) == CREDITS and before is False, (hex(g.u16(MAP)), before))
        check("the goal is told", g.soon(lambda: room.has("status 30")) and g.told("Your goal is complete"))
        check("and kept in the save", g.u16(BLOCK + 12) == 1, g.read(BLOCK, 14).hex())
    room.stop()


def main() -> None:
    global WAYS
    a = T.arguments(__doc__, ("items", dict(nargs="+")), ("--early", dict(action="store_true")), ("--minutes", dict(type=float, default=15)))
    WAYS = atlas.atlas(a.disc, T.Path(a.work) / "atlas.json")
    for item in a.items:
        n, _, state = item.partition(":")
        try:
            goal(state) if n == "goal" else one(int(n), state, a.early)
        except Exception as error:  # noqa: BLE001
            check(f"item {n} runs to its end", False, repr(error))
        for p in T.STARTED:
            p.kill()
    T.finish()


if __name__ == "__main__":
    sys.exit(main())
