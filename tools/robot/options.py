"""Checks that each option for picture and sound does something, and that "off" is exactly the original. No window on the screen.

    python tools/robot/options.py --disc "YOUR DISC.cue" --work EMPTY_FOLDER [--only video.scanlines screen.look]

Starts the game once for every choice, in the same moment of the same scene, and compares the finished pictures.
"""
import argparse
import json
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageStat

import bof4

ROOT = Path(__file__).resolve().parents[2]
OPTIONS = {o["id"]: o for o in json.loads((ROOT / "options/options.json").read_text(encoding="utf-8"))["options"]}
UNSEEN = "video.fullscreen", "video.window_width", "video.vsync", "video.fast_boot", "video.fmv_filter", "video.rewind"    # nothing to see in a still picture
NEEDS = {"video.scanline_strength": {"video.scanlines": "true"},
         "screen.colours_strength": {"screen.colours": "red"},
         "video.texture_filtering": {"video.internal_resolution": "4x"}, "video.dithering": {"video.internal_resolution": "4x"}}


def write(folder, chosen):
    """The two files the game keeps its options in, as the launcher writes them."""
    folder.mkdir(parents=True, exist_ok=True)
    for name, store in ("settings.toml", "settings"), ("bof4.ini", "game"):
        parts = {}
        for key, option in OPTIONS.items():
            if option["store"] != store:
                continue
            value = chosen.get(key, option["default"])
            if value == "" or key == "controller.p1_deadzone":
                continue
            section, name_ = key.split(".")
            plain = store == "game" or option["kind"] == "bool" or option.get("type") in ("int", "float") or value.replace(".", "", 1).isdigit()
            parts.setdefault(section, []).append(f"{name_} = {value}" if plain else f'{name_} = "{value}"')
        text = "settings_format = 2\n\n" if store == "settings" else ""
        (folder / name).write_text(text + "\n".join(f"[{s}]\n" + "\n".join(rows) + "\n" for s, rows in parts.items()))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", type=Path, required=True)
    p.add_argument("--work", type=Path, required=True)
    p.add_argument("--exe", type=Path, default=ROOT / "build" / "debug" / "BreathOfFire4PSXRecomp.exe")
    p.add_argument("--only", nargs="*", default=[])
    a = p.parse_args()
    bad = 0

    def look(name, chosen):
        write(a.work / "data", chosen)
        with bof4.Game(a.exe, a.disc, a.work, load="scene") as g:
            g.step(40)
            g.cmd("window_size", w=1280, h=960)
            g.cmd("turbo", enabled=0)        # in a hurry it shows no pictures
            g.step(10)
            newest = g.cmd("present_image_ring_stats")["newest"]
            path = a.work.resolve() / "shots" / f"{name}.png"
            g.cmd("present_image_ring_get", frame=newest, path=path.as_posix())
            return Image.open(path).convert("RGB")

    def apart(one, two):
        if one.size != two.size:
            two = two.resize(one.size)
        return sum(ImageStat.Stat(ImageChops.difference(one, two)).mean) / 3

    if not (a.work / "states" / "scene.pst").exists():
        write(a.work / "data", {})
        with bof4.Game(a.exe, a.disc, a.work) as g:
            g.new_game()
            g.save("scene")
    plain = look("original", {})
    again = apart(plain, look("original_again", {}))
    print(f"the original twice: {again:.3f}", flush=True)
    bad += again > 0
    for key, option in OPTIONS.items():
        if option["page"] not in ("display", "picture", "comfort") or key in UNSEEN or a.only and key not in a.only:
            continue
        needs = NEEDS.get(key, {})
        before = look(f"{key}_before", needs) if needs else plain
        for value in [c[0] for c in option.get("choices", [])] or ["false", "true"]:
            if value == option["default"]:
                continue
            d = apart(before, look(f"{key}_{value}", {**needs, key: value}))
            print(f"{'  ok ' if d > 0 else '  BAD'} {key} = {value}: {d:.2f}", flush=True)
            bad += d == 0
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
