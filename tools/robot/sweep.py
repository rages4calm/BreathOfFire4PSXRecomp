"""The whole game, a little of everywhere: from every saved place, talk to everyone and take every way out, and look for a crash,
a freeze, or a place where the player never gets control back.

    python tools/robot/sweep.py --disc "YOUR DISC.cue" --work FOLDER [--on] [--set id=value] [--part 0/2] [--every N]

FOLDER/states holds the saved places (NAME.pst), as explore.py leaves them. One line for each thing tried goes to FOLDER/sweep*.jsonl, and a
second start goes on after the last one. Do it once as shipped and once with --on, which turns nearly everything on at once: a comfort
that breaks a scene shows only when it is on in that scene.
"""
import argparse
import json
import shutil
import time
from pathlib import Path

from bof4 import Game, Stuck

ROOT = Path(__file__).resolve().parents[2]
# What a player may have on all at once. Not the ones that press buttons themselves, make it another game or need a server.
ON = {
    "picture.shape": "16:9", "picture.camera": "true", "picture.walls": "true", "picture.light": "true", "picture.ground": "true",
    "picture.wind": "true", "comfort.battle_speed": "4x", "comfort.text_speed": "instant", "comfort.enemy_hp": "number", "comfort.loading": "fast",
    "comfort.transitions": "quick", "comfort.descriptions": "clear", "comfort.masters": "menu", "comfort.shift": "start", "comfort.treasure": "everywhere",
    "comfort.run": "always", "comfort.save": "true", "comfort.bag": "true", "comfort.flashing": "less", "voice.captions": "true", "game.guide": "tell",
    "game.stats": "on", "game.timer": "both", "game.minigames": "tell", "comfort.encounters": "half", "comfort.exp": "16x", "comfort.share": "true",
    "comfort.zenny": "16x", "cheats.health": "always", "cheats.ap": "full", "cheats.enemies": "one", "cheats.items": "stay", "cheats.drops": "always",
    "cheats.steal": "always", "cheats.points": "most", "uncut.scenes": "true", "uncut.store": "true", "uncut.identify": "true",
}
VIDEO = '[video]\ninternal_resolution = "%s"\ngeometry_correction = %s\nsmooth_motion = "%s"\n'


class TooFar(Exception):
    """Not reached in time: people walk about, and some doors are shut at this point of the story."""


class Timed(Game):
    until = None

    def step(self, frames=1, *buttons):
        if self.until and self.frame > self.until:
            self.until = None
            raise TooFar
        return super().step(frames, *buttons)


def settings(work, chosen, on):
    known = {o["id"] for o in json.loads((ROOT / "options/options.json").read_text(encoding="utf-8"))["options"]}
    if wrong := [name for name in chosen if name not in known]:
        raise SystemExit(f"no such option: {wrong}")
    by = {}
    for name, value in chosen.items():
        section, _, key = name.partition(".")
        by.setdefault(section, []).append(f"{key} = {value}")
    (work / "data").mkdir(parents=True, exist_ok=True)
    (work / "data/bof4.ini").write_text("".join(f"[{s}]\n" + "\n".join(lines) + "\n" for s, lines in by.items()), newline="\n")
    (work / "data/settings.toml").write_text(VIDEO % (("2x", "true", "60") if on else ("1x", "false", "off")), newline="\n")


def trouble(g):
    """What can be seen from outside when something went wrong, or None."""
    if g.process.poll() is not None:
        return f"the game closed with code {g.process.returncode}"
    before = g.cmd("frame")["frame"]
    g.step(3)
    return None if g.cmd("frame")["frame"] > before else "the game stands still"


def tries(g):
    """What there is to do here: people one can talk to, and the ways out."""
    seen = {}
    for p in g.people():                     # one of each text is enough: crowds share theirs
        if p["kind"] == "person" and p["talks"]:
            seen.setdefault(p["message"], p["slot"])
    ways = {(e["to"], e["section"]): e for e in g.exits()}
    return [("talk", slot) for slot in seen.values()] + [("leave", e) for e in ways.values()]


