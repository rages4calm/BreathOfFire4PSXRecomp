"""What can be reached at a point of the story without moving the story on: which maps, chests and hiding places.

    python tools/robot/reach.py GAME.exe "YOUR DISC.cue" WORK STATE [--minutes 30] [--without 9 7] [--inside]

The robot walks through every door it can get to and along every road of the world map, from a saved moment on, and looks which chests
and hiding places it could stand next to. A door that moves the story on is noted and not taken. --without takes key items (their
numbers) out of the bag first: what is left is where somebody can go who still lacks them. Lifts are taken too: those of the castle, and
those the explorer found (WORK/lifts.json). One line per place goes to
WORK/reach-STATE.jsonl; Archipelago's logic is made from it (tools/apworld/gen_stages.py).
"""
import argparse
import json
import os
import sys
import time
from collections import deque
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from bof4 import CHEST, HEADER, MAP, SECTION, WORLD, Game, Stuck  # noqa: E402
from explore import Explorer  # noqa: E402

CIRCLES = {(0x1028, 0): (9, 12)}         # where standing still is enough: the circle at the gate of the last castle, which asks and takes them out
KEYS = 0x8011B598                        # 24 key items of the bag in use, and 24 of the other side's


class Walker(Game):
    """The robot with a watch: a small game that never ends must not keep it."""
    until = None

    def cmd(self, command, **fields):
        if self.until and time.time() > self.until:
            raise Stuck("too long")
        return super().cmd(command, **fields)


def spots(g):
    """[(number, cells)] of the places to search in this section: pointer +0x14 of the map's header, a list for each section."""
    lists, out = g.u32(g.u32(HEADER) + 0x14), []
    at = g.u32(lists + 4 * g.u8(SECTION)) if lists >> 24 == 0x80 else 0
    while at >> 24 == 0x80 and len(out) < 64:
        x, z, way, length, _kind, _which, number, many = g.read(at, 8)
        if x == 0xFF:
            break
        if many < 0x20:
            out.append((number, {(x, z + n) if way & 0x80 else (x + n, z) for n in range(max(1, length))}))
        at += 8
    return out


