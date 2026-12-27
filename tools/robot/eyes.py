"""Watches the game move, as a player does: walks about in one place after another and looks at every picture that reaches the screen.

    python tools/robot/eyes.py --disc "YOUR DISC.cue" --work FOLDER [--set picture.shape=21:9 ...] [--part 0/2] [STATE ...]

FOLDER/states holds the saved states; without names all of them are visited. Each picture is held against the one before and the
one after it. What a player calls flicker is a thing that is wrong in one picture and right in both beside it:

    odd    dots of the picture that are nowhere near in either neighbour, also not half way between them: torn, bent or missing
    blink  dots that neither neighbour has while those two agree: something came or went for a single picture
    jerk   how often the view stood still or jumped while it was moving
    why    pictures without one in between, and what the toolkit says about it
    seam   how much of the picture's height has a straight edge where the old 4:3 picture ended (0 to 100): something that was only
           made for the old picture and does not go on in the sides

FOLDER/eyes/results.jsonl keeps a line for each place (a place that is there is not visited again), and FOLDER/eyes/PLACE.png shows the
worst moment: before, the picture, after, and where it is wrong in red. People who take another pose also make some odd dots: up
to about 250 of them mean nothing by themselves. Needs numpy and opencv-python.
"""
import argparse
import json
import subprocess
import sys
import time
from pathlib import Path

import cv2
import numpy as np

import bof4
import options

SMOOTH = {"video.smooth_motion": "60", "picture.shape": "16:9", "picture.compass": "hidden", "video.window_width": "854"}
WALK = [("RIGHT", 30), ("DOWN", 30), ("LEFT", 30), ("UP", 30)]
FIGHT = [("", 30)] + [("CROSS", 4), ("", 26)] * 6
FEW = 120                                            # fewer dots than this, nobody sees
_flow = cv2.DISOpticalFlow_create(cv2.DISOPTICAL_FLOW_PRESET_MEDIUM)


def flow(a, b):
    return _flow.calc(cv2.cvtColor(a, cv2.COLOR_BGR2GRAY), cv2.cvtColor(b, cv2.COLOR_BGR2GRAY), None)


def slide(a, b):
    """How far the picture as a whole moved."""
    f = flow(a, b)
    return float(np.median(f[..., 0])), float(np.median(f[..., 1]))


def moved(a, dx, dy):
    return cv2.warpAffine(a, np.float32([[1, 0, round(dx)], [0, 1, round(dy)]]), a.shape[1::-1], flags=cv2.INTER_NEAREST, borderMode=cv2.BORDER_REPLICATE)


def bent(a, f):
    """a, every part of it half way along its own movement."""
    y, x = np.mgrid[0:a.shape[0], 0:a.shape[1]].astype(np.float32)
    return cv2.remap(a, x - f[..., 0] / 2, y - f[..., 1] / 2, cv2.INTER_NEAREST, borderMode=cv2.BORDER_REPLICATE)


def lacks(a, b, reach=2, least=40):
    """The dots of a that b does not have within that many dots."""
    k = np.ones((2 * reach + 1,) * 2, np.uint8)
    low, high = cv2.erode(b, k).astype(np.int16), cv2.dilate(b, k).astype(np.int16)
    a = a.astype(np.int16)
    return np.maximum(low - a, a - high).max(2) > least


def solid(mask):
    return cv2.morphologyEx(mask.astype(np.uint8), cv2.MORPH_OPEN, np.ones((2, 2), np.uint8))


