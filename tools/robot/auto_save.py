"""Closes the game the way a player does and starts it again: does the auto save bring back the same moment, and does it stay
out of the way when it should?

    python tools/robot/auto_save.py --disc "YOUR DISC.cue" --state A_SAVED_STATE.pst --work EMPTY_FOLDER

Worth trying with a state in the middle of a talk too: nobody walks there, and it must be saved all the same.
"""
import os
import argparse
import ctypes
import shutil
import sys
import time
from pathlib import Path

import bof4

ROOT = Path(__file__).resolve().parents[2]
MODE, MAP = 0x80114850, 0x8011C944


def close_window(process):
    """What the X of the window sends."""
    user = ctypes.WinDLL("user32")
    found = []

    @ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)
    def each(window, _):
        owner, name = ctypes.c_ulong(), ctypes.create_unicode_buffer(64)
        user.GetWindowThreadProcessId(ctypes.c_void_p(window), ctypes.byref(owner))
        user.GetClassNameW(ctypes.c_void_p(window), name, 64)
        if owner.value == process.pid and name.value.startswith("SDL"):
            found.append(window)
        return True

    user.EnumWindows(each, None)
    for window in found:
        user.PostMessageW(ctypes.c_void_p(window), 0x10, None, None)
    return bool(found)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", type=Path, required=True)
    p.add_argument("--state", type=Path, required=True)
    p.add_argument("--work", type=Path, required=True)
    p.add_argument("--exe", type=Path, default=ROOT / "build" / "debug" / "BreathOfFire4PSXRecomp.exe")
    a = p.parse_args()
    data = a.work / "data"
    data.mkdir(parents=True, exist_ok=True)
    (a.work / "states").mkdir(exist_ok=True)
    shutil.copy2(a.state, a.work / "states" / "start.pst")
    bad = []

    def must(done, what):
        print(("  ok   " if done else "  BAD  ") + what, flush=True)
        if not done:
            bad.append(what)

    def choose(value):
        (data / "bof4.ini").write_text(f"[game]\nauto_save = {value}\n")

    def files():
        return sorted(f for f in (a.work / "cards").rglob("*") if f.is_file() and "auto" in f.parts)

    def play(g, seconds=1.0):
        g.cmd("turbo", enabled=0)
        g.cmd("continue")
        time.sleep(seconds)

    def leave(g):
        """Closes it by its window. How long that took, or None."""
        began = time.monotonic()
        if not close_window(g.process):
            return None
        try:
            g.process.wait(12)
        except Exception:
            return None
        return time.monotonic() - began

    def moment(g):
        s = g.state()
        return g.u16(MODE), g.u16(MAP), s["x"], s["z"]

    os.environ["PSX_X_STATE_ALLOW_PROFILE_MISMATCH"] = "1"          # the state may come from an older build
    choose("off")
    with bof4.Game(a.exe, a.disc, a.work, load="start") as g:
        g.step(60)
        play(g)
        took = leave(g)
        must(took is not None and took < 4, f"off: the window closes ({took and round(took, 1)} s)")
    must(not files(), "off: nothing is written")

    choose("resume")
    with bof4.Game(a.exe, a.disc, a.work, load="start") as g:
        g.step(60)
        want = moment(g)
        play(g)
        took = leave(g)
        must(took is not None and took < 6, f"the window closes after an auto save ({took and round(took, 1)} s)")
    del os.environ["PSX_X_STATE_ALLOW_PROFILE_MISMATCH"]
    must(any(f.suffix != ".cards" for f in files()), f"the auto save is there: {[f.name for f in files()]}")

    with bof4.Game(a.exe, a.disc, a.work) as g:
        g.step(700)
        must(moment(g) == want, f"the next start is where it was: {moment(g)}, was {want}")
        old = max(f.stat().st_mtime_ns for f in files())
        play(g)
        leave(g)
    must(max(f.stat().st_mtime_ns for f in files()) > old, "closing at once after going back writes a new auto save")

    before = [(f, f.stat().st_mtime_ns) for f in files()]
    choose("save")
    with bof4.Game(a.exe, a.disc, a.work) as g:
        g.step(700)
        must(g.u16(MODE) not in (2, 4, 5), "Save on exit alone starts with the title")
        play(g)
        leave(g)
    must([(f, f.stat().st_mtime_ns) for f in files()] == before, "leaving at the title keeps the auto save")

    choose("resume")
    cards = [f for f in (a.work / "cards").rglob("*") if f.is_file() and f.suffix in (".mcd", ".mcr", ".mem", ".srm", ".bin", ".sav")]
    if cards:
        whole = cards[0].read_bytes()
        spoiled = bytearray(whole)
        spoiled[-1] ^= 0xFF
        cards[0].write_bytes(spoiled)
        with bof4.Game(a.exe, a.disc, a.work) as g:
            g.step(700)
            must(g.u16(MODE) not in (2, 4, 5), "a card that changed since: it starts normally")
        cards[0].write_bytes(whole)
    else:
        must(False, "no memory card found to change")

    state = next(f for f in files() if f.suffix != ".cards")
    whole = state.read_bytes()
    state.write_bytes(whole[: len(whole) // 2])
    with bof4.Game(a.exe, a.disc, a.work) as g:
        g.step(700)
        must(g.process.poll() is None and g.u16(MODE) not in (2, 4, 5), "half a file: it starts normally")
    state.write_bytes(whole)

    with bof4.Game(a.exe, a.disc, a.work) as g:
        g.step(700)
        must(moment(g) == want, "with the whole file again it goes back")
        g.cmd("mod_cmd", name="bof4.auto", args="away")
        play(g, 2)
        must("waited -1" not in g.cmd("mod_cmd", name="bof4.auto", args="")["reply"], "a phone's app that is left has saved: " + g.cmd("mod_cmd", name="bof4.auto", args="back")["reply"])
    print("all good" if not bad else f"{len(bad)} bad")
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main())