def places(g):
    """The chests ("c12") and hiding places ("h3") of this section that the party can get to."""
    came, out = {c[:2] for c in g._search()[0]}, []
    for p in g.people():
        if p["kind"] == "person" and p["type"] == CHEST:
            x, z, number = round(p["x"]), round(p["z"]), g.u8(g.PEOPLE + 200 * p["slot"] + 8)
            if number != 255 and came & {(x, z + 1), (x, z - 1), (x + 1, z), (x - 1, z)}:
                out.append(f"c{number}")
    looks = {tuple(cell[:2]) for cell, _side, _way in g.sights()}
    return out + [f"h{number}" for number, cells in spots(g) if cells & looks]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for name in "exe", "disc", "work", "state":
        ap.add_argument(name)
    ap.add_argument("--minutes", type=float, default=30)
    ap.add_argument("--without", type=int, nargs="*", default=[])
    ap.add_argument("--inside", action="store_true", help="stay off the world map")
    a = ap.parse_args()
    os.environ["PSX_X_STATE_ALLOW_PROFILE_MISMATCH"] = "1"
    end, seen, found, tried, been = time.time() + 60 * a.minutes, {}, {}, set(), set()
    out = open(os.path.join(a.work, f"reach-{a.state}.jsonl"), "w", encoding="utf-8")
    keep = Path(a.work) / "states"

    def note(**what):
        print(json.dumps(what), file=out, flush=True)

    with Walker(a.exe, a.disc, a.work, a.state) as g:
        g.peace = True
        g.play_on(3000)
        for i in range(48):
            if g.u8(KEYS + i) in a.without:
                g.write(KEYS + i, b"\0")
        story, count, queue = g.story(), 0, deque()
        robot = Explorer(g, "reach", log=lambda *_, **__: None)
        robot.recall(Path(a.work) / "lifts.json")
        robot.keep = None

        def lift(what, answer):
            """One of the lifts here, and the answer to give when it asks where to."""
            g.answer = answer
            g.talks.clear()
            robot.act(what)

        def circle(cell):
            g.wish = "Yes"
            g.go(cell)
            g.step(40)

        def arrive(came):
            """Look round here; remember it when it is new ground."""
            nonlocal count
            here = g.u16(MAP), g.u8(SECTION)
            if here[0] == WORLD:
                node = g.place()
                if node in been:
                    return
                been.add(node)
                name = f"reach-{a.state}-{count}"
                note(world=g.places()[node]["name"], node=node, came=came)
            else:
                cells = set(g._search()[0])
                old = seen.setdefault(here, set())
                if cells <= old:
                    return
                old |= cells
                name, got = f"reach-{a.state}-{count}", places(g)
                for p in got:
                    found.setdefault(p, here)
                note(map=f"{here[0]:04x}.{here[1]}", came=came, cells=len(cells), places=got)
            count += 1
            g.save(name)
            queue.append(name)

        def take(what, how, again=False):
            """Try one way out of here. The story must be where it was."""
            g.until = time.time() + 45
            try:
                for _ in range(6):
                    got = how()
                    if got is not None or not again or (g.u16(MAP), g.u8(SECTION)) != here or not g.play_on(3000):
                        break                    # else a fight or a word on the way: go on from where they are
                if got is False or got is None and g.u16(MAP) == here[0] and here[0] != WORLD and not g.play_on(3000):
                    return note(at=what, no="no way")
                if not (g.u16(MAP) == WORLD and g.state()["mode"] == "field") and not g.play_on(4000):
                    return note(at=what, no="no control")
                if g.story() != story:
                    new = {i: sorted(set(b) ^ set(story.get(i, []))) for i, b in g.story().items() if b != story.get(i)}
                    return note(at=what, no="story", bits=new)
            except (Stuck, OSError) as error:
                if g.process.poll() is not None:
                    raise
                return note(at=what, no=str(error)[:80])
            finally:
                g.until = None
            arrive(what)

        arrive(None)
        while queue and time.time() < end and g.process.poll() is None:
            name = queue.popleft()
            g.load(name)
            here = g.u16(MAP), g.u8(SECTION)
            if here[0] == WORLD:
                node, ways = g.place(), g.places()
                todo = [(f"road {ways[node]['name']} {arrow}", lambda arrow=arrow, n=n: g.road(arrow, n)) for arrow, n in ways[node]["to"].items() if n in ways and n not in been]
                todo.append((f"into {ways[node]['name']}", g.enter))
            else:
                todo = []
                for e in g.exits():
                    if a.inside and e["to"] in (WORLD, 0, 1):
                        continue
                    if not g.doors(e["cells"], e["floor"]) or (key := (here, e["to"], e["section"], e["arrive"])) in tried:
                        continue
                    if any((round(e["arrive"][0] - .5), round(e["arrive"][1] - .5), n) in seen.get((e["to"], e["section"]), ()) for n in (0, 1)):
                        continue
                    tried.add(key)
                    todo.append((f"{here[0]:04x}.{here[1]} to {e['to']:04x}.{e['section']}", lambda e=e: g.leave(door=e)))
                if here in CIRCLES and CIRCLES[here] not in tried:
                    tried.add(CIRCLES[here])
                    todo.append((f"{here[0]:04x}.{here[1]} circle", lambda: circle(CIRCLES[here])))
                for _, key, what in robot.all_options():
                    if (what[0] == "ride" or key in robot.lifts) and key not in tried:
                        tried.add(key)
                        todo += [(f"{here[0]:04x}.{here[1]} lift {key[1:]} {n}", lambda what=what, n=n: lift(what, n)) for n in range(1 if what[0] == "ride" else 3)]
            for n, (what, how) in enumerate(todo):
                if n:
                    g.load(name)
                take(what, how, " to " in what)
            (keep / f"{name}.pst").unlink(missing_ok=True)
        note(done=not queue, left=len(queue), maps=len({m for m, _ in seen}), sections=len(seen), places=sorted(found))
        for name in queue:
            (keep / f"{name}.pst").unlink(missing_ok=True)
        print(a.state, len(seen), "sections", len(been), "places of the world map", len(found), "places", "all" if not queue else f"{len(queue)} left")


if __name__ == "__main__":
    sys.exit(main())
