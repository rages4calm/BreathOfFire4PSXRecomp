"""Play on without being told how: talk to everyone, take every way out, and notice when the story moves.

    python tools/robot/explore.py --disc "YOUR DISC.cue" --work FOLDER --start STATE [--minutes 5]

A step of the story shows as a changed story bit, so nothing here needs to know the plot. Each step is saved as a
state (story_1, story_2, ...) in the work folder, and a later run can start from any of them.
"""
import argparse
import random
import sys
import time
from pathlib import Path

import bof4
from bof4 import CHEST, WAYS, WORLD, Stuck

ROOT = Path(__file__).resolve().parents[2]


class Explorer:
    def __init__(self, game, name="story", log=print):
        self.g, self.name, self.log = game, name, log
        self.asking = set()                  # what asked a question: worth another answer
        self.tried, self.ever, self.visits, self.steps, self.random = {}, set(), {}, 0, random.Random(1)
        self.last, self.start = game.story(), time.time()

    def say(self, text):
        s = self.g.state()
        self.log(f"[{time.time() - self.start:4.0f} s] {s['map']:04x}.{s['section']} {s['at']}  {text}", flush=True)

    def news(self, why):
        """Did the story move? Then everything is worth trying again."""
        now = self.g.story()
        new = [f"{part}.{bit}" for part, bits in now.items() for bit in bits if bit not in self.last.get(part, ())]
        for part, bits in now.items():       # some go out again, like that of an anchor let down and pulled up
            self.last[part] = sorted({*self.last.get(part, ()), *bits})
        if not new:
            return False
        self.steps += 1
        self.tried.clear()
        self.visits.clear()
        self.g.trod.clear()
        self.g.save(f"{self.name}_{self.steps}")
        self.say(f"STORY {self.steps}: {' '.join(new)} after {why}")
        return True

    def ready(self, why):
        """Get through whatever goes on now, until the player has control."""
        n, q = len(self.g.said), len(self.g.asked)
        ok = self.g.play_on(12000)
        for options, answer in self.g.asked[q:]:
            self.say(f"   asked {options}, answered {answer}")
        for line in self.g.said[n:][-3:]:
            self.say("   " + line[:150])
        self.news(why)
        if not ok:
            raise Stuck(f"no control after {why}")

    def dull(self, place):
        """Fishing spots and places without a name can wait."""
        return 400 * (self.g.places().get(place, {}).get("name", "?") in ("?", "FishSpot"))

    def options(self):
        """What can be done here, cheapest first: (cost, key, action)."""
        g, s = self.g, self.g.state()
        here, (x, z), out = (s["map"], s["section"]), s["at"], []
        if s["map"] == WORLD:
            for arrow, n in g.places().get(g.place(), {}).get("to", {}).items():
                key = "road", g.place(), arrow
                out.append((self.tried.get(key, 0) * 1000 + 100 * self.visits.get(("place", n), 0) + self.dull(n), key, ("road", arrow, n, False)))
                key = "meet", g.place(), arrow
                out.append((self.tried.get(key, 0) * 500 + 700, key, ("road", arrow, n, True)))
            key = "enter", g.place()
            out.append((self.tried.get(key, 0) * 1000 - 10 + self.dull(g.place()), key, ("enter",)))
            return sorted(out, key=lambda o: o[0])
        reach = g.reach()
        near = lambda c, far=1: any((c[0] + dx * n, c[1] + dz * n) in reach for dx, dz in WAYS[::2] for n in range(1, far + 1))
        alike = {}
        for p in g.people():
            c = round(p["x"]), round(p["z"])
            if p["kind"] == "person" and p["type"] == CHEST and near(c) and (here, "chest", c) not in self.ever:
                out.append((abs(c[0] - x) + abs(c[1] - z), (here, "chest", c), ("talk", p["slot"])))
            if p["kind"] == "person" and p["talks"] and near(c, 2):
                alike[p["message"]] = alike.get(p["message"], 0) + 1       # their slots change each time one comes back
                key = here, "talk", p["message"], alike[p["message"]]
                out.append((self.tried.get(key, 0) * 1000 + 400 * (key in self.ever) + abs(c[0] - x) + abs(c[1] - z), key, ("talk", p["slot"])))
        for n, e in enumerate(g.exits()):
            if any(c in reach or near(c) for c in e["cells"]):
                key = here, "exit", n
                far = min(abs(c[0] - x) + abs(c[1] - z) for c in e["cells"])
                out.append((self.tried.get(key, 0) * 1000 + 300 + 400 * (e["to"] in (WORLD, 0, 1)) + 150 * self.visits.get(key, 0) + far, key, ("exit", e, key)))
        w, h, codes = g.ground()             # things to look at or open
        for i, code in enumerate(codes):
            c = i % w, i // w
            for d in range(0, 8, 2) if code == 0x50 else ():        # many work from one side only
                side = c[0] - WAYS[d][0], c[1] - WAYS[d][1]
                key = here, "look", c, d
                if side in reach and (key not in self.tried or key in self.asking):
                    far = abs(side[0] - x) + abs(side[1] - z)
                    out.append((self.tried.get(key, 0) * 1000 + 150 + 900 * (key in self.ever) + far, key, ("look", side, d)))
        heights, blocks = g.heights(), {}    # ground nobody has walked yet: stepping on some of it starts scenes
        been = {c for *m, cx, cz in g.trod if m == [*here] for c in [(cx, cz)]}
        for size, cost in (8, 250), (3, 1200):
            for c, high in heights.items():  # a deck and the sand below it are not the same ground
                b, d = (size, c[0] // size, c[1] // size, round(high / 3)), abs(c[0] - x) + abs(c[1] - z)
                if c in been:
                    blocks[b] = -1, c
                elif (here, "cell", *b) not in self.tried:
                    blocks[b] = min(blocks.get(b, (999, c)), (d, c))
            for b, (d, c) in blocks.items():
                key = here, "cell", *b
                if b[0] == size and d >= 0:
                    out.append((cost + 400 * (key in self.ever) + d, key, ("walk", c)))
        for p in g.people():                 # and lifts: to stand on, or to walk at from the edge above them
            c = min(heights, key=lambda c: abs(c[0] - p["x"]) + abs(c[1] - p["z"]))
            dx, dz = p["x"] - c[0], p["z"] - c[1]
            way = (2 if dx > 0 else 6) if abs(dx) > abs(dz) else (4 if dz > 0 else 0)
            on = abs(dx) + abs(dz) < 1.5
            key = here, "on" if on else "at", p["slot"], c
            if p["kind"] == "thing" and abs(dx) + abs(dz) < 4 and key not in self.tried:
                out.append(((200 if on else 1100) + 900 * (key in self.ever) + abs(c[0] - x) + abs(c[1] - z), key,
                            ("walk", c) if on else ("push", c, way)))
        return sorted(out, key=lambda o: o[0])

    def act(self, what):
        g = self.g
        if what[0] == "road":
            place = g.places()[what[2]]["name"]
            if g.road(what[1], what[2], what[3]) is False:
                return f"no way to {place}"
            self.visits["place", g.place()] = self.visits.get(("place", g.place()), 0) + 1
            return f"the road to {place}" + ", meeting someone" * what[3]
        if what[0] == "enter":
            g.enter()
            return "going in"
        if what[0] == "talk":
            g.talk(what[1])
            return f"talking to {what[1]}"
        if what[0] == "exit":
            e = what[1]
            g.leave(cells=e["cells"])
            s = g.state()
            if s["map"] == WORLD:            # no need to go straight back in
                self.tried.setdefault(("enter", g.place()), 1)
            self.visits[what[2]] = self.visits.get(what[2], 0) + 1
            return f"the way to {e['to']:04x}.{e['section']}"
        if what[0] == "look":
            g.use(what[1], what[2])
            return f"looking {'north east south west'.split()[what[2] // 2]} from {what[1]}"
        if g.go(what[1]) and what[0] == "push":
            g.step(60, *g.arrows(what[2]))
            return f"walking {'north east south west'.split()[what[2] // 2]} at something from {what[1]}"
        return f"walking to {what[1]}"

    def play(self, minutes):
        self.ready("the start")
        while time.time() - self.start < 60 * minutes:
            options = self.options()
            if not options:
                raise Stuck("nothing to do here")
            cost, key, what = options[0]
            if cost > 4000:
                raise Stuck("everything here was tried four times and the story does not move")
            self.g.answer = self.tried.get(key, 0)      # the next answer each time
            self.tried[key] = self.tried.get(key, 0) + 1
            self.ever.add(key)               # after a step of the story, what is new comes first
            if self.g.cheat:
                self.g.heal()
                self.g.peace = self.random.random() > 0.1       # now and then a random fight, not at every step
            why = self.act(what)
            self.say(f"{why} (cost {cost})")
            asked = len(self.g.asked)
            self.ready(why)
            if len(self.g.asked) > asked:
                self.asking.add(key)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", type=Path, required=True)
    p.add_argument("--work", type=Path, required=True)
    p.add_argument("--exe", type=Path, default=ROOT / "build" / "debug" / "BreathOfFire4PSXRecomp.exe")
    p.add_argument("--start", required=True, help="the saved state to start from")
    p.add_argument("--name", default="story", help="how to name the states it saves")
    p.add_argument("--minutes", type=float, default=5)
    p.add_argument("--peace", action="store_true", help="no random battles")
    p.add_argument("--cheat", action="store_true", help="weak enemies, a full party and few random battles")
    a = p.parse_args()
    with bof4.Game(a.exe, a.disc, a.work, load=a.start) as g:
        g.peace, g.cheat = a.peace, a.cheat
        e = Explorer(g, a.name)
        try:
            e.play(a.minutes)
        except Stuck as why:
            e.say(f"STUCK: {why}; mode {g.state()['mode']}, field {g.state()['field']}, text {g.text()[:80]!r}")
            g.shot(a.name + "_stuck")
            g.save(a.name + "_stuck")
            sys.exit(1)
        g.shot(a.name + "_end")
        g.save(a.name + "_end")
        e.say(f"time is up; story {g.story()}")


if __name__ == "__main__":
    main()
