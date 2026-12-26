#!/usr/bin/env python3
"""Checks the randomizer's shuffle for many seeds.   python tools/rando/check.py DISC.cue [SEEDS]

Reads the groups of enemies from your own disc, builds tools/rando/check.cpp with clang++ and runs it. Nothing of the disc is
kept."""
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tools/robot")]
from atlas import part  # noqa: E402
from make_code_map import Disc  # noqa: E402


def main(disc, seeds="5000"):
    disc = Disc(Path(disc))
    groups = b"".join(p[:160] for name in sorted(disc.files) if name.startswith("BIN/BWORLD/") for p in [part(disc.read(name), 0x801F5800)] if p)
    compiler = shutil.which("clang++") or next(iter(Path.home().glob(".local/share/retcomm/toolchains/*/latest/bin/clang++.exe")), None)
    if not compiler:
        sys.exit("clang++ was not found")
    with tempfile.TemporaryDirectory() as folder:
        data, program = Path(folder, "groups.bin"), Path(folder, "check.exe")
        data.write_bytes(groups)
        subprocess.run([str(compiler), "-std=c++20", "-O2", "-static", str(ROOT / "tools/rando/check.cpp"), str(ROOT / "src/bof4_rando_gen.cpp"), "-o", str(program)], check=True)
        sys.exit(subprocess.run([str(program), str(data), seeds]).returncode)


if __name__ == "__main__":
    main(*sys.argv[1:])