def odd(a, m, c):
    """Where picture m fits neither of the two beside it. A piece that is somewhere in one of them, such as an arm in another pose, fits."""
    dx, dy = slide(a, c)
    wrong = lacks(m, a) & lacks(m, c) & lacks(m, moved(a, dx / 2, dy / 2)) & lacks(m, moved(c, -dx / 2, -dy / 2))
    if solid(wrong).sum() <= FEW:
        return np.zeros(wrong.shape, np.uint8)
    wrong = solid(wrong & lacks(m, bent(a, flow(a, c))) & lacks(m, bent(c, flow(c, a))))
    high, wide = wrong.shape
    for y in range(0, high, 16):
        for x in range(0, wide, 16):
            if not wrong[y:y + 16, x:x + 16].any():
                continue
            t, l = min(y, high - 16), min(x, wide - 16)
            piece, top, left = m[t:t + 16, l:l + 16], max(0, t - 40), max(0, l - 40)
            near = min(cv2.matchTemplate(o[top:t + 56, left:l + 56], piece, cv2.TM_SQDIFF).min() for o in (a, c))
            if (max(near, 0) / 768) ** .5 < 16:
                wrong[y:y + 16, x:x + 16] = 0
    # at the very edge something may come in that neither had; only a gap is wrong there
    gap = (m.max(2) < 12) & (a.max(2) >= 24) & (c.max(2) >= 24)
    inside = np.zeros_like(wrong)
    inside[4:-4, 4:-4] = 1
    return wrong * (inside | gap)


def blink(a, m, c):
    dx, dy = slide(a, c)
    x, y = moved(a, dx / 2, dy / 2), moved(c, -dx / 2, -dy / 2)
    wrong = lacks(m, x) & lacks(m, y) & ~lacks(x, y)
    if solid(wrong).sum() > FEW:                       # a sky goes another way than the ground: every part along its own
        x, y = bent(a, flow(a, c)), bent(c, flow(c, a))
        wrong &= lacks(m, x) & lacks(m, y) & ~lacks(x, y)
    return solid(wrong)


def seam(f):
    """An edge of the scenery wanders with the view, one of the old picture stays where it is."""
    high, wide = f[0].shape[:2]
    side = (wide - high * 4 / 3) / 2
    if side < 8:
        return 0
    seen = []
    for m in f[::8]:
        step = np.abs(np.diff(m.astype(np.int16), axis=1)).max(2)
        share = ((step > 8) & (step > 1.8 * cv2.blur(step.astype(np.float32), (9, 1)))).mean(0)
        seen.append(max(share[at - 3:at + 2].max() - np.median(share[at - 25:at + 24]) for at in (round(side), round(wide - side))))
    return round(100 * float(np.percentile(seen, 80)))


def enter(g):
    """To another place and back: the game loads its pictures anew."""
    here = g.state()
    if g.u16(bof4.GAME_MODE) == 5:
        return
    away = (1181, here["section"], 49.5, 9.5) if here["map"] == 1068 else (1068, 0, 13.5, 18.5)
    for to in away, (here["map"], here["section"], here["x"], here["z"]):
        g.warp(*to)
        for _ in range(40):
            g.step(20)
            if g.state()["map"] == to[0]:
                break
        g.step(100)


def film(g, moves, reel):
    """What is on the screen while these buttons are held, one picture for each step of the console."""
    out, last, asked, was = [], None, False, 0
    for button, count in moves:
        for _ in range(count):
            if not asked:
                reel.unlink(missing_ok=True)
                was, asked = g.cmd("present_shot_seq")["seq"], True
                g.cmd("present_shot", path=reel.as_posix())
            g.step(1, *[button] * bool(button))
            for _ in range(12):
                if g.cmd("present_shot_seq")["seq"] != was:
                    last, asked = cv2.imread(str(reel)), False
                    break
                time.sleep(.001)
            if last is not None:
                out.append(last)
    return out


def look(f):
    """The numbers of a film, and its worst moment."""
    worst, worst_at, blinks, blinks_at, seen = 0, 0, 0, 0, []
    for i in range(1, len(f) - 1):
        if (f[i] == f[i - 1]).all() or (f[i] == f[i + 1]).all():
            continue
        dots = int(odd(*f[i - 1:i + 2]).sum())
        seen.append(dots)
        if (gone := int(blink(*f[i - 1:i + 2]).sum())) > blinks:
            blinks, blinks_at = gone, i
        if dots > worst:
            worst, worst_at = dots, i
    way = [sum(map(abs, slide(a, b))) if (a != b).any() else 0 for a, b in zip(f, f[1:])]
    jerk = sum(before > 1.5 and after > 1.5 and (now < .4 * min(before, after) or now > 2.2 * max(before, after))
               for before, now, after in zip(way, way[1:], way[2:]))
    return {"shown": int(sum((a != b).any() for a, b in zip(f, f[1:]))), "of": len(f) - 1, "odd": round(float(np.mean(seen)), 1) if seen else 0,
            "worst": worst, "at": worst_at, "blink": blinks, "blink_at": blinks_at, "jerk": int(jerk), "seam": seam(f), "way": round(sum(way))}


