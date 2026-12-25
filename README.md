# Breath of Fire IV Recomp

**Breath of Fire IV** (PlayStation, USA, SLUS-01324) as a native game, built on [psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp) from your own disc.

**Status: early.** It builds on Windows. A robot player gets from the title screen to the first camp by itself, saves there, restarts, loads the save, and wins a battle. Nothing past that has been tested, and there is nothing to download.

> **Bring your own disc.** No game data, BIOS, music, hack or translation is in this repository or will be in any release.

## Planned

- Uncut English: the four cut scenes, Identify and the Dengeki Store, each with its own switch
- Widescreen, sharper 3D, crisp sprites and smooth motion
- Free camera, and walls that fade when they hide you
- Faster battles, encounter and experience options, minigame help
- Music packs, hacks and translations from your own files
- Randomizer, then Archipelago

It will play like the original until you turn something on. Every option will be in the Breath of Fire IV Companion launcher and in the in-game menu.

Breath of Fire IV is on sale at [GOG](https://www.gog.com/) and Steam. If you like it, please buy it. This port needs the PlayStation disc, not that version.

## Building (developers, Windows)

You need Git, Python 3.11 or newer, and the toolkit's [Windows compiler package](https://github.com/RetroPortingToolKit/RetroPorting-Toolchains/releases) with its `bin` folder on PATH.

```
git clone --recurse-submodules https://github.com/rages4calm/BreathOfFire4PSXRecomp.git
cd BreathOfFire4PSXRecomp
python tools/build.py --disc "path/to/Breath of Fire IV (USA).cue"
```

Your disc is only read, never copied or changed. No BIOS file is needed: the build uses the toolkit's free OpenBIOS. The game is written to `build/release`.

Most of the game's code is loaded from the disc while you play. `aot/overlays.json` lists where that code is, so the build can compile all of it ahead of time. `tools/make_code_map.py` writes that list from your disc.

[docs/FUNCTIONS.md](docs/FUNCTIONS.md) says which part of the game's code does what. [tools/robot](tools/robot/README.md) is the robot player that tests the port.

## Credits

- [psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp) by mstan and contributors: the toolkit
- [bof4-recomp](https://github.com/plaught-armor/bof4-recomp) by plaught-armor: function names and documentation, used for facts only
- [bof4-notes](https://github.com/glitch-in-the-herring/bof4-notes) by glitch-in-the-herring: game formulas and file notes
- navarchos and FlamePurge, whose hacks showed how the cut content can come back

Breath of Fire belongs to Capcom. This is an unofficial fan project.

## Community and contact

Discord: **chrono.trigger**

[**R.A.I.D. — Retro AI Development**](https://discord.gg/Ad9BwSzctP) · a Discord for AI-assisted retro reverse-engineering, decomp & recomp. I post my work there; join to discuss this project and the others.

[**Gaia Labs**](https://discord.gg/kmcDSSrYXD) · prefer games the old-fashioned way, with disassembly and ROM hacks? Check out my friends' Discord.

## License

This project's own source is under the license in `LICENSE`. The toolkit and other components have their own terms. None of them covers the game data, which is not distributed here.
