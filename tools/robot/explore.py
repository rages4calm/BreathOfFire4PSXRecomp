"""Play on without being told how: talk to everyone, take every way out, and notice when the story moves.

    python tools/robot/explore.py --disc "YOUR DISC.cue" --work FOLDER --start STATE [--minutes 5]

A step of the story shows as a changed story bit, so nothing here needs to know the plot. Each step is saved as a
state (story_1, story_2, ...) in the work folder, and a later run can start from any of them.
"""
import argparse
import json
import random
import re
import sys
import time
from pathlib import Path

import atlas
import barrels
import cubes
import lifts
import swamp
import bof4
import tower
import wagons
from bof4 import CHEST, WAYS, WORLD, Stuck

DRAGONSLAYER, IMPORTANT = 0x56, 0x8011B598                          # the sword Lord Yuna hands over, the only one that cuts what holds Elina
CAMP = 0x101A                                           # where the party sits round the fire

ROOT = Path(__file__).resolve().parents[2]

NAMES = "Ryu Nina Cray Scias Ursula Ershin Fou-Lu".split()
LAVA, ROCK = 0x424, 0x59                     # inside Mt. Glom


class Explorer:
    def __init__(self, game, name="story", log=print):
        self.g, self.name, self.log = game, name, log
        self.asking = set()                  # what asked a question: worth another answer
        self.quizzes = {}                    # what asked and has answers left to try: what another go costs
        self.tried, self.ever, self.visits, self.steps, self.random = {}, set(), {}, 0, random.Random(1)
        self.entered = None                  # the last place that was entered
        self.here = self.back = None         # the map it is on, and the exit it came in by
        self.inside = set()                  # places on the world map that were entered or left
        self.skip = set()                    # maps there is no need to go to
        self.plan, self.ways = [], {}        # where to go before anything else: (place on the world map, map or None); all exits
        self.hops, self.keep = {}, None      # lifts and the like that led to another map: {here: {there: key}}; the file they are kept in
        self.closed = set()                  # roads that turned out to be closed
        self.lifts, self.heard = set(), ""   # niches that led to another map; the last thing said in a long scene
        self.links, self.fresh = {}, {}      # which way led where, map by map; what there is to do and was never done
        self.led = set()                     # who went first since the story last moved
        self.levers = set()                  # things to look at that raise or lower a bridge
        self.treasure = None                 # the bag of important things as it was
        self.sealed = {}                     # doors that ask for a charm, and where they are
        self.asked_who = set()                   # where and how far in the story the leader was chosen by what the map asks
        self.lost = {}                       # walks that ended half-way, as when a crate went down on the way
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
            treasure = self.g.read(IMPORTANT, 0x80)
            if self.treasure not in (None, treasure):
                self.steps += 1
                self.g.save(f"{self.name}_{self.steps}")
                self.say(f"TREASURE {self.steps}: something new in the bag of important things, after {why}")
            self.treasure = treasure
            return False
        self.steps += 1
        self.tried.clear()
        self.led.clear()
        self.quizzes.clear()
        self.g.talks.clear()
        self.visits.clear()
        self.g.trod.clear()
        self.g.walls.clear()                 # somebody may have stood there
        self.g.save(f"{self.name}_{self.steps}")
        self.say(f"STORY {self.steps}: {' '.join(new)} after {why}")
        return True

    def ready(self, why):
        """Get through whatever goes on now, until the player has control."""
        n, q = len(self.g.said), len(self.g.asked)
        while not (ok := self.g.play_on(9000)) and len(self.g.said) > n and self.g.said[-1] != self.heard:
            self.heard = self.g.said[-1]     # a long scene, but there is always something new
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

    def planned(self, s):
        """The next step to where the plan wants to go: the end of an option's key, or None."""
        while self.plan:
            place, to = self.plan[0]
            if s["map"] == WORLD:
                at, places = self.g.place(), self.g.places()
                if at == place:
                    return "enter", at
                came, queue = {at: None}, [at]
                for n in queue:
                    for arrow, m in places.get(n, {}).get("to", {}).items():
                        if m not in came and (n, arrow) not in self.closed:
                            came[m] = n, arrow
                            queue.append(m)
                if place not in came:
                    return None
                while came[place][0] != at:
                    place = came[place][0]
                return "road", at, came[place][1]
            here = s["map"], s["section"]
            way = atlas.route(self.ways, here, to) if to else None
            if way == [] or to is None and self.entered == place:
                self.say(f"there: the plan was {self.plan.pop(0)}")
                continue
            way = way or atlas.route(self.ways, here, WORLD)
            return way and (self.hops.get(here, {}).get(way[0]) or ("exit", way[0]))
        return None

    def where(self, s):
        """The map and its section, and in the Tower of Wind the ledge too: the ground between them is air."""
        return (s["map"], s["section"], *([min(self.g.heights())] if s["map"] == tower.TOWER else ()))

    def options(self):
        """What can be done here, cheapest first: (cost, key, action)."""
        out, step = self.all_options(), self.planned(self.g.state())
        if step:
            fits = lambda key, what: key == step or what[0] == "exit" and step[0] == "exit" and (what[1]["to"], what[1]["section"]) in (step[1], *((0, n) for n in range(8) if step[1][0] == WORLD), *((1, n) for n in range(8) if step[1][0] == WORLD))
            lost = step[0] == "exit" and not any(fits(key, what) for cost, key, what in out)       # it is a lift, not found yet: look for it here
            out = sorted(((300 * self.tried.get(key, 0) - 50 if fits(key, what) else cost + 1500 * (lost and what[0] == "exit"), key, what)
                          for cost, key, what in out), key=lambda o: o[0])
        return out

    def hop(self, key, here, to):
        """A lift: from now on it is a way like any other, in later runs too."""
        self.lifts.add(key)
        self.hops.setdefault(here, {})[to] = key
        self.ways.setdefault(here, []).append(to)
        if to not in self.ways or here not in self.ways[to]:
            self.ways.setdefault(to, []).append(here)            # there will be a way back
        if self.keep:
            self.keep.write_text(json.dumps([[a, b, k] for a, row in self.hops.items() for b, k in row.items()]))

    def recall(self, keep):
        """The lifts of earlier runs."""
        self.keep, whole = keep, lambda v: tuple(map(whole, v)) if isinstance(v, list) else v
        for here, to, key in map(whole, json.loads(keep.read_text())) if keep.exists() else ():
            self.hop(key, here, to)

    def all_options(self):
        g, s = self.g, self.g.state()
        here, (x, z), out = self.where(s), s["at"], []
        if s["map"] == WORLD:
            for arrow, n in g.places().get(g.place(), {}).get("to", {}).items():
                key = "road", g.place(), arrow
                old = 100 * self.visits.get(("place", n), 0) + 200 * (n in self.inside)
                out.append((self.tried.get(key, 0) * 1000 + old + self.dull(n), key, ("road", arrow, n, False)))
                key = "meet", g.place(), arrow
                # somebody may wait on the road to a place nobody has been to
                out.append((self.tried.get(key, 0) * 500 + (700 if old else 150), key, ("road", arrow, n, True)))
            key = "enter", g.place()
            old = 500 * (g.place() in self.inside)       # first where nobody has been yet
            out.append((self.tried.get(key, 0) * 1000 - 10 + old + self.dull(g.place()), key, ("enter",)))
            return sorted(out, key=lambda o: o[0])
        other = g.waiting()
        if other is not None:                # two groups: what one has tried, the other has not
            here = *here, other
            key = here, "group"
            out.append((self.tried.get(key, 0) * 700 + 600, key, ("group",)))
        reach = g.reach()
        near = lambda c, far=1: any((c[0] + dx * n, c[1] + dz * n) in reach for dx, dz in WAYS[::2] for n in (range(1, far + 1) or [0])) or \
            any((c[0] + dx, c[1] + dz) in reach for dx, dz in WAYS[1::2])
        alike = {}
        for p in g.people():
            c = round(p["x"]), round(p["z"])
            if p["kind"] == "person" and p["type"] == CHEST and near(c) and (here, "chest", c) not in self.ever:
                out.append((abs(c[0] - x) + abs(c[1] - z), (here, "chest", c), ("talk", p["slot"])))
            if p["kind"] == "person" and p["talks"] and p["type"] != barrels.BARREL and here[0] != swamp.MAP and near(c, 2):
                alike[p["message"]] = alike.get(p["message"], 0) + 1       # their slots change each time one comes back
                key = here, "talk", p["message"], alike[p["message"]]
                again = 1000 * self.tried.get(key, 0) + 400 * (key in self.ever) if key not in self.quizzes else self.quizzes[key]
                out.append((again + abs(c[0] - x) + abs(c[1] - z), key, ("talk", p["slot"])))
        exits = [(min(abs(c[0] - x) + abs(c[1] - z) for c in e["cells"]), n) for n, e in enumerate(g.exits()) if e["cells"]]
        if here[:2] != self.here:            # just come in: the way back is the last to take
            self.here, self.entry, self.back = here[:2], (x, z), min(exits)[1] if exits and min(exits)[0] < 4 else None
        for n, e in enumerate(g.exits()):
            if g.doors(e["cells"], e["floor"]):
                key = here, "exit", n
                far = min(abs(c[0] - x) + abs(c[1] - z) for c in e["cells"])
                cost = 300 + 2000 * (e["to"] in self.skip) + 400 * (e["to"] in (WORLD, 0, 1)) + 150 * (self.visits.get(key, 0) + (n == self.back)) + far
                out.append((self.tried.get(key, 0) * 1000 + cost, key, ("exit", e, key)))
            elif any(p["type"] == barrels.BARREL for p in g.people()) :
                key = here, "clear", n
                out.append((self.tried.get(key, 0) * 1000 + 350, key, ("clear", e)))
        for c, side, d in g.sights() if here[:2] != cubes.ROOM else ():        # things to look at or open; many work from one side only
            key = here, "look", c, side[2], d
            far = abs(side[0] - x) + abs(side[1] - z)
            if key in self.levers:           # it may be needed again and again
                out.append((480 + 150 * self.visits.get(key, 0) + far, key, ("look", side, d)))
            elif key not in self.tried or key in self.asking:
                out.append((self.tried.get(key, 0) * 1000 + 150 + 900 * (key in self.ever) + far, key, ("look", side, d)))
        for p in g.people() if here[0] == LAVA else ():
            c = round(p["x"]), round(p["z"])
            if p["type"] == ROCK and near(c, 0):         # the rocks in the lava change places with each random battle
                key = here, "fight", p["slot"]
                out.append((320 + 150 * self.tried.get(key, 0) + abs(c[0] - x) + abs(c[1] - z), key, ("fight", c)))
        heights, blocks = g.heights(), {}    # ground nobody has walked yet: stepping on some of it starts scenes
        been = {(cx, cz, n) for *m, cx, cz, n in g.trod if m == [*here[:2]]} if other is None else set()
        for size, cost in (8, 250), (3, 1200):
            for c, high in heights.items():  # a deck and the sand below it are not the same ground
                b, d = (size, c[0] // size, c[1] // size, round(high / 3), c[2]), abs(c[0] - x) + abs(c[1] - z)
                if c in been:
                    blocks[b] = -1, c
                elif (here, "cell", *b) not in self.tried:
                    blocks[b] = min(blocks.get(b, (999, c)), (d, c))
            for b, (d, c) in blocks.items():
                key = here, "cell", *b
                if b[0] == size and d >= 0:
                    out.append((cost + 400 * (key in self.ever) + d, key, ("walk", c)))
        out_there = {c for e in g.exits() for c in e["cells"]}
        for c in heights:                    # a niche: open on one side only, it may lead on to something, such as a lift
            sides = [d for d in range(0, 8, 2) if (c[0] + WAYS[d][0], c[1] + WAYS[d][1], c[2]) in heights]
            key = here, "niche", *c
            far = abs(c[0] - x) + abs(c[1] - z)
            if len(sides) != 1 or key in self.tried and key not in self.lifts or (c[0] - WAYS[sides[0]][0], c[1] - WAYS[sides[0]][1]) in out_there:
                continue
            cost = 280 + 900 * (key in self.ever) if key not in self.lifts else 310 + 150 * self.visits.get(key, 0)
            back = 400 * (abs(c[0] - self.entry[0]) + abs(c[1] - self.entry[1]) < 2)     # just come up with it
            out.append((self.tried.get(key, 0) * 1000 + cost + back + far, key, ("push", c, (sides[0] + 4) % 8)))
        for c, side, d in g.gates():         # a doorway that is no exit: the way onto a lift, say
            key = here, "gate", *c, side[2]
            if key not in self.tried or key in self.lifts:
                cost = 290 + 900 * (key in self.ever) if key not in self.lifts else 310 + 150 * self.visits.get(key, 0)
                out.append((self.tried.get(key, 0) * 1000 + cost + abs(side[0] - x) + abs(side[1] - z), key, ("push", side, d)))
        w, h = g._ground[1].floor(0)[:2] if g._ground[1] else (999, 999)
        for c in heights:                    # ground that runs on past the edge of the map
            for d in range(0, 8, 2):
                key = here, "edge", d, c[2]
                if not (0 <= c[0] + WAYS[d][0] < w and 0 <= c[1] + WAYS[d][1] < h) and key not in self.tried and w < 999:
                    out.append((292 + 900 * (key in self.ever) + abs(c[0] - x) + abs(c[1] - z), key, ("push", c, d)))
        for p in g.people():                 # a gondola is one of the "people", and is boarded from one side only
            if p["kind"] != "person" or p["talks"] or p["type"] in (CHEST, barrels.BARREL):
                continue
            for d in range(0, 8, 2):
                near_it = [c for c in heights if abs(c[0] + WAYS[d][0] - p["x"]) < 0.6 and abs(c[1] + WAYS[d][1] - p["z"]) < 0.6 and abs(heights[c] - p["h"]) < 3]
                key = here, "side", p["slot"], d, *(near_it[0][2:] if near_it else ())
                if near_it and (key not in self.tried or key in self.lifts):
                    cost = 285 + 900 * (key in self.ever) if key not in self.lifts else 310 + 150 * self.visits.get(key, 0)
                    out.append((self.tried.get(key, 0) * 1000 + cost + abs(near_it[0][0] - x) + abs(near_it[0][1] - z), key, ("push", near_it[0], d)))
                for c in heights:                # some are two steps wide, and only one of the two is the way in
                    ahead, aside = ((c[n] + WAYS[d][n] - p["xz"[n]]) for n in ((0, 1) if d % 4 else (1, 0)))
                    key = here, "wide", *c, d
                    if near_it and abs(ahead) < 0.6 and 0.6 <= abs(aside) < 1.4 and abs(heights[c] - p["h"]) < 3 and (key not in self.tried or key in self.lifts):
                        cost = 295 + 900 * (key in self.ever) if key not in self.lifts else 310 + 150 * self.visits.get(key, 0)
                        out.append((self.tried.get(key, 0) * 1000 + cost + abs(c[0] - x) + abs(c[1] - z), key, ("push", c, d)))
        if here[0] == barrels.ISLAND and max(heights.values()) < 6 and barrels.ORB in heights:
            key = here, "island"
            out.append((self.tried.get(key, 0) * 700 + 100, key, ("island",)))
        if here[0] == wagons.GATE and z > 20 and 9 in g.story().get(14, ()):
            key = here, "wagons"
            out.append((self.tried.get(key, 0) * 700 - 90, key, ("wagons",)))
        for cage, floor in lifts.rides(g):
            key = here, "ride", cage, floor
            cost = 430 + 500 * ((here[0], floor) in self.fresh)      # everything within reach on foot comes first
            out.append((self.tried.get(key, 0) * 1000 + cost + 150 * self.visits.get(key, 0), key, ("ride", cage, floor)))
        for n, c, d in tower.ledges(g):      # to be jumped from, with the wind and without
            for wind in 1, 0:
                key = here, "leap", n, wind
                out.append((self.tried.get(key, 0) * 1000 + 305 - 5 * wind + 150 * self.visits.get(key, 0) + abs(c[0] - x) + abs(c[1] - z), key, ("leap", c, d, wind)))
        for p in g.people():                 # who has nothing to say may still answer to what someone in the party can do
            quiet = not p["talks"] or any(k[:3] == (here, "talk", p["message"]) for k in self.lost)
            if p["kind"] != "person" or p["type"] in (CHEST, barrels.BARREL) or not (quiet or p["type"] == 1):
                continue
            spots = [(abs(c[0] - x) + abs(c[1] - z), c, d) for c in heights for d in range(0, 8, 2)
                     if abs(heights[c] - p["h"]) < (2.5 if p["type"] == 1 else 1)         # a jug on a cabinet comes down when Ershin butts it
                     and abs(c[0] + WAYS[d][0] - p["x"]) < 0.9 and abs(c[1] + WAYS[d][1] - p["z"]) < 0.9]
            for who in (g.party() if quiet else [0]) if spots else ():     # type 1 is a thing one can ask about; a sword may do more
                key = here, "skill", p["slot"], who
                if key not in self.tried:
                    far, c, d = min(spots)
                    out.append((330 + 900 * (key in self.ever) + far, key, ("skill", c, d, who)))
        for p in g.people():                 # and lifts: to stand on, or to walk at from the edge above them
            c = min(heights, key=lambda c: abs(c[0] - p["x"]) + abs(c[1] - p["z"]))
            dx, dz = p["x"] - c[0], p["z"] - c[1]
            way = (2 if dx > 0 else 6) if abs(dx) > abs(dz) else (4 if dz > 0 else 0)
            on = abs(dx) + abs(dz) < 1.5
            key = here, "on" if on else "at", p["slot"]      # once each: some follow the party about
            if p["kind"] == "thing" and abs(dx) + abs(dz) < 4 and key not in self.tried:
                out.append(((200 if on else 1100) + 900 * (key in self.ever) + abs(c[0] - x) + abs(c[1] - z), key,
                            ("walk", c) if on else ("push", c, way)))
        for p in g.people():                 # a gondola that hangs a little way off the edge
            level = [c for c in heights if abs(heights[c] - p["h"]) < 1.5]
            if p["kind"] != "person" or p["talks"] or p["type"] or not level:
                continue
            c = min(level, key=lambda c: abs(c[0] - p["x"]) + abs(c[1] - p["z"]))
            dx, dz = p["x"] - c[0], p["z"] - c[1]
            for d in (2 if dx > 0 else 6), (4 if dz > 0 else 0):
                key = here, "toward", *map(round, (p["x"], p["z"])), d
                if 1.5 <= abs(dx) + abs(dz) < 6 and (key not in self.tried or key in self.lifts):
                    cost = 299 + 900 * (key in self.ever) if key not in self.lifts else 310 + 150 * self.visits.get(key, 0)
                    out.append((self.tried.get(key, 0) * 1000 + cost + abs(c[0] - x) + abs(c[1] - z), key, ("push", c, d)))
        # the wings of a door are people to walk into, too, but behind them is a way out, and that is on the list already
        out = [o for o in out if o[2][0] != "push" or o[1] in self.lifts or tuple(o[2][1][i] + WAYS[o[2][2]][i] for i in (0, 1)) not in out_there]
        return sorted(out, key=lambda o: o[0])

    def bridges(self):
        """How high the parts of the place stand that levers move."""
        return {p["slot"]: round(p["h"] / 2) for p in self.g.people() if p["kind"] == "person" and p["type"] == 0}

    def detour(self, here, options, rank):
        """Nothing new here: the first step of the shortest way to a map with something new. (option, answer to give) or None."""
        came, queue = {here: None}, [here]
        for m in queue:
            if m != here and rank in self.fresh.get(m, {}).values():
                while came[m][0] != here:
                    m = came[m][0]
                _, key, answer = came[m]
                return next(((o, answer) for o in options if o[1] == key), None)
            for (key, answer), to in self.links.get(m, {}).items():
                if to not in came:
                    came[to] = m, key, answer
                    queue.append(to)
        return None

    def act(self, what):
        g = self.g
        if what[0] == "road":
            place = g.places()[what[2]]["name"]
            if g.road(what[1], what[2], what[3]) is False:
                self.closed.add((g.place(), what[1]))
                return f"no way to {place}"
            self.visits["place", g.place()] = self.visits.get(("place", g.place()), 0) + 1
            return f"the road to {place}" + ", meeting someone" * what[3]
        if what[0] == "enter":
            self.entered = g.place()
            self.inside.add(self.entered)
            g.enter()
            return "going in"
        if what[0] == "talk":
            self.fine = g.talk(what[1])
            return f"talking to {what[1]}" + " in vain" * (not self.fine)
        if what[0] == "fight":
            g.go(what[1])
            g.peace = False
            for n in range(12):              # to and fro on that rock, until someone comes
                g.write(bof4.STEPS_LEFT, b"\1")
                g.go((what[1][0] + 1 - n % 2, what[1][1]))
                if g.state()["mode"] == "battle":
                    break
            return f"meeting someone on the rock at {what[1]}"
        if what[0] == "group":
            g.tap("SELECT", 4, 60)
            return "changing over to the other group"
        if what[0] == "exit":
            e = what[1]
            g.leave(door=e)
            s = g.state()
            if s["map"] == WORLD:            # no need to go straight back in
                self.inside.add(g.place())
                self.tried.setdefault(("enter", g.place()), 1)
            self.visits[what[2]] = self.visits.get(what[2], 0) + 1
            return f"the way to {e['to']:04x}.{e['section']}"
        if what[0] == "clear":
            was = g.state()["map"]
            done = barrels.clear(g, what[1]["cells"]) and (g.state()["map"] != was or g.leave(door=what[1]) is not False)
            return f"pushing barrels out of the way to {what[1]['to']:04x}" + " in vain" * (not done)
        if what[0] == "wagons":
            return "over the wagons" + " in vain" * (not wagons.over(g))
        if what[0] == "island":
            return "stopping the island" + " in vain" * (not barrels.island(g))
        if what[0] == "look":
            g.use(what[1], what[2])
            return f"looking {'north east south west'.split()[what[2] // 2]} from {what[1]}"
        if what[0] == "ride":
            return f"the lift to {lifts.NAMES[what[2]]}" + " in vain" * (not lifts.ride(g, *what[1:]))
        if what[0] == "leap":
            self.fine = tower.leap(g, *what[1:])
            return f"jumping {'north east south west'.split()[what[2] // 2]} from {what[1]} {'with' if what[3] else 'without'} the wind"
        if what[0] == "skill":
            g.skill(*what[1:])
            g.play_on(600)
            if "with this sword" in " ".join(g.said[-2:]) and g.wear(0, DRAGONSLAYER):
                g.skill(*what[1:])
            return f"{NAMES[what[3]]} uses a skill from {what[1]}"
        if g.go(what[1]) and what[0] == "push":
            g.step(60, *g.arrows(what[2]))
            return f"walking {'north east south west'.split()[what[2] // 2]} at something from {what[1]}"
        return f"walking to {what[1]}"

    def next_leader(self):
        """Everything was tried once: let someone else go first and talk to everybody again. Guards make way for a princess."""
        g = self.g
        if g.state()["map"] == WORLD or not g.state()["free"]:
            return False
        self.led.add(g.u8(bof4.OBJECTS + g.u8(bof4.LEADER) * 0xFC + 0xC0))
        for who in g.party():
            if who not in self.led:
                self.led.add(who)
                if g.bring(who) and g.lead(who):
                    self.tried = {key: n for key, n in self.tried.items() if key[1] != "talk"}
                    self.ever = {key for key in self.ever if key[1] != "talk"}
                    self.say(f"{NAMES[who]} goes first now")
                    return True
        return False

    def right_leader(self):
        """Some answers depend on who walks in front: soldiers report to Ursula. The scripts of the map say so (F0 0A and who),
        so let that one go first, once for every step of the story."""
        g = self.g
        s, story = g.state(), str(g.story())
        if not s["free"] or s["map"] in (WORLD, bof4.TENT, CAMP) or (s["map"], story) in self.asked_who:
            return
        self.asked_who.add((s["map"], story))
        now = g.u8(bof4.OBJECTS + g.u8(bof4.LEADER) * 0xFC + 0xC0)
        wanted = {m[1][0] for m in re.finditer(rb"\xf0\x0a([\x00-\x05])", b"".join(g.read(0x801F0800 + i, 4096) for i in range(0, 0x4000, 4096)))}
        for who in sorted(wanted - {now} & set(g.party())) if now not in wanted else ():
            if g.bring(who) and g.lead(who):
                self.say(f"{NAMES[who]} goes first here")
                break

    def play(self, minutes):
        self.ready("the start")
        left = None                          # what was done last, and where: it may have led somewhere else
        while time.time() - self.start < 60 * minutes:
            self.right_leader()
            options = self.options()
            for _ in range(40):              # a scene with the party off the map, as when a lift is shown moving
                if options:
                    break
                self.g.step(60)
                self.ready("a wait")
                options = self.options()
            if not options:
                raise Stuck("nothing to do here")
            start = self.g.state()
            here = self.where(start)
            if left and left[0] != here and (left[2] in ("exit", "push", "leap", "ride") or left[1][1] == "on") and WORLD not in (here[0], left[0][0]):
                self.links.setdefault(left[0], {})[left[1], left[3]] = here
                if left[2] != "exit":
                    if left[2] not in ("leap", "ride"):
                        self.hop(left[1], left[0], here)
                    self.visits[left[1]] = self.visits.get(left[1], 0) + 1
                    self.tried.pop(left[1], None)
            if here[0] != WORLD:
                self.fresh[here] = {key: int(what[0] == "ride" or what[0] == "exit" and what[1]["to"] == WORLD) for cost, key, what in options
                                    if key not in self.ever and key not in self.asking
                                    and (what[0] == "exit" and what[1]["to"] not in self.skip or key[1] in ("look", "niche", "chest", "talk", "leap", "ride"))}
                for rank in 0, 1:            # what is new comes before what was done already, here or elsewhere; the world map last
                    if not options or options[0][0] <= 420:
                        break
                    way = next(((o, None) for o in options if self.fresh[here].get(o[1]) == rank), None) or self.detour(here, options, rank)
                    if way:
                        first, self.g.wish = way
                        options.insert(0, first)
                        break
            cost, key, what = options[0]
            if cost > 1400 and self.next_leader():
                continue
            if cost > 4000:
                raise Stuck("everything here was tried four times and the story does not move")
            self.g.answer = self.tried.get(key, 0)      # the next answer each time
            self.tried[key] = self.tried.get(key, 0) + 1
            self.ever.add(key)               # after a step of the story, what is new comes first
            if self.g.cheat:
                self.g.heal()
                self.g.peace = self.random.random() > 0.1       # now and then a random fight, not at every step
            self.fine = True
            asked = len(self.g.asked)
            said, bridges = len(self.g.said), self.bridges() if what[0] == "look" else None
            why = self.act(what)
            if what[0] in ("walk", "look") and self.g.state()["at"] != what[1][:2]:
                self.fine = False
            if not self.fine and self.lost.get(key, 0) < 3:
                self.lost[key] = self.lost.get(key, 0) + 1
                self.tried[key] -= 1
                if not self.tried[key]:
                    del self.tried[key]
            self.say(f"{why} (cost {cost})")
            self.ready(why)
            self.g.wish = None
            if what[0] == "look" and self.where(self.g.state()) == here and self.bridges() != bridges:
                self.levers.add(key)
                self.visits[key] = self.visits.get(key, 0) + 1
                self.g._ground = None, None
                self.say("that was a lever: the ways here are other ones now")
            heard = " ".join(self.g.said[said:])
            if "has been sealed" in heard:
                self.sealed[key] = here
            if "use it to unlock" in heard:  # a charm: the sealed doors seen so far are worth a second look
                for k, there in self.sealed.items():
                    self.tried.pop(k, None)
                    self.ever.discard(k)
                    self.fresh.setdefault(there, {})[k] = 0
                self.say(f"{len(self.sealed)} sealed doors are worth another look")
                self.sealed.clear()
            now = self.g.state()
            if what[0] == "push" and self.where(now) == here and abs(now["h"] - start["h"]) > 2 and what[1][:2] not in self.g.reach():
                self.lifts.add(key)          # it took them to another part of the same place
                self.visits[key] = self.visits.get(key, 0) + 1
                self.tried.pop(key, None)
            left = here, key, what[0], self.g.asked[-1][1] if len(self.g.asked) > asked else None
            if len(self.g.asked) > asked:
                self.asking.add(key)
                if self.g.quiz:
                    self.quizzes[key] = 10 if self.g.quiz > 1 else self.quizzes.get(key, 0) + 200
                else:
                    self.quizzes.pop(key, None)
            else:
                self.quizzes.pop(key, None)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", type=Path, required=True)
    p.add_argument("--work", type=Path, required=True)
    p.add_argument("--exe", type=Path, default=ROOT / "build" / "debug" / "BreathOfFire4PSXRecomp.exe")
    p.add_argument("--start", required=True, help="the saved state to start from")
    p.add_argument("--name", default="story", help="how to name the states it saves")
    p.add_argument("--inside", type=int, nargs="*", default=[], help="places on the world map it knows already")
    p.add_argument("--skip", type=lambda n: int(n, 16), nargs="*", default=[], help="maps there is no need to go to")
    p.add_argument("--go", nargs="*", default=[], help="go here first, in this order: PLACE or PLACE:MAP, as in 32:20d")
    p.add_argument("--minutes", type=float, default=5)
    p.add_argument("--peace", action="store_true", help="no random battles")
    p.add_argument("--cheat", action="store_true", help="weak enemies, a full party and few random battles")
    a = p.parse_args()
    with bof4.Game(a.exe, a.disc, a.work, load=a.start) as g:
        g.peace, g.cheat = a.peace, a.cheat
        e = Explorer(g, a.name)
        e.inside |= {*a.inside}
        e.skip |= {*a.skip}
        e.plan = [(int(p), int(m, 16) if m else None) for p, _, m in (go.partition(":") for go in a.go)]
        e.ways = atlas.atlas(a.disc, a.work / "atlas.json") if e.plan else {}
        e.recall(a.work / "lifts.json")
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
