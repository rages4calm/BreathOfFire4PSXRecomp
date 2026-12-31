#!/usr/bin/env python3
"""Play a counting build by itself, so that the compiler learns which parts of the program run most.

    python tools/build.py --disc DISC --mode release --train
    python tools/train.py --disc DISC [--states FOLDER]
    python tools/build.py --disc DISC --mode release --profile build/train.profdata --lto

The first step makes build/train, a slow program that counts every branch it takes. This one plays it, hidden and silent,
two copies at a time, and adds the counts up in build/train.profdata. The last one builds the game with them: the parts
that run most are made fast and lie together. The game does the same things as before, only in less time.

Without --states it plays from power-on: the opening, the title and the first scenes. With a folder of saved states
(.pst, of your own game) it plays from each of them: a person walking about and pressing buttons at random, in another
shape of the picture each time. Do this again whenever the game's code was generated anew.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import random
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools" / "robot"))
import bof4  # noqa: E402
import options  # noqa: E402

# What players use, the plain game first. Each place is played with the next one.
SETTINGS = [
    {},
    {"picture.shape": "16:9"},
    {"picture.shape": "16:9", "video.internal_resolution": "4x", "video.geometry_correction": "true", "video.perspective_texturing": "true"},
    {"picture.shape": "16:9", "video.smooth_motion": "60", "comfort.loading": "original"},
    {"picture.shape": "21:9", "video.internal_resolution": "4x"},
    {"picture.shape": "16:9", "video.smooth_motion": "60", "video.geometry_correction": "true", "audio.spu_hq": "true"},
]


def presses(seed, pictures, opening=False):
    """What a person might press: walking about, choosing, the menu now and then."""
    r, at, lines = random.Random(seed), 30, []
    while at < pictures:
        kind = r.random()
        if opening:
            held, wait, what = 4, 26, "START" if kind < 0.5 else "CROSS"
        elif kind < 0.5:
            held, wait, what = r.randrange(20, 80), 0, r.choice(["UP", "DOWN", "LEFT", "RIGHT", "UP+LEFT", "DOWN+RIGHT", "UP+RIGHT", "DOWN+LEFT"]) + r.choice(["", "+CIRCLE"])
        elif kind < 0.85:
            held, wait, what = 4, r.randrange(8, 30), "CROSS"
        else:
            held, wait, what = 4, r.randrange(10, 40), r.choice(["TRIANGLE", "SQUARE", "CIRCLE", "R1", "L1"])
        lines += [f"{at} {what}", f"{at + held} -"]
        at += held + wait + 1
    return "\n".join(lines) + "\n"


def play(exe, disc, work, state, chosen, pictures, seed, more=(), env=None):
    """One hidden run without a clock. Returns the finished process."""
    data = work / "data"
    options.write(data, {k: v for k, v in chosen.items() if k in options.OPTIONS})
    script = work / "presses.txt"
    pressed = presses(seed, pictures, state is None)
    if "Japan" in exe.name:                             # there each thing is on another button
        pressed = re.sub("CROSS|CIRCLE|TRIANGLE|SQUARE", lambda m: bof4.JAPAN_PAD[m[0]], pressed)
    script.write_text(pressed)
    argv = [str(exe), "--hidden-window", "--no-launcher", "--game", "game_japan.toml" if "Japan" in exe.name else "game.toml", "--disc", str(disc), "--data-dir", str(data), "--memcard-dir", str(work / "cards"),
            "--input-script", str(script), "--exit-at-frame", str(pictures), *more]
    if state:
        argv += ["--load-state", str(state)]
    (work / "cards").mkdir(exist_ok=True)
    env = dict(os.environ, SDL_AUDIODRIVER="dummy", BOF4_NO_BOXES="1", SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x0001/0x0001", SDL_JOYSTICK_HIDAPI="0", SDL_XINPUT_ENABLED="0", **(env or {}))
    with open(work / "game.log", "w") as log:
        return subprocess.run(argv, cwd=exe.parent, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=600, creationflags=subprocess.CREATE_NO_WINDOW if os.name == "nt" else 0)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", type=Path, required=True)
    p.add_argument("--exe", type=Path, default=ROOT / "build" / "train" / ("BreathOfFire4PSXRecomp" + (".exe" if os.name == "nt" else "")),
                   help="for the Japanese disc: build/train-japan/BreathOfFire4Japan.exe, with an --out of its own")
    p.add_argument("--states", type=Path, help="a folder of saved states to play from as well")
    p.add_argument("--only", help="names of states, with commas between them")
    p.add_argument("--pictures", type=int, default=1500, help="how long each place is played, 60 are a second")
    p.add_argument("--out", type=Path, default=ROOT / "build" / "train.profdata")
    p.add_argument("--profdata", default=str(Path.home() / ".local/share/retcomm/toolchains/cmake-clang-v1/latest/bin/llvm-profdata"))
    a = p.parse_args()
    exe, disc = a.exe.resolve(), a.disc.resolve()
    wanted = a.only.split(",") if a.only else None
    places = [s for s in sorted(a.states.resolve().glob("*.pst")) if not wanted or s.stem in wanted] if a.states else []
    jobs = [(None, SETTINGS[1], 9000)] + [(s, SETTINGS[n % len(SETTINGS)], a.pictures) for n, s in enumerate(places)]
    top = Path(tempfile.mkdtemp(prefix="bof4-train-"))

    def one(n):
        state, chosen, pictures = jobs[n]
        work = top / str(n)
        work.mkdir()
        done = play(exe, disc, work, state, chosen, pictures, n, env={"LLVM_PROFILE_FILE": str(top / f"{n}.profraw"), **({"PSX_RENDER_THREAD": "1", "PSX_PRESENT_THREAD": "1"} if n % 2 else {})})      # both ways of drawing
        print(f"{state.stem if state else 'power-on'}: {done.returncode}", flush=True)
        return done.returncode

    with ThreadPoolExecutor(2) as pool:
        codes = list(pool.map(one, range(len(jobs))))
    raw = [str(f) for f in sorted(top.glob("*.profraw")) if f.stat().st_size]
    if not raw:
        sys.exit("no counts were written: is this a build made with --train?")
    subprocess.run([a.profdata, "merge", "-o", str(a.out), *raw], check=True)
    shutil.rmtree(top)
    print(f"{len(raw)} of {len(jobs)} runs counted, {sum(c != 0 for c in codes)} ended badly, in {a.out}")


if __name__ == "__main__":
    main()
