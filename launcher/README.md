# Breath of Fire IV Companion

The launcher: it checks the player's disc, changes the game's settings, keys and controller buttons, backs up saves, moves
memory cards, adds hacks and packs, makes the HD pictures and installs updates. It is built on the shared
[Companion Launcher](https://github.com/rages4calm/companion-launcher) library (`Companion.Launcher.*` packages, version 0.29.0) and needs the .NET 8 SDK; the Linux and Android versions need .NET 10.

The packages are made from that repository with `dotnet pack` and come from a local folder, named in `nuget.config` and
`desktop/nuget.config`.

```sh
# from launcher/
dotnet build Game.Companion.csproj -c Release -m:4
dotnet run -c Release --project tests/Bof4Companion.Tests.csproj     # checks on made-up files
"bin/Release/net8.0-windows/Breath of Fire IV Companion.exe" --game <game folder> --smoke-test <new folder>   # every page as a PNG, no window
dotnet build desktop/Game.Companion.Desktop.csproj -c Release -m:4   # the Linux version
```

`COMPANION_DATA_ROOT` moves the launcher's own files, for trying things out, and `COMPANION_LAUNCHER_SILENT=1` keeps it
quiet. With `BOF4_DISC=<your .cue>` the checks also read a real disc, in place.

## Adding an option

Add it to `options/options.json`, which the in-game settings are made from too. The launcher needs no change: pages, rows,
defaults, greyed-out rows, `settings.toml` and `bof4.ini` all follow that file. Only the two presets
(`GameAdapter.EnhancedValues`) are named here. `python tools/make_settings_doc.py` then writes `docs/SETTINGS.md` again.

A new option shows in English in every language until its texts are translated.

## Languages

A language is one file in `languages/`, and it is built into the launcher. The library brings its own texts (buttons, pages,
questions); the file holds those of this game.

```sh
"bin/Release/net8.0-windows/Breath of Fire IV Companion.exe" --language-template pt-BR languages/pt-BR.json
```

This writes the file for a new language, or adds what is new to one that is there and keeps what is translated. An empty
text is shown in English.

- Texts of the options come from `options/options.json` by themselves.
- **Texts written in code** are listed in `GameAdapter.Texts.cs`, with `{0}` for a value, and go through `Tr` or `TrF` where
  they are shown. Change both places together. The checks say if a text has no translation or if its `{0}` got lost.
- To see the pages in another language, put `{"Language":"pt-BR"}` into `launcher-preferences.json` in the folder of
  `COMPANION_DATA_ROOT` before drawing them. Translations are longer: look at every page once.

## The look

`Look.cs` has the colours, the logo and the picture. Nothing in them is from the game:

```sh
# from the main folder
blender -b -P tools/make_scene.py -- OUT.png     # the dragon and the field
python tools/make_art.py OUT.png                 # the logo, and the evening sky behind the scene
```

The menu's sounds are the game's own. `MenuSounds.cs` reads them from the player's disc and keeps them in the launcher's
data folder; with a `.chd`, or without a disc, the library's own sounds play.

## Files

| File | What it does |
| --- | --- |
| `GameAdapter.cs` | The game for the library: pages, reading and saving, starting, controllers, saves, updates |
| `GameAdapter.Achievements.cs` | RetroAchievements: signing in, and what turns them off |
| `GameAdapter.Archipelago.cs`, `ArchipelagoTools.cs` | The page Archipelago: player files, the room, installing into Archipelago |
| `GameAdapter.Cards.cs` | Memory card tools |
| `GameAdapter.Hacks.cs`, `Hacks.cs`, `PatchFile.cs`, `DiscChanges.cs` | Hacks and translations: reading a patch, and what it changes on the disc |
| `GameAdapter.Hd.cs`, `hd/` | Making the HD pictures |
| `GameAdapter.Move.cs`, `MoveGame.cs` | Moving the game to another folder |
| `GameAdapter.Packs.cs`, `Packs.cs`, `SevenZip.cs` | Music and picture packs |
| `GameAdapter.Texts.cs`, `languages/` | The texts written in code, and the translations |
| `GameOptions.cs` | Reads `options/options.json` |
| `NativeConfig.cs` | `settings.toml`, `bof4.ini`, `keybinds.ini`; keeps what it does not know |
| `DiscCheck.cs` | Whether the disc is the right one, and what to tell the player |
| `GameProcess.cs` | Whether the game is running: its files are not written then |
| `ProblemReport.cs` | The text file for a bug report, without names and folders |
| `Look.cs`, `scene.jpg`, `MenuSounds.cs` | Colours, logo, picture and sounds |
| `Voices.cs` | The voices of Windows, for Read aloud |
| `Dpapi.cs` | Keeps the password of a room: encrypted for this user on Windows, only in a file of the player's own elsewhere |
| `FileQuestions.cs`, `HostPlatform.cs`, `windows/` | File windows, and what differs between Windows, Linux and Android |
| `desktop/`, `android/` | The Linux version and the [Android app](../docs/ANDROID.md#building-it) |
| `tests/` | The checks |

The launcher keeps the disc path, the folder, the controller profiles and the save backups in its own data folder.
Everything else is in the game's files beside its program. A release must not contain a file that players change
(`settings.toml`, `bof4.ini`, `input.ini`, `keybinds.ini`, `saves/`): an update carries those over.
