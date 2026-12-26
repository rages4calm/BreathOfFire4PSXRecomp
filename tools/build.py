#!/usr/bin/env python3
"""Generate and build Breath of Fire IV Recomp from your own disc.

    python tools/build.py --disc "path/to/Breath of Fire IV (USA).cue"

The disc is only read. The toolkit's own `title.py` is not used: its normal
disc preparation copies the whole disc into the project. Here only the boot
program is extracted, into the ignored build/.
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
ENGINE = ROOT / "psxrecomp"
BOOT = ROOT / "build" / "disc" / "SLUS_013.24"


def run(*argv):
    argv = [str(a) for a in argv]
    print("+ " + subprocess.list2cmdline(argv), flush=True)
    subprocess.run(argv, cwd=ROOT, check=True)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", type=Path, required=True)
    p.add_argument("--mode", choices=("quick", "release", "debug"), default="release")
    p.add_argument("--jobs", type=int, default=8)
    p.add_argument("--linux", action="store_true", help="the Linux game, made on another system: cmake/linux_x64_toolchain.cmake")
    p.add_argument("--step", choices=("all", "generate", "build"), default="all")
    a = p.parse_args()
    disc = a.disc.resolve(strict=True)
    os.environ["CMAKE_BUILD_PARALLEL_LEVEL"] = str(a.jobs)
    os.environ.setdefault("PSXRECOMP_AOT_WORKERS", "1")        # each more needs memory for one more compiler
    cli = ENGINE / "psxrecomp_cli.py"
    common = ("--project-root", ROOT, "--config", ROOT / "game.toml", "--disc", disc)
    if a.step != "build":
        if not BOOT.is_file():
            BOOT.parent.mkdir(parents=True, exist_ok=True)
            run(sys.executable, ENGINE / "tools/new_project_layout/probe_disc.py", disc,
                "--identity-only", "--write-boot-exe", BOOT.parent, "--json-out", BOOT.parent / "probe.json")
        run(sys.executable, cli, "generate", *common, "--no-toolchain-download")
    if a.step != "generate":
        # The debug build is the one the test tools drive: full speed, with the toolkit's remote control in.
        options = ("-DPSX_RECOMP_UI=OFF", *(f"-D{name}=" + ("ON" if a.mode == "debug" else "OFF") for name in ("PSX_DEBUG_TOOLS", "PSX_HEADROOM_COUNTERS")),
                   "-DPSX_BUILD_MODE=" + a.mode, "-DPSX_HOST_OSD=ON",
                   "-DCMAKE_BUILD_TYPE=" + ("Debug" if a.mode == "quick" else "Release"),
                   "-DPSXRECOMP_ROOT=" + ENGINE.as_posix(),
                   "-DPython3_EXECUTABLE=" + Path(sys.executable).as_posix())
        if a.linux:
            options += ("-DCMAKE_TOOLCHAIN_FILE=" + (ROOT / "cmake/linux_x64_toolchain.cmake").as_posix(),
                        *(f"-D{name}={os.environ[name]}" for name in ("PKG_CONFIG_EXECUTABLE", "WAYLAND_SCANNER") if name in os.environ))
        run(sys.executable, cli, "rebuild", *common, "--build-dir", ROOT / "build" / (a.mode + "-linux" * a.linux), "--no-pgo",
            "--no-toolchain-download", *("--cmake-extra=" + o for o in options))


if __name__ == "__main__":
    main()