def main():
    args = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    args.add_argument("--disc", required=True)
    args.add_argument("--work", required=True)
    args.add_argument("--exe", default=str(ROOT / "build/debug/BreathOfFire4PSXRecomp.exe"))
    args.add_argument("--on", action="store_true", help="nearly everything on at once")
    args.add_argument("--set", action="append", default=[], metavar="ID=VALUE")
    args.add_argument("--part", default="0/1")
    args.add_argument("--every", type=int, default=1, help="only every Nth place")
    args.add_argument("--minutes", type=float, default=1e9, help="stop after this long; the next start goes on from there")
    a = args.parse_args()

    part, parts = map(int, a.part.split("/"))
    work = Path(a.work) / (f"{'on' if a.on else 'off'}{part}")
    states = sorted((Path(a.work) / "states").glob("*.pst"))[::a.every][part::parts]
    settings(work, {**(ON if a.on else {}), **dict(s.split("=", 1) for s in a.set)}, a.on)
    report = Path(a.work) / f"sweep-{'on' if a.on else 'off'}{part}.jsonl"
    done = {json.loads(line)["state"] for line in report.read_text().splitlines()} if report.exists() else set()
    (work / "states").mkdir(exist_ok=True)
    game, start = None, time.time()

    def fresh():
        nonlocal game
        if game and game.process.poll() is None:
            try:
                game.until = None
                game.load("place")
                return
            except (Stuck, OSError):
                pass
        if game:
            game.close()
        game = Timed(a.exe, a.disc, work, "place")
        game.peace = True

    try:
        for path in states:
            state = path.stem
            if state in done:
                continue
            if time.time() - start > a.minutes * 60:
                break
            shutil.copy2(path, work / "states/place.pst")
            try:
                fresh()
                game.step(10)
                game.play_on(1500)
            except (Stuck, OSError) as error:           # such as a place saved in the middle of a fight that attacks alone do not win
                with report.open("a") as f:
                    f.write(json.dumps(dict(state=state, what="begin", ok=False, bad=str(error)[:200])) + "\n")
                print(f"[{time.time() - start:5.0f}s] {state}: does not come to a place where one can walk", flush=True)
                continue
            s = game.state()
            found = tries(game) if s["free"] else []
            lines = [dict(state=state, map=s["map"], section=s["section"], what="arrive", ok=trouble(game) is None, free=s["free"])]
            for kind, what in found:
                begin, line = time.time(), dict(state=state, map=s["map"], what=kind, to=what if kind == "talk" else [what["to"], what["section"]])
                try:
                    fresh()
                    game.step(10)
                    game.play_on(1500)
                    game.until = game.frame + 2500
                    try:
                        line["did"] = (game.talk(what) if kind == "talk" else game.leave(what["to"], what["section"])) is not False
                    except TooFar:
                        line["did"] = False
                    game.until = None
                    line["ok"] = True
                    if line["did"] and not game.play_on(5000):       # a long scene goes on; what is stuck looks the same for a while
                        looks = set()
                        for _ in range(5):
                            now = game.state()
                            looks.add(repr([game.text(), now["mode"], now["map"], [(p["x"], p["z"]) for p in game.people()]]))
                            if game.play_on(400):
                                break
                        else:
                            line.update(ok=len(looks) > 1, long=True)
                    now = game.state()
                    line["then"] = [now["map"], now["section"], now["mode"]]
                    if bad := trouble(game):
                        line.update(ok=False, bad=bad)
                except (Stuck, OSError) as error:
                    line.update(ok=False, bad=str(error)[:200])
                if not line["ok"]:
                    try:
                        game.shot(f"{state}-{kind}-{line['to']}".replace(" ", "").replace("[", "").replace("]", "").replace(",", "_"))
                    except (Stuck, OSError):
                        pass
                    print("   ", json.dumps(line), flush=True)
                line["s"] = round(time.time() - begin, 1)
                lines.append(line)
            with report.open("a") as f:
                f.writelines(json.dumps(line) + "\n" for line in lines)
            print(f"[{time.time() - start:5.0f}s] {state} map {s['map']}: {sum(line.get('did', False) for line in lines)} of {len(found)} done", flush=True)
    finally:
        if game:
            game.close()


if __name__ == "__main__":
    main()
