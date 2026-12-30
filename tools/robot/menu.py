"""Checks the menu in the game (Esc), with no window on the screen: does it fit, does it open, does a change last?

    python tools/robot/menu.py --disc "YOUR DISC.cue" --work EMPTY_FOLDER [--pictures]
"""
import argparse
import json
import sys
import time
from pathlib import Path

import bof4

ROOT = Path(__file__).resolve().parents[2]
LIST = json.loads((ROOT / "options/options.json").read_text(encoding="utf-8"))
OPTIONS = {o["id"]: o for o in LIST["options"]}
CHANGES = {"screen.brightness": "110", "video.antialiasing_mode": '"fxaa"', "audio.spu_hq": "true", "comfort.flashing": "less", "hotkeys.fast_forward_speed": "5"}
SIZES = (640, 480), (960, 720), (1280, 720), (1280, 960), (1920, 1080), (2560, 1080), (3840, 2160), (5120, 1440), (768, 1280)
PHONES = (2400, 1080, 2.6, 0), (2340, 1080, 3, 0), (1600, 720, 2, 0), (1280, 720, 2, 0), (2560, 1600, 2, 0), (1080, 830, 2.6, 1), (720, 560, 2, 1), (1440, 1100, 3.5, 1)     # wide, high, dots to a point, upright


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", type=Path, required=True)
    p.add_argument("--work", type=Path, required=True)
    p.add_argument("--exe", type=Path, default=ROOT / "build" / "debug" / "BreathOfFire4PSXRecomp.exe")
    p.add_argument("--pictures", action="store_true", help="also write every page as a PNG into WORK/shots")
    a = p.parse_args()
    a.work.mkdir(parents=True, exist_ok=True)
    settings, own = a.work / "data" / "settings.toml", a.work / "data" / "bof4.ini"
    for file in settings, own:
        file.unlink(missing_ok=True)            # as on the first start; last time's choices would shift every step below
    own.parent.mkdir(exist_ok=True)
    own.write_text("[game]\nguide = menu\n")    # its page and its lists have to fit as well
    bad = []

    def must(done, what):
        print(("  ok   " if done else "  BAD  ") + what, flush=True)
        if not done:
            bad.append(what)

    def press(g, *names):
        """Keys as the window would send them. The game has to run for it, at its normal speed."""
        for name in names:
            g.cmd("host_key", name=name)
            time.sleep(0.3)

    def is_open(g):
        return g.cmd("menu_host")["open"]

    with bof4.Game(a.exe, a.disc, a.work) as g:
        g.step(300)
        menu = lambda text: g.cmd("mod_cmd", name="bof4.menu", args=text)["reply"]
        first = settings.read_text()
        must('internal_resolution = "1x"' in first and "fast_boot = true" in first, "the first start writes the original's settings")
        for w, h, dots, upright in (*((w, h, 0, 0) for w, h in SIZES), *PHONES):
            answer = menu(f"check {w} {h} {dots} {upright}")
            must("nothing touches" in answer, f"{w} x {h}{' phone' * bool(dots)}{' upright' * upright}: {answer}")
        if a.pictures:
            from PIL import Image
            for page in range(1 + len(LIST["pages"])):
                raw = a.work.resolve() / "page.rgba"
                w, h, *rest = menu(f"paint 1280 720 0 0 {page} 1 {raw.as_posix()}").split()
                Image.frombytes("RGBA", (int(w), int(h)), raw.read_bytes()).save(a.work / "shots" / f"menu_{page}.png")
        g.cmd("turbo", enabled=0)
        g.cmd("continue")
        must(not is_open(g), "it is closed at first")
        press(g, "Escape")
        must(is_open(g), "Esc opens it")
        before = g.cmd("frame")["frame"]
        time.sleep(0.5)
        must(g.cmd("frame")["frame"] == before, "the game waits meanwhile")
        press(g, "Escape")
        must(not is_open(g), "Esc closes it")
        time.sleep(0.5)
        must(g.cmd("frame")["frame"] > before, "the game goes on")
        press(g, "Escape")
        page = 0
        for key, value in CHANGES.items():        # E: the next page; the first page is the menu itself
            to = 1 + [p["id"] for p in LIST["pages"]].index(OPTIONS[key]["page"])
            rows = [o["id"] for o in LIST["options"] if o["page"] == OPTIONS[key]["page"] and o.get("phone") != "only"]
            press(g, *["E"] * (to - page), *["Down"] * rows.index(key), "Right")
            page, (section, name) = to, key.split(".")
            file = settings if OPTIONS[key]["store"] == "settings" else own
            part = file.read_text().partition(f"[{section}]")[2].partition("\n[")[0] if file.exists() else ""
            must(f"{name} = {value}" in part, f"{key} is {value} now, in {file.name}")
        press(g, "Escape", "Escape")         # to the first page, then away
        must(not is_open(g), "Esc closes it")
        g.cmd("pause")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
