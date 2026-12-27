#!/usr/bin/env python3
"""Writes src/bof4_guide_steps.inc from tools/robot/story.json: what the page Guide says under "What to do next". Run it after changing
a hint or a step."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
steps = json.loads((ROOT / "tools/robot/story.json").read_text("utf8"))["guide"]
out = ["/* Made by tools/gen_guide.py from tools/robot/story.json. {area and bit of the story bit that ends the step, hint} */"]
for step in steps:
    area, bit = step["flag"].split(".")
    out.append("{%s, %s, %s}," % (area, bit, json.dumps(step["hint"]) if "hint" in step else "nullptr"))
(ROOT / "src/bof4_guide_steps.inc").write_text("\n".join(out) + "\n", "utf8", newline="\n")
print(len(steps), "steps")
