#!/usr/bin/env python3
"""Write recomplauncher.json, which lets RecompLauncher (recomplauncher.com) set up and start the game.

    python tools/make_recomplauncher.py OUT.json

RecompLauncher checks the player's disc by its size and CRC32 (game.toml, game_japan.toml), then opens the Breath of Fire IV Companion with it, never
the game itself: players get the same thing as from GitHub, with every setting. The file has no settings of its own, because two
places would undo each other. The Companion finds the saves and settings the player already has in RecompLauncher's folder by itself
(launcher/RecompLauncherHome.cs); an update never replaces that folder. The file with the RetroAchievements sign-in is not listed as
a save, because saves can be uploaded.
"""
import json
from pathlib import Path
import sys
import tomllib

ROOT = Path(__file__).resolve().parents[1]


def main(out):
    discs = {name: tomllib.loads((ROOT / file).read_text(encoding="utf-8"))["prepare_disc"] for name, file in (("USA", "game.toml"), ("Japan", "game_japan.toml"))}
    manifest = {
        "$schema": "https://recomplauncher.com/schema/recomplauncher.json",
        "format": 1,
        "name": "Breath of Fire IV",
        "repo": "rages4calm/BreathOfFire4PSXRecomp",
        "inputs": [{
            "id": "game",
            "label": "Your own copy of the Breath of Fire IV disc for the PlayStation, American (SLUS-01324) or Japanese "
                     "(SLPS-02728): pick the .cue file, with its .bin beside it. It is only read. European and patched discs do not work here.",
            "formats": [{"type": "file", "extensions": ["cue"]}],
            "check": {"iso9660": "SYSTEM.CNF"},                 # on every PlayStation disc; the game itself says when it is another one
            "dumps": [{"name": name, "size": disc["known_sizes"][0], "crc32": disc["known_crc32"][0]} for name, disc in discs.items()],
        }],
        "start": {
            # RecompLauncher takes the first one made for the player's system. In the AppImage, --launcher tells AppRun to open the Companion.
            "program": ["Breath of Fire IV Companion.exe", "BreathOfFire4-Linux-x64.AppImage", "Breath of Fire IV Companion"],
            "args": ["--launcher", "--disc", "{input:game}"],
            "opens": "launcher",
        },
        # Only where they are, so that a backup has them too. The Companion and the game write them.
        "config": [
            {"id": "main", "format": "toml", "file": [{"path": "{data}/settings.toml"}]},
            {"id": "own", "format": "ini", "file": [{"path": "{data}/bof4.ini"}]},
        ],
        "saves": ["{data}/saves", "{data}/stats.json", "{data}/speedrun"],
        "folders": {name: [{"path": "{data}/" + name}] for name in ("saves", "logs", "pictures", "hd-pictures", "plants", "music")},
        "actions": [
            {"id": "saves", "label": "Open the folder with your saves", "open": "saves"},
            {"id": "pictures", "label": "Open the folder for picture packs", "open": "pictures"},
            {"id": "music", "label": "Open the folder for music packs", "open": "music"},
        ],
        "mods": False,
        "looks": {"graphics": "opengl", "lines": 240},
        "system": {
            "windows": {"version": "10", "graphics": {"opengl": "3.3"}},
            "linux": {"glibc": "2.29", "graphics": {"opengl": "3.3"}},
            "notes": "More 3D sharpness needs a faster graphics card.",
        },
        "exit_codes": {"0": "ok"},
    }
    Path(out).write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main(sys.argv[1])
