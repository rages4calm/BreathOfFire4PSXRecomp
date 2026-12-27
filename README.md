# Breath of Fire IV Recomp

**Breath of Fire IV** (PlayStation, USA, SLUS-01324) as a native game, built on [psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp) from your own disc.

**Status: early.** It builds for Windows, [Linux](docs/LINUX.md) and [Android](docs/ANDROID.md), and there is nothing to download yet. A robot player has played the whole story, from the first scene to both endings, with weakened enemies: no crash or freeze. The settings menu in the game (Esc) and the Companion launcher work in tests. Nobody has played it with a real controller yet.

> **Bring your own disc.** No game data, BIOS, music, hack or translation is in this repository or will be in any release.

## In so far

- **Widescreen** up to 48:9 that shows more of every map and battle, sharper 3D that doesn't wobble, people included, and smooth motion at 60 pictures a second
- **Free camera** on the right stick, and walls that turn see-through where they hide you
- **Comfort:** faster battles, text and loading, enemy HP, saving anywhere, running without holding the button, skipping the opening, traveling with Shift from the start, clearer descriptions of weapons and armor, a bag that sorts itself, and the yes and back buttons the way you like them, with matching pictures
- **Mouse:** point and click in every menu, in battle and on the map
- **Controller:** a guided setup for one the game does not know, and shortcuts for save states, quick save, quick load, fast-forward and rewind that you set by pressing the button you want
- **Guide** in the settings menu that reads your own game: game points, dragons and masters, where they are and what they ask for, and how many of the 167 chests you have opened in each place. Lessons can be had right there, without the walk
- **Small games:** a hint on how each one is done, or let five of them play themselves
- **Easier, if you want:** how often random battles come, more experience and money, health and AP that come back, items that stay, sure drops, thefts that always work, items and skills to add yourself, the highest numbers in battle, enemies that fall in one hit
- **Read aloud** by a voice of your computer, and captions: [docs/READ_ALOUD.md](docs/READ_ALOUD.md)
- **Music packs** from your own files, and a jukebox with all 96 songs in the settings menu: [docs/MUSIC.md](docs/MUSIC.md)
- **Lifetime numbers** and a **speedrun timer** with splits: [docs/STATS.md](docs/STATS.md)
- **HD pictures:** people, monsters, places, faces and menus with four times the detail, made on your PC from your own disc: [docs/HD.md](docs/HD.md)
- **Sunlight and shadows**, **living grass and water** and **wind in the trees** for places under the open sky, each with its own switch
- **Picture packs** from your own files, and collecting the game's pictures to make one: [docs/PICTURES.md](docs/PICTURES.md)
- **RetroAchievements** in Casual mode, new and not yet proven with a real unlock:
  [docs/RETROACHIEVEMENTS.md](docs/RETROACHIEVEMENTS.md)
- **Randomizer:** chests, hiding places, shops, what enemies leave behind, spells, lessons, enemy groups and music, each with its own
  switch, and own saves for every seed: [docs/RANDOMIZER.md](docs/RANDOMIZER.md)
- **Archipelago:** play with friends across many games. The client is in the game, and the launcher takes you into a room:
  [docs/ARCHIPELAGO.md](docs/ARCHIPELAGO.md)
- **Uncut English**, each part with its own switch: two cut scenes, Scias's cut skill Identify, and the closed Dengeki Store with its lottery, in English
- **Hacks and languages:** give the launcher a patch you downloaded and your disc stays as it is. Tried with Better Descriptions, Cancel Button is Circle, Identify and the German translation. Each one keeps its own saves, and the launcher says which options do not go with it

## Planned

- The rest of the small games playing themselves, and what to do next in the guide
- More translations

It will play like the original until you turn something on. Every option is in the Breath of Fire IV Companion launcher and in the menu in the game (Esc): [docs/SETTINGS.md](docs/SETTINGS.md) lists them.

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

`python tools/build.py --linux --mode release` builds the Linux version on Windows; it also needs a Debian 11 sysroot (`LINUX_SYSROOT`), pkgconf and wayland-scanner, and `tools/package.py --linux` packs it. `--android` builds the [Android app](docs/ANDROID.md#building-it), which nobody has run yet.

The launcher is a separate program in [launcher](launcher), for .NET 8: `dotnet build launcher/Game.Companion.csproj -c Release`. Every option it and the game show comes from one list, `options/options.json`.

[docs/FUNCTIONS.md](docs/FUNCTIONS.md) says which part of the game's code does what. [tools/robot](tools/robot/README.md) is the robot player that tests the port.

## Credits

- [psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp) by mstan and contributors: the toolkit
- [bof4-recomp](https://github.com/plaught-armor/bof4-recomp) by plaught-armor: function names and documentation, used for facts only
- [bof4-notes](https://github.com/glitch-in-the-herring/bof4-notes) by glitch-in-the-herring: game formulas and file notes
- [Almar's Guides](https://almarsguides.com/) and [DEH Designs](http://www.dehdesigns.com/bof_iv/): where dragons and masters are found
- [dr_libs](https://github.com/mackron/dr_libs) by David Reid and [stb_vorbis](https://github.com/nothings/stb) by Sean Barrett: reading the sound files of music packs
- [rcheevos](https://github.com/RetroAchievements/rcheevos) by RetroAchievements: the official library behind the achievements
- [Archipelago](https://archipelago.gg) and its contributors: the multiworld randomizer
- [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) by Xintao Wang and others, with [ncnn](https://github.com/Tencent/ncnn) by Tencent: enlarging the pictures for HD pictures
- navarchos, Ratty and FlamePurge, whose hacks showed how the cut content can come back
- Naro, Ioev, navarchos and Twisted Phoenix, whose hacks and translation the launcher knows by name. None of them is included: you bring the file

Breath of Fire belongs to Capcom. This is an unofficial fan project.

## Community and contact

Discord: **chrono.trigger**

[**R.A.I.D. — Retro AI Development**](https://discord.gg/Ad9BwSzctP) · a Discord for AI-assisted retro reverse-engineering, decomp & recomp. I post my work there; join to discuss this project and the others.

[**Gaia Labs**](https://discord.gg/kmcDSSrYXD) · prefer games the old-fashioned way, with disassembly and ROM hacks? Check out my friends' Discord.

## License

This project's own source is under the license in `LICENSE`. The toolkit and other components have their own terms. None of them covers the game data, which is not distributed here.
