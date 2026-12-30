"""Does the finished program start as a player starts it? From power-on, with the settings written the way the launcher writes them:
the opening has to play and a new game has to reach its first place. Hidden and silent. Before every release:

    python tools/test/start.py FOLDER DISC                 as it comes, wide, fast text: about a minute
    python tools/test/start.py FOLDER DISC --every 0       every option once at another value, eight at a time (0, 1, 2 ...: which value)
    python tools/test/start.py FOLDER DISC id=value ...    these settings
    ... --japan                                            with the Japanese disc

FOLDER is the unpacked zip, DISC the .cue. The robot in tools/robot/new_game.py goes on from there, with a debug build.
"""
import concurrent.futures
import json
import os
import random
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import numpy as np
from PIL import Image

TOOLKIT = {"video", "audio", "hotkeys", "controller"}          # these go to settings.toml, the others to bof4.ini
LEAVE = {"archipelago", "retroachievements"}                   # need a server
ALONE = {"picture.shape", "comfort.opening", "randomizer.seed", "voice.name", "packs.pictures", "packs.music"}
OPENING, EVERY, FIRST, LAST = (1080, 1760), 20, 3000, 5200     # the movie; one picture in so many; the first place is there by then


def options():
    found = []

    def walk(x):
        if isinstance(x, dict):
            if "id" in x and "default" in x:
                found.append(x)
            x = list(x.values())
        if isinstance(x, list):
            for y in x:
                walk(y)
    walk(json.loads((Path(__file__).resolve().parents[2] / "options/options.json").read_text(encoding="utf-8")))
    return found


def write(folder, known, changed):
    lines = {}
    for o in known:
        section, key = o["id"].split(".", 1)
        value = changed.get(o["id"], o["default"])
        value = str(value).lower() if isinstance(value, bool) else str(value)
        if section in TOOLKIT:
            if not value:
                continue
            number = isinstance(o["default"], (int, float)) and not isinstance(o["default"], bool)
            number = number or (value.replace(".", "", 1).isdigit() and key != "smooth_motion")
            value = value if number or value in ("true", "false") else f'"{value}"'
        lines.setdefault((section in TOOLKIT, section), []).append(f"{key} = {value}")
    for toolkit, name, head in ((True, "settings.toml", "settings_format = 2\n\n"), (False, "bof4.ini", "")):
        (folder / name).write_text(head + "\n\n".join(f"[{s}]\n" + "\n".join(l) for (t, s), l in lines.items() if t == toolkit) + "\n")


def buttons(path, yes):
    taps = [(1800, "START"), (2104, "START"), (2300, yes)] + [(2430 + 12 * i, yes) for i in range(24)]     # new game, a name, yes
    path.write_text("".join(f"{at} {name}\n{at + 3} -\n" for at, name in taps))


def run(app, disc, known, name, changed, work):
    here = work / name
    for part in ("data", "cards", "pictures"):
        (here / part).mkdir(parents=True)
    write(here / "data", known, changed)
    buttons(here / "buttons.txt", "CIRCLE" if JAPAN else "CROSS")
    env = dict(os.environ, SDL_AUDIODRIVER="dummy", BOF4_NO_BOXES="1", BOF4_LOG="1", BOF4_VOICE_WAV=str(here / "voice.wav"))
    program = app / ("BreathOfFire4PSXRecomp.exe" if os.name == "nt" else "BreathOfFire4PSXRecomp")       # it starts the one for the disc by itself
    began = time.time()
    with open(here / "log.txt", "w") as log:
        try:
            code = subprocess.run([program, "--hidden-window", "--no-launcher", "--disc", disc, "--data-dir", here / "data", "--memcard-dir", here / "cards",
                                   "--exit-at-frame", str(LAST), "--capture-out", here / "pictures", "--capture-every", str(EVERY),
                                   "--input-script", here / "buttons.txt"], cwd=app, env=env, stdout=log, stderr=log, timeout=110,
                                  creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0)).returncode
        except subprocess.TimeoutExpired:
            code = "too slow"
    seen = {int(p.stem.split("_")[1]): np.asarray(Image.open(p).convert("L").resize((64, 48)), float) for p in (here / "pictures").glob("*.png")}
    faults = [] if code == 0 else [f"ended with {code}"]

    def part(first, last):
        return [seen[f] for f in sorted(seen) if first <= f <= last]
    movie = part(*OPENING)
    still = sum(np.abs(a - b).mean() < 0.05 for a, b in zip(movie, movie[1:]))
    if changed.get("comfort.opening") != "skip" and (len(movie) < 10 or still > len(movie) / 2):
        faults.append(f"the opening stands still ({still} of {len(movie)})")
    if sum(p.mean() > 20 for p in part(FIRST, LAST)) < 10:
        faults.append("a new game stays black")
    return name, changed, faults, round(time.time() - began), here


def every(known, turn):
    """Every option at one of its other values, eight at a time."""
    jobs = []
    for o in known:
        if o["id"].split(".")[0] in LEAVE or o["id"] in ALONE:
            continue
        now = str(o["default"]).lower()
        others = [v for v in ([str(c[0]) for c in o["choices"]] if o.get("choices") else ["true", "false"]) if v not in (now, "")]
        if others:
            jobs.append((o["id"], others[-1 - turn % len(others)]))
    random.Random(turn).shuffle(jobs)
    for i in range(0, len(jobs), 8):
        yield f"every-{turn}-{i // 8}", dict(jobs[i:i + 8])


def main():
    global JAPAN
    JAPAN = "--japan" in sys.argv
    app, disc = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve())
    known, rest = [o for o in options() if not JAPAN or "japan" not in o.get("not_in", ())], [r for r in sys.argv[3:] if r != "--japan"]
    if rest[:1] == ["--every"]:
        jobs = list(every(known, int(rest[1])))
    elif rest:
        jobs = [("these", dict(r.split("=", 1) for r in rest))]
    else:
        jobs = [("as-it-comes", {}), ("wide", {"picture.shape": "16:9"}),
                ("fast", {"comfort.text_speed": "fast", "comfort.battle_speed": "4x", "video.smooth_motion": "60"}),
                ("slow-disc", {"comfort.loading": "original", "comfort.transitions": "original"})]
    work, bad = Path(tempfile.mkdtemp(prefix="bof4-start-")), 0
    with concurrent.futures.ThreadPoolExecutor(2) as two:          # never more than two copies of the game
        for name, changed, faults, seconds, here in two.map(lambda job: run(app, disc, known, *job, work), jobs):
            print("BAD " if faults else "ok  ", name, f"{seconds} s", "; ".join(faults), flush=True)
            if faults:
                bad += 1
                print("     with", " ".join(f"{k}={v}" for k, v in changed.items()), "in", here, flush=True)
    print(len(jobs) - bad, "of", len(jobs), "start as they should")
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main())
