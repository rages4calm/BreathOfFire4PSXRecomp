"""Writes stages.json, "when can this place be reached", from what tools/robot/reach.py found.

    python tools/apworld/gen_stages.py REACH_FOLDER GATE1 GATE2 GATE3 GATE4 GATE5 GATE6 GATE7 END

Each argument after the folder is one or more runs, joined by "+" (reach-<run>.jsonl): what can be walked to while the player still
lacks the Wind Flute, the Bond, the first Bead, the second one, the Blue, the Yellow, the Red Charm, and at the end of the story.

The runs of one argument all have the story of one late save, or of one so near to it that nothing lies between.

A place's stage is the first one from which it was reached every time, up to the end: from there on it is safe to need it.
A place the end does not reach counts as missable, and Archipelago puts nothing needed there."""
from __future__ import annotations

import json
import sys
from collections import Counter
from pathlib import Path

HERE = Path(__file__).resolve().parent


def reached(folder: Path, runs: str) -> set[str]:
    rows = [json.loads(line) for run in runs.split("+") for line in (folder / f"reach-{run}.jsonl").read_text(encoding="utf-8").splitlines()]
    return {place for row in rows if "map" in row for place in row["places"]}


def main() -> None:
    if len(sys.argv) != 10:
        raise SystemExit(__doc__)
    sets = [reached(Path(sys.argv[1]), runs) for runs in sys.argv[2:]]
    old = json.loads((HERE / "stages.json").read_text(encoding="utf-8"))
    new = {}
    for place in old:
        stage = len(sets)
        while stage and place in sets[stage - 1]:
            stage -= 1
        new[place] = [len(sets) - 1, 1] if stage == len(sets) else [stage, 0]
    (HERE / "stages.json").write_text("{\n" + ",\n".join(f'"{k}": {json.dumps(v)}' for k, v in new.items()) + "\n}\n", encoding="utf-8", newline="\n")
    print("reached at each point:", [len(s) for s in sets], " not in the list:", sorted(set().union(*sets) - set(old)))
    print("safe from stretch:", dict(sorted(Counter(s for s, m in new.values() if not m).items())), " only for things nobody needs:", sum(m for _, m in new.values()))


if __name__ == "__main__":
    main()