def show(f, at, eye=odd):
    """Before, the picture, after, and the same picture in grey with everything wrong in red."""
    a, m, c = f[at - 1:at + 2]
    grey = cv2.cvtColor(cv2.cvtColor(m, cv2.COLOR_BGR2GRAY) // 2, cv2.COLOR_GRAY2BGR)
    grey[eye(a, m, c) > 0] = 0, 0, 255
    return np.vstack([np.hstack([a, m]), np.hstack([c, grey])])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--disc", type=Path, required=True)
    ap.add_argument("--work", type=Path, required=True)
    ap.add_argument("--exe", type=Path, default=options.ROOT / "build" / "debug" / "BreathOfFire4PSXRecomp.exe")
    ap.add_argument("--set", action="append", default=[], metavar="ID=VALUE", help="another option than smooth motion at 16:9")
    ap.add_argument("--part", default="0/1", help="0/2 and 1/2 share the work between two of these")
    ap.add_argument("--link", action="append", default=[], type=Path, metavar="FOLDER", help="hd-pictures or plants that are made already: a link to it goes into the game folder")
    ap.add_argument("--enter", action="store_true", help="leave each place and come back first: only then do HD pictures and new plants show after loading a state")
    ap.add_argument("places", nargs="*")
    a = ap.parse_args()
    part, parts = map(int, a.part.split("/"))
    out = a.work.resolve() / "eyes"
    out.mkdir(parents=True, exist_ok=True)
    results = out / (f"results{part or ''}.jsonl")
    done = {json.loads(line)["place"] for line in results.read_text().splitlines()} if results.exists() else set()
    places = a.places or sorted(p.stem for p in (a.work / "states").glob("*.pst"))
    own = out / f"game{part}"                            # two of these must not write to the same folder
    options.write(own / "data", {**SMOOTH, **dict(pair.split("=", 1) for pair in a.set)})
    (own / "states").mkdir(parents=True, exist_ok=True)
    for folder in a.link:
        if not (own / "data" / folder.name).exists():
            if sys.platform == "win32":
                subprocess.run(["cmd", "/c", "mklink", "/J", str(own / "data" / folder.name), str(folder.resolve())], check=True, capture_output=True)
            else:
                (own / "data" / folder.name).symlink_to(folder.resolve())
    bad = 0
    for place in places[part::parts]:
        if place in done and not a.places:
            continue
        (own / "states" / "go.pst").write_bytes((a.work / "states" / f"{place}.pst").read_bytes())
        with bof4.Game(a.exe, a.disc, own, "go") as g:
            g.peace = True
            if a.enter:
                enter(g)
            g.cmd("turbo", enabled=0)                    # in a hurry it draws nothing in between
            g.step(210)
            fight = g.u16(bof4.GAME_MODE) == 5
            f = film(g, FIGHT if fight else WALK, own / "reel.png")
            why = {k: v for k, v in g.cmd("draw_list").get("native", {}).items() if v > 1}
            new = g.cmd("hd_textures").get("matched_draws", 0) if a.link else None
        r = {"place": place, "fight": fight, **look(f), "why": why, **({} if new is None else {"new": new})}
        with results.open("a") as to:
            to.write(json.dumps(r) + "\n")
        if r["worst"] > FEW:
            cv2.imwrite(str(out / f"{place}.png"), show(f, r["at"]))
        elif r["seam"] > 15:
            cv2.imwrite(str(out / f"{place}.png"), f[len(f) // 2])
        if r["blink"] > FEW:
            cv2.imwrite(str(out / f"{place}_blink.png"), show(f, r["blink_at"], blink))
        # in a fight somebody leaps right across the picture, and has another pose in every one
        wrong = r["worst"] > (1000 if fight else 250) or r["blink"] > (1000 if fight else 400) or r["jerk"] > 3 or r["seam"] > 15 or bool(why)
        bad += wrong
        print("LOOK" if wrong else "ok  ", json.dumps(r), flush=True)
    return bad


if __name__ == "__main__":
    sys.exit(main())
