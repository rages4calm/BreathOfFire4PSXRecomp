<h1 align="center"><img src="docs/images/logo.png" alt="Breath of Fire IV Recomp" width="560"></h1>

> **Stuck on a white screen after the Capcom logo, or on black after naming the hero? [Get 0.1.1 or newer](https://github.com/rages4calm/BreathOfFire4PSXRecomp/releases/latest).** Both are fixed. Your saves and settings stay.

**Breath of Fire IV** (PlayStation, **American or Japanese disc**) as a native game for Windows, Linux and Android: fast loading, widescreen up to 48:9, 3D up to 16 times sharper, smooth motion,
a free camera, save anywhere, rewind, a guide that reads your own game, a randomizer, Archipelago, music and picture packs, hacks and translations, and about a hundred settings, all changed in
the launcher or **while you play with Esc**. It is built on [psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp) from your own disc.

**It plays like the original until you turn something on. Only the PlayStation's waiting is shorter,** and even that you can have [back](#less-waiting). You never edit a file.

[**Download**](https://github.com/rages4calm/BreathOfFire4PSXRecomp/releases/latest) · [**Is it supported?**](#is-it-supported) · [**Android**](#android) · [Quick start](#quick-start) · [Esc menu](#the-in-game-menu-press-esc) ·
[Features](#features) · [Controls](#controls) · [Launcher](#the-companion-launcher) · [**FAQ**](#faq) · [Every setting](docs/SETTINGS.md) · [Report a bug](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/new/choose)

**Discord:** `chrono.trigger` (project author) · [**R.A.I.D. — Retro AI Development**](https://discord.gg/Ad9BwSzctP)

<p align="center">
  <img src="docs/images/ultrawide-town.jpg" alt="A town in 32:9 ultrawide" width="98%">
</p>
<p align="center">
  <img src="docs/images/ultrawide-battle.jpg" alt="A great spell in battle, in 32:9" width="98%">
</p>

> **You need your own disc of the game.** No game data, BIOS, music, hack or translation is in this repository or in any release.

> **It is new, so please test it.** An automatic player went through the whole story, from the first scene to both endings, with weakened enemies: no crash and no freeze.
> **No person has played it from start to finish, and nobody has tried it with a real controller yet.** Keep more than one save, and [tell us](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/new/choose) what breaks.

## Android

<p align="center"><img src="docs/images/android-box.svg" alt="Playing on Android? Read this first: speed, settings, mods, languages" width="100%"></p>

> ### <img src="docs/images/button-cross.svg" width="26" alt=""> Speed: will it run on my phone?
>
> It needs **Android 8 or newer on a 64-bit ARM phone**, tablet or handheld. **The app is new.** Please tell us how yours does:
>
> | Device | What we know |
> |---|---|
> | **AYN Thor** (Snapdragon 8 Gen 2, Android 13) | A player has it running, at 4x |
> | **Yours** | [Tell us](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/new?template=device.yml): its name, your 3D sharpness, and if it is smooth |
>
> **Choppy music usually means the phone cannot keep up.** The sound runs dry when the game falls behind. The settings below make it easier for the phone, so try those first.
>
> ### <img src="docs/images/button-circle.svg" width="26" alt=""> Settings: what should I choose?
>
> Tap **…** at the top, then **Settings**. Start like this:
>
> | Setting | Slow or choppy | Runs well? Try |
> |---|---|---|
> | **3D sharpness** | Original | 2x, then 3x or 4x |
> | **Picture shape** | Original (4:3) | Wide (16:9) or wider |
> | **Smooth edges** | Off | On |
> | **Smooth motion** | Original (30) | Smooth (60) |
> | **Rewind** | Off | On |
>
> **Playing with a controller?** Page **Game**: **Touch buttons** Off takes them away for good, and **Straight into the game** skips the Companion.
>
> **Change one at a time**, and play a minute after each. Switch the phone's **power saving off**, and let a hot phone cool.
>
> ### <img src="docs/images/button-triangle.svg" width="26" alt=""> Mods: do they work on a phone?
>
> **They are in the app, the same ones as on a computer.**
>
> - **Built in, nothing to download:** [cheats](docs/CHEATS.md), the **Uncut** page, the [randomizer](docs/RANDOMIZER.md)
> - **From your own file:** whole hacks and fan translations (page **Hacks & languages**), [music](docs/MUSIC.md) and [picture packs](docs/PICTURES.md) (page **Packs**)
> - **Archipelago:** you can join a room. Making one needs a computer
> - **Not on phones:** HD pictures, sunlight and shadows, living grass and water, wind in the trees
>
> We don't host or link any hack. Choose the file you downloaded, and the app makes a changed copy. Your disc file stays as it is.
>
> ### <img src="docs/images/button-square.svg" width="26" alt=""> Languages: is mine in it?
>
> **The language comes from your own disc.** You need the disc as a `.chd` or its big `.bin`.
>
> | Language | How |
> |---|---|
> | **English** | American disc, SLUS-01324 |
> | **Japanese** | Japanese disc, SLPS-02728 |
> | **Any other** | A fan translation you have, made for the American disc. The German and the French one were tried on a computer |
> | European disc | Not yet |
>
> The menus we added are in English. There is **no download with the game in it**, and please don't ask for one.

<p align="center"><b><a href="https://github.com/rages4calm/BreathOfFire4PSXRecomp/releases/latest">Get the app (.apk)</a></b> · <a href="docs/ANDROID.md">Install, touch buttons and saves</a> · Still choppy, or a button that does nothing? In the app: <b>Tools</b>, <b>Problem report</b>, and <a href="https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/new/choose">send it to us</a></p>

## Is it supported?

| | Supported? | How |
|---|---|---|
| **Windows 10 and 11** (64-bit) | **Yes** | [Quick start](#quick-start) |
| **Linux** (64-bit), Steam Deck | **Yes, new: please test** | The programs start on six distributions in our tests. A first player had 0.1.0 running on a ROG Ally with SteamOS. Nobody has told us about a Steam Deck yet: [docs/LINUX.md](docs/LINUX.md) |
| **Android 8 or newer** (64-bit ARM) | **Runs; new, please tell us how** | [Speed, settings, mods, languages](#android) |
| **Mac** | **No** | |
| **Widescreen** 16:9, 21:9, 32:9, 48:9 | **Yes** | Page **Picture** |
| **What was cut from the English version** | **Yes, built in** | Three switches on the page **Uncut** |
| **Whole hacks** | **Yes** | Your own download, on **Hacks & languages**. Tried: Better Descriptions, Cancel Button is Circle, Identify |
| **Fan translations** | **Yes** | Added the same way. Tried: the German one and the French one (CRHack 1.0a). With any other, please [tell us](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/new?template=device.yml) how it went |
| **Randomizer, Archipelago** | **Yes, built in** | Their own pages. Nobody has played a whole seed or finished a room yet |
| **RetroAchievements** | **Built in, Casual only** | No real unlock has been earned with it yet |
| **Controllers** | **Should work** | Xbox, PlayStation and others: plug in and play, or change the buttons in the launcher. For an old or unusual USB joystick, the page **Controller** sets it up with you, button by button. Tried only with a simulated one so far |
| **Japanese disc** (SLPS-02728) | **Yes, new: please tell us how** | Choose it on the page **Disc**: [what works with it](#the-japanese-disc) |
| **European disc** | **No** | |
| **The Windows version from GOG or Steam** | **No** | This port needs the PlayStation disc |

### What works together

| | Original game | English hack | Translation |
|---|---|---|---|
| Widescreen, sharp 3D, smooth motion, free camera, save states, rewind | ✅ | ✅ | ✅ |
| Speed of text and battles, the page [Cheats](#cheats) | ✅ | ✅ | ✅ |
| Guide, mouse, HD pictures, music and picture packs, stats and timer | ✅ | ✅ | ✅ |
| Read aloud, captions, clear descriptions, the page **Uncut** | ✅ | ✅ | ❌ |
| Randomizer, Archipelago | ✅ | ❌ | ✅ |
| RetroAchievements | ✅ | ❌ | ❌ |

**Not together:** the randomizer and Archipelago, and achievements with either of them. **You don't have to remember this:** what does not fit
your choice is **greyed out and says why**. Each hack, translation, seed and room has saves of its own.

### What your computer needs

This is a PC game now, not an emulator with a disc in it. **With the original settings it runs on quite old computers too. Every extra is work the PlayStation never did**, so how many you can switch on depends on your processor and your graphics card, as with any PC game.

| Settings | Full speed, sound without gaps, on a processor up to |
|---|---|
| Original, as it starts | about **7 times slower** than ours |
| Wide picture, 2x, Smooth motion, Steady 3D, HD pictures, light, plants, grass and wind, all at once | about **4 times slower** than ours, **3 times** in the heaviest scenes |

Ours is a Core Ultra 7 265F with a GeForce RTX 5070. We slowed its processor down on purpose, at the Cliff, and in the light of Fou-Lu's first scene, the heaviest we know. With the original picture the game itself gets slower there, by a third; in a wide one it keeps its full pace, and that is more work. The graphics card was not slowed down, so an old one may reach its limit sooner.

| What costs the most | Works hardest |
|---|---|
| **Smooth motion** | Processor and graphics card: twice as many pictures |
| **Steady 3D** | Processor |
| **3D sharpness** from 4x up | Graphics card |
| **Sunlight and shadows**, **Living grass and water** | Graphics card |
| **HD pictures** | Graphics card and memory |

If it is not smooth, [start here](#getting-it-running).

### The Japanese disc

Choose a Japanese disc, SLPS-02728, on the page **Disc** and press **Play**: the Companion sees which game it is and starts the right program. The text is that disc's own, in Japanese. The picture options, sound,
loading, comfort, cheats, map, guide, timer, save states and the rest work as they do with the American disc. Its saves are kept apart, in `saves/japan`. Buttons are as on that disc: **circle** says yes and
**cross** goes back, and **Yes and back buttons** on the page **Game** changes that.

**Only with the American disc for now:** hacks and translations, the page **Uncut** (it puts back what the English version left out), randomizer, Archipelago, RetroAchievements, read aloud and clear descriptions. They need that disc's
English texts or numbers, so they are greyed out. The menus we added are in English.

## Quick start

1. Download `breathoffire4-x.y.z-windows-x64.zip` from the [**latest release**](https://github.com/rages4calm/BreathOfFire4PSXRecomp/releases/latest) and unzip it into a folder of its own, one you can
   write to (not Program Files).
2. Run **Breath of Fire IV Companion.exe**, choose your own **Breath of Fire IV** disc (American or Japanese) and press **Play**. The disc is a `.cue` file with its `.bin`
   files beside it, or a `.chd`. It is checked once and never changed.
3. In the game press **Esc** (on a controller the **guide button**, or **both sticks pressed in**). Try **Picture shape: 16:9**, **3D sharpness: 4x**, **Steady 3D** and
   **Smooth motion** first.

The Companion needs Microsoft's free [.NET 8 Desktop Runtime](https://dotnet.microsoft.com/download/dotnet/8.0) (x64); Windows offers the download if it is missing.
The game needs a graphics card with OpenGL 3.3. **No BIOS file is needed.**

Updates come from the Companion's **Updates** page and keep your saves and settings.

**Linux and Steam Deck:** open `BreathOfFire4-x.y.z-Linux-x64.AppImage`, or unzip `breathoffire4-x.y.z-linux-x64.zip`. Nothing else has to be installed.
The AppImage puts the game (about 260 MB) in a folder beside itself, so put it on the drive you want first, such as the SD card.
More in [docs/LINUX.md](docs/LINUX.md).

**Android:** open `breathoffire4-x.y.z-android-arm64.apk` on the phone or tablet, and choose your disc in the app. [What to know first](#android), and more in [docs/ANDROID.md](docs/ANDROID.md).

**RecompLauncher:** it opens the same **Breath of Fire IV Companion**, with the disc, the saves and the settings you already have there. Updates come through RecompLauncher then, which can be later than here.

## The original and this, at the same spot

<p align="center">
  <img src="docs/images/original-and-enhanced.jpg" alt="The same place twice: the original picture on the left, 16:9 with sharp 3D on the right" width="98%">
</p>
<p align="center">
  <img src="docs/images/new-graphics.jpg" alt="Two places, each twice: the original on the left, HD pictures, new trees and plants, sunlight and living grass on the right" width="98%">
  <br><b>With <a href="docs/HD.md">HD pictures</a> and the <a href="docs/GRAPHICS.md">new graphics</a>.</b> Each is a switch, and off until you turn it on. Windows and Linux.
</p>

At the sides you see more of the real map, never a stretched or mirrored one.

## The in-game menu: press Esc

Changes show at once. The menu has nearly everything the launcher has; choosing files and changing keys are in the launcher only.

<table>
  <tr>
    <td width="50%" align="center"><img src="docs/images/esc-picture.png" alt="In-game settings: Picture"><br><b>Picture</b></td>
    <td width="50%" align="center"><img src="docs/images/esc-comfort.png" alt="In-game settings: Comfort"><br><b>Comfort</b></td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="docs/images/esc-guide.png" alt="In-game settings: Guide"><br><b>Guide</b></td>
    <td width="50%" align="center"><img src="docs/images/esc-map.png" alt="In-game settings: Map"><br><b>Map</b></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/images/esc-saves.png" alt="In-game settings: Save states" width="50%"><br><b>Save states</b></td>
  </tr>
</table>

**[Every setting, its choices and what it does](docs/SETTINGS.md)**

## Features

| | |
|---|---|
| **Picture** | [Widescreen up to 48:9](#picture) · 3D up to 16x · steady 3D · smooth motion · free camera · see-through walls · old-screen looks · colour-blind filters |
| **Less waiting** | [Fast loading and short fades](#less-waiting), on from the start · battles and text at any speed · straight to the title |
| **Play** | [Always run](#play) · save anywhere · travel with Shift from the start · a bag that sorts itself · mouse |
| **Cheats** | [Nobody falls](#cheats) · endless AP · max stats · one-hit battles · items that stay · sure finds and thefts · any item or skill |
| **Saving and time** | [12 save states with pictures](#saving-and-time) · quick save · auto save when you leave · rewind · fast-forward · speedrun timer · lifetime numbers |
| **Help** | [A guide that reads your game](#help) and says what to do next · a map of every place you have seen · lessons without the walk · help with the small games · clear descriptions · enemy HP · chests left |
| **Uncut** | [Two cut scenes, Scias's skill Identify and the Dengeki Store](#uncut), in English |
| **New games** | [Whole hacks and translations](#new-ways-to-play) · randomizer · Archipelago multiworld |
| **Sound and reading** | [Music packs](#sound-and-reading) · jukebox with all 96 songs · text read aloud · large captions |
| **Services** | [RetroAchievements](docs/RETROACHIEVEMENTS.md) (Casual) · updates with one button · save backups · memory cards from emulators |

### Picture

- **Widescreen** in 16:9, 21:9, 32:9, 48:9 for three screens, or fitted to your window. Maps, battles and great spells fill the sides with real picture. Menus and movies keep their shape.
- **3D sharpness** from the original to 16x, **steady 3D** (no wobbling walls or people), **straight textures**, no dark dots along walls and cliffs, and **smooth edges**.
- **Smooth motion:** the game draws 30 pictures a second. This draws the ones in between, for 60. The game itself keeps its speed.
- **Free camera** on the right stick: turn and tilt the view as you walk. **See-through walls** fade where they hide you.
- **Looks:** curved television, arcade monitor, handheld, painted, scanlines, a soft glow, brightness and colour.
- **Comfort for the eyes:** less flashing, and filters for red-, green- and blue-blind players.

<p align="center">
  <img src="docs/images/ultrawide-forest.jpg" alt="A wood in 32:9, with HD pictures, new trees, sunlight and grass" width="98%">
</p>
<table>
  <tr>
    <td width="50%" align="center"><img src="docs/images/spell.jpg" alt="A great spell in 16:9"><br><b>Spells fill the whole width</b></td>
    <td width="50%" align="center"><img src="docs/images/camera.jpg" alt="A place seen from an angle the original does not have"><br><b>Free camera</b></td>
  </tr>
</table>
<p align="center">
  <img src="docs/images/looks.jpg" alt="The same place with no look, as on a curved television and as on a handheld" width="98%">
</p>

### Less waiting

The PlayStation read everything from a disc, bit by bit, behind a black picture. Here the start, doors, menus and battles come sooner and the fades are shorter, from the first start. A button also ends the messages after a battle and the night at an inn.

- **Loading** and **Transitions** on the page **Comfort** (**Esc**) bring the original waiting back, each on its own. Speech, movies and story scenes keep their own pace either way.
- **Opening: Skip** goes straight to the title.

### Play

- **Always run.** The original makes you hold the button. Twice as fast, if you like.
- **Text** fast or instant, **battles** 2x to 4x. The music keeps its speed.
- **Talks that go on by themselves,** if you just want to watch: **Auto-advance text**, 1 to 5 seconds after each page. Questions still wait for you.
- **Save anywhere** in the game's own menu, not only on the world map.
- **Shift from the start:** the game's own way to travel at once is taught late. Here it can be open from the beginning, for places you have been to.
- **Bag in order**, by who carries it and what is strongest.
- **Mouse:** point and click in the game's menus, shops and battles, hold to walk, turn the camera with the wheel. New, and tried only with a simulated mouse.
- **Yes and back buttons** can be cross and circle, or circle and cross, and the pictures in the game change with them.

### Cheats

All off as shipped, on the page **Cheats** in the launcher and in the in-game settings (**Esc**), and they can be switched at any time.

| I want to... | Setting |
|---|---|
| walk in peace | **Random battles:** None |
| level up faster, or get rich | **Experience** and **Zenny:** 2x to 16x |
| never lose a battle | **Party health:** Nobody falls |
| cast without counting | **AP:** Never runs out |
| hit as hard as can be | **Max stats:** On, or **Enemies:** Fall at one hit |
| keep my items, and find more | **Used items:** Stay in the bag. **What enemies leave behind:** Always |
| never miss with Steal or Pilfer | **Steal and Pilfer:** Always |
| let the dragons grow without practice | **Small games pay:** Always the most |
| have any item, weapon, armor, accessory or skill | **Add items and skills:** lists in the in-game settings |

While Party health, AP, Enemies, Max stats, Small games pay or Add items and skills is changed, achievements do not unlock. Anything changed on this page makes a speedrun practice.
**The whole list, with save states and the rest: [docs/CHEATS.md](docs/CHEATS.md)**

### Saving and time

- **Twelve save states** with pictures, anywhere, and a **quick save** beside them. The game's own saves on the memory card work as always and are the ones to keep for long.
- **Auto save** when you close the game, and straight back there at the next start, if you want it (off until you choose it).
- **Rewind** and **fast-forward** (1.5x to 5x).
- **Speedrun timer** with splits at every fight of the story, and **lifetime numbers** for each save ([docs/STATS.md](docs/STATS.md)).
- **Your saves are backed up** by the launcher before each session.

### Help

- **Guide** in the settings menu, off until you switch it on (page **Game**). It reads your own game: **what to do next** in the story, game points, dragons and masters, where they are and what they ask for, the 167 chests by place, and what can be lost for good at this point of the story.
- **Map** of every place you have seen, drawn from the game's own ground and houses and turned the way you look: where you stand, the ways out, chests and the hiding places you found. It fills in as you walk. Press **M**, or a stick of the controller if you choose one; it comes with the Guide.
- **Masters' lessons** from the Guide, once you have met the master and have what they ask for.
- **Chests left:** the game says how many are still shut when you walk into a place, or only where they go for good later.
- **Small games**, such as the crane, the raft or the tavern in Sarai: play them, be told how, or let five of them play themselves.
- **Enemy HP** as a bar or a number, and **descriptions** that tell what a weapon or a piece of armor keeps to itself.

<p align="center">
  <img src="docs/images/enemy-hp.jpg" alt="A battle where the enemy's HP shows as a number" width="80%">
</p>

### Uncut

Three things were taken out of the English version. Each comes back with its own switch on the page **Uncut**, in English and safe with old saves:

- **Cut scenes:** a joke at a guarded gate, and a killing in a castle late in the game.
- **Identify**, Scias's cut skill, which shows an enemy's HP, treasure and what hurts it.
- **The Dengeki Store** with its lottery, in a wood south-west of Mt. Glom.

### New ways to play

- **Whole hacks and fan translations** from your own download: `.xdelta`, `.ppf`, a `.zip` or `.7z` with one inside, or a disc you patched yourself. **Never patch your own disc file for
  this.** The launcher makes what it needs and your disc stays as it is.
- **Randomizer:** chests, hiding places, shops, what enemies leave behind, spells, lessons, enemy groups and music, each with its own switch. Nothing the story
  needs is ever moved, so every seed can be finished ([docs/RANDOMIZER.md](docs/RANDOMIZER.md)).
- **Archipelago:** play with friends across many games. The client is in the game and the launcher takes you into a room ([docs/ARCHIPELAGO.md](docs/ARCHIPELAGO.md)).

### New and sharper graphics

- **HD pictures** ([docs/HD.md](docs/HD.md)): people, monsters, bosses, dragons, places, faces, menus and letters with four times the detail. The Companion makes them once on your own graphics card. Off by default, for Windows and Linux.
- **New graphics** ([docs/GRAPHICS.md](docs/GRAPHICS.md)): sunlight with real shadows, grass that bends in the wind, moving water and swaying trees, for Windows and Linux. New trees and plants, made anew leaf by leaf, are for Android too. Each has its own switch, all off by default.

### Sound and reading

- **Music packs** ([docs/MUSIC.md](docs/MUSIC.md)) and **picture packs** ([docs/PICTURES.md](docs/PICTURES.md)) made by players. None is included.
- **Jukebox** with all 96 songs of the game, from your own disc.
- **Read aloud:** any voice installed in Windows reads conversations, battles and level-ups, with or without **large captions** ([docs/READ_ALOUD.md](docs/READ_ALOUD.md)).

## Controls

| Keyboard | PlayStation | On a map | In menus and battles |
|---|---|---|---|
| Arrow keys | Directions | Walk | Choose |
| X | Cross | Talk, look, enter a place | Yes |
| A | Triangle | The leader's own skill. On the world map: camp | Back |
| Z | Square | The game's menu | In battle: about the enemies |
| S | Circle | Hold to run | |
| Q / W | L1 / R1 | Turn the camera | R1 in battle: more commands |
| E / R | L2 / R2 | R2: another leader | |
| Right Shift | Select | On the world map: the map | In battle: help |
| Enter | Start | | |

These are the buttons as the game starts; its own settings can change them, and **Yes and back buttons** on the page **Game** too.

| Shortcut | Key | On a controller |
|---|---|---|
| **Settings** | **Esc** | **Guide button**, or **both sticks pressed in** |
| Save states | F7 | Select + R1 |
| Quick save / quick load | F5 / Shift+F5 | Choose your own |
| Fast-forward (hold) | Tab | Select + L1 |
| Rewind, when it is on | F8 | Select + right stick pressed in |
| Window or full screen | Alt+Enter | |
| Turn the view, with **Free camera** on | | Right stick |

All the shortcuts of a controller can be other buttons, or one stick pressed alone: page **Game** of the settings, where you press the button you want, or two together.
Keys and buttons can be changed in the Companion, on the pages **Keyboard** and **Controller**.
**Music and sound effects** each have their own volume, on the page **Sound**.

## The Companion launcher

**Breath of Fire IV Companion** checks your disc, changes every setting, sets keys and buttons, adds hacks, translations and packs, backs up saves and updates the game. It speaks **English** and **Brazilian Portuguese** (choose at the bottom left).

<table>
  <tr>
    <td width="50%" align="center"><img src="docs/images/launcher-play.png" alt="Companion: Play"><br><b>Play</b></td>
    <td width="50%" align="center"><img src="docs/images/launcher-picture.png" alt="Companion: Picture"><br><b>Picture</b></td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="docs/images/launcher-randomizer.png" alt="Companion: Randomizer"><br><b>Randomizer</b></td>
    <td width="50%" align="center"><img src="docs/images/launcher-comfort.png" alt="Companion: Comfort"><br><b>Comfort</b></td>
  </tr>
</table>

The logo and the picture of the dragon were made for this project: the letters are drawn by a script and the scene is modelled in Blender ([tools/make_art.py](tools/make_art.py), [tools/make_scene.py](tools/make_scene.py)). Nothing in them is from the game. The sounds of the launcher's menu are the game's own, read from your disc.

## FAQ

### Getting it running

**Which disc works?** The American version, SLUS-01324, and the Japanese one, SLPS-02728 ([exact numbers](#disc-identity)). A `.cue` with its `.bin` files, or a `.chd`. The launcher checks it and
says what is wrong with any other. Please don't ask where to find one.

**I only have an `.iso`, `.pbp`, `.ecm` or `.img`.** These don't work. Make a `.cue` and `.bin`, or a `.chd`, from your own disc.

**It says my disc is wrong, but it is the right version.** It may be patched or a bad copy. The launcher compares it with the known good one. For a hack, choose the
plain disc on the **Disc** page and add the hack on **Hacks & languages**.

**Can I use the version from GOG or Steam?** Not with this port, it is another program. Breath of Fire IV is on sale at [GOG](https://www.gog.com/) and Steam: if you like the game, please buy it.

**Do I need a BIOS?** No. A free replacement (OpenBIOS) is included.

**Is this an emulator?** Not in the usual sense. The game's code was translated to C and compiled into a normal program. A small part still runs in a built-in
interpreter, and the console's picture and sound chips are recreated in software.

**Why not just use an emulator?** Use one if you like it. This one is made for a single game and knows it: a map and a guide that read your game, a camera you can turn, battles and spells made for wide screens, a randomizer.

**Windows warns about an unknown publisher.** The programs are not signed. Compare the download with the `.sha256` file on the release page, then choose **More info**, **Run anyway**.

**My antivirus reports something.** The programs are new and not signed, and such programs are sometimes reported by mistake. The source is here, and every download has a `.sha256` file to compare with. Windows Defender found nothing in the downloads of 0.1.0. If your antivirus still complains and you are not sure, don't run it.

**The Companion does not start.** Install the .NET 8 **Desktop** Runtime, x64 ([link](https://dotnet.microsoft.com/download/dotnet/8.0)). And unzip the whole download first; it cannot run inside the zip.

**The picture stays white after the Capcom logo, or black after I name the hero.** Both were faults of 0.1.0. Update to 0.1.1 or newer; your saves and settings stay.

**The game does not start, or the window stays black.** Update your graphics driver; the game needs OpenGL 3.3. Then make a [problem report](#the-project).

**It runs slowly.** Turn off **Sunlight and shadows** and **Living grass and water** first, then lower **3D sharpness**, then turn off **Smooth motion** and **Steady 3D**. Set **Draw on a second core** (page **Display**) to **On**. More: [what your computer needs](#what-your-computer-needs). If that does not help, send a [problem report](#the-project): it says how fast the game ran and where it was slow.

**The sound crackles or drops out.** On **Automatic**, the **Sound delay** (page **Sound**) grows when that happens and stays so for the next start. If it still drops out, choose **180 ms**. If **Full screen** (page **Display**) is on **Exclusive**, try **Full screen** instead. If neither helps, see the answer before this one.

**Is there a version for Android, Mac or Steam Deck?** Android: yes, but it is new: [what to know first](#android). The Linux version is for the Steam Deck too, and nobody has tried it on one yet. There is none for Mac, iPhone or consoles.

**How do I update?** Companion, **Updates**. Or unzip the new version over the old one. Saves and settings stay. On Android, download the new APK from the [releases page](https://github.com/rages4calm/BreathOfFire4PSXRecomp/releases/latest) and install it over the old one.

**How do I remove it?** Delete the folder. The launcher keeps its own choices and your save backups in `%LOCALAPPDATA%\CompanionGames\breath-of-fire-4`.

### Saves

**Where are my saves?** In the `saves` folder beside the game: `card1.mcd` and `card2.mcd` are the two memory cards. With the Linux AppImage they are in the folder `Breath of Fire IV Recomp` beside the AppImage, and from RecompLauncher in its own data folder.

**Can I use my save from an emulator or a real memory card?** Yes. Companion, **Tools**, **Memory card 1: use a card file**. It takes `.mcr`, `.mcd`, `.mc`, `.srm`, `.gme` and `.vmp`. **Save
a copy** does the opposite. Save states from emulators don't work.

**Do my save states still work after an update?** Not always. An update can change how the game works inside, and then an old state does not load. The game's own saves always work, so make one before you update.

**I switched on the randomizer, a hack or a room, and my saves are gone.** They are safe. Each of these has saves of its own. Switch it off and yours are back.

### Playing

**Do I have to play with HD pictures, new trees or cheats?** No. Everything is off until you turn it on, each with its own switch, and one press brings the original back. The HD pictures and the new trees don't even exist until you make them on the page **Picture** of the Companion.

**Everything looks like the original. Where are the features?** All but the faster loading are off until you turn them on. Press **Esc**.

**How do I open the settings on a controller?** The guide button (Xbox or PS button), or both sticks pressed in.

**I walk without touching anything.** The stick of your controller is worn and no longer rests in the middle. Raise **Stick dead zone** on the page **Game** (**Esc**), or **Stick deadzone** on the page **Controller** of the Companion.

**My Steam Controller misses buttons, or a button opens a keyboard on the screen.** Steam is running and uses the controller at the same time. Either close Steam completely (right-click its icon beside the clock, **Exit Steam**), or add the Companion to Steam (in Steam: **Games**, **Add a Non-Steam Game to My Library**) and start it from there, so that Steam hands the buttons over properly.

**The buttons or sticks of my joystick are all mixed up.** In the Companion, page **Controller**, choose the joystick and start the guided setup. It asks for one button or direction at a time, and the game uses the result from its next start. On Windows and Linux.

**Can I turn off only the music, or only the sound effects?** Yes: **Music volume** and **Sound effects volume** on the page **Sound**, in the Companion or in the game (**Esc**).

**Are there cheats?** Yes, as settings on the page **Cheats**: [docs/CHEATS.md](docs/CHEATS.md).

**A setting is greyed out.** It needs another one first, or it does not go with something you switched on. The row says which.

**Can the randomizer lock me out of the ending?** No. Nothing the story needs is moved. A program checks it over thousands of seeds.

**Is there a better translation of the script?** Not in here. The original English is the default. You can add a fan translation you have.

**Can I play in another language?** With a fan translation made for the American disc, on the page **Hacks & languages**. Some of them, the Spanish one among them, come with a program that changes a disc in one file: Companion, **Tools**, **Copy your disc for a patch program** makes such a copy, so your own disc stays as it is.

**Can I play with my Japanese disc?** Yes, with SLPS-02728: [what works with it](#the-japanese-disc). The later Japanese edition, SLPM-87159, was never here to try. If you have it, please [tell us](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/11) what the launcher says.

**Can I play with my European disc?** Not yet: it is another build of the game.

**Do achievements work?** They are built in, in Casual mode, and were tested with a stand-in for the site only. Hardcore is not possible with save states and rewind. If one unlocks for you, please tell us.

### Picture and sound

**Why do menus and movies stay 4:3?** They were drawn for that shape. **Picture shape: Original, stretched** pulls everything to 16:9 if you like that better.

**In 32:9 or 48:9 a map ends in one colour at the side.** That is where the original map ends. There is nothing behind it on the disc.

**The characters still have big pixels.** They are pictures, not 3D. On Windows and Linux, make the [HD pictures](docs/HD.md) once: people, monsters and places get four times the detail. **Texture filter** only softens them, and a [picture pack](docs/PICTURES.md) can replace them.

**Smooth motion goes only to 60?** Yes, for now, also on faster screens.

**Does the game run too fast on my 144 Hz screen?** No. It keeps the console's speed on any screen.

**How do I add music?** Companion, **Packs**, **Add a pack**. How to make one is in [docs/MUSIC.md](docs/MUSIC.md).

### The project

**Is it finished?** No. This is the first public version. Everything on this page is in it, but no person has played it from start to finish.

**I found a bug.** Thank you! Companion, **Tools**, **Problem report** writes a text file with the game's log and your settings and opens it. Then [open an issue](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/new?template=bug.yml) and
put that file in. The form also asks for your version, your device and where you were: each of them is needed to find the fault. Folder names, room and slot names are taken out, and nothing is ever sent by itself. **Please never attach disc files.**

**I have an idea.** [Open an issue](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/new?template=idea.yml) or say it on Discord.

**Is it free?** Yes, always. The toolkit's licence allows no paid downloads. If someone asks you for money for it, it is not from us.

**Is it legal?** No file of the game is included. You bring your own disc.

**Was AI used?** Yes. The code, tools and documents were written with Claude. The [HD pictures](docs/HD.md), if you choose to make them, are enlarged by an AI upscaler on your own PC. The game's pictures, music and text are Capcom's originals, read from your own disc.

**Are there more of these?** Yes: [Breath of Fire](https://github.com/rages4calm/BreathOfFireSNESRecomp), [Breath of Fire II](https://github.com/rages4calm/BreathOfFire2SNESRecomp) and [Breath of Fire III](https://github.com/rages4calm/BreathOfFire3PSXRecomp).

## Disc identity

| | American | Japanese |
|---|---|---|
| Disc | Breath of Fire IV (USA), SLUS-01324 | Breath of Fire IV: Utsurowazaru Mono (Japan), SLPS-02728 |
| Publisher | Capcom | Capcom |
| Data track (Track 1) | 645066576 bytes | 654589824 bytes |
| CRC32 | `29d0f94c` | `33362413` |
| SHA-1 | `24be71b32aeb52a930bc08dccda5db61e904de8a` | `2c50bca24e0cf644e6dc4a30b2887b676bf16698` |
| SHA-256 | `c088a272db214ec274f68de45a2be1ff69796ef948d671240f3e35854bd8c0db` | `ab32c851cc068d828502876c5848b7bffb67f50e652497e4b37d1236c63e9995` |

## All documents

[Every setting](docs/SETTINGS.md) · [Cheats](docs/CHEATS.md) · [Linux](docs/LINUX.md) · [Android](docs/ANDROID.md) · [Randomizer](docs/RANDOMIZER.md) · [Archipelago](docs/ARCHIPELAGO.md) ·
[RetroAchievements](docs/RETROACHIEVEMENTS.md) · [Stats and timer](docs/STATS.md) · [Read aloud](docs/READ_ALOUD.md) · [New graphics](docs/GRAPHICS.md) · [HD pictures](docs/HD.md) · [Music packs](docs/MUSIC.md) · [Picture packs](docs/PICTURES.md) ·
[Changes in each version](CHANGELOG.md)

## Building (developers, Windows)

You need Git, Python 3.11 or newer, and the toolkit's [Windows compiler package](https://github.com/RetroPortingToolKit/RetroPorting-Toolchains/releases) with its `bin` folder on PATH.

```
git clone --recurse-submodules https://github.com/rages4calm/BreathOfFire4PSXRecomp.git
cd BreathOfFire4PSXRecomp
python tools/build.py --disc "path/to/Breath of Fire IV (USA).cue"
```

Your disc is only read, never copied or changed. No BIOS file is needed: the build uses the toolkit's free OpenBIOS. The game is written to `build/release`.

Most of the game's code is loaded from the disc while you play. `aot/overlays.json` lists where that code is, so the build can compile all of it ahead of time. `tools/make_code_map.py` writes that list from your disc.

`python tools/package.py` then makes the player zip in `dist`. It also builds the launcher, which needs the .NET 8 SDK and the [Companion Launcher](https://github.com/rages4calm/companion-launcher) packages (see [launcher/README.md](launcher/README.md)).

`python tools/build.py --linux --mode release` builds the Linux version on Windows; it also needs a Debian 11 sysroot (`LINUX_SYSROOT`), pkgconf and wayland-scanner, and `tools/package.py --linux` packs it. `--android` builds the [Android app](docs/ANDROID.md#building-it).

The published versions are trained (profile-guided optimization): `python tools/build.py --disc … --train` builds a version that counts what it does, `python tools/train.py --disc … --states FOLDER` lets it play your save states without a window, and `--profile build/train.profdata` makes the version that is fastest at just that.

[docs/FUNCTIONS.md](docs/FUNCTIONS.md) says which part of the game's code does what. [tools/robot](tools/robot/README.md) is the robot player that tests the port.

## Credits

- [psxrecomp](https://github.com/RetroPortingToolKit/psxrecomp) by mstan and contributors: the toolkit
- [bof4-recomp](https://github.com/plaught-armor/bof4-recomp) by plaught-armor: function names and documentation, used for facts only
- [bof4-notes](https://github.com/glitch-in-the-herring/bof4-notes) by glitch-in-the-herring: game formulas and file notes
- [Almar's Guides](https://almarsguides.com/) and [DEH Designs](http://www.dehdesigns.com/bof_iv/): where dragons and masters are found
- navarchos, Ratty and FlamePurge, whose hacks showed how the cut content can come back
- Naro, Ioev, navarchos and Twisted Phoenix, whose hacks and translation the launcher knows by name. None of them is included: you bring the file
- [rcheevos](https://github.com/RetroAchievements/rcheevos) by the RetroAchievements team: checking achievements
- [dr_libs](https://github.com/mackron/dr_libs) by David Reid and [stb_vorbis](https://github.com/nothings/stb) by Sean Barrett: reading the sound files of music packs
- [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) by Xintao Wang and others, with [ncnn](https://github.com/Tencent/ncnn) by Tencent: enlarging the pictures for HD pictures
- [Archipelago](https://archipelago.gg) and its contributors: the multiworld randomizer

Naming them does not mean they endorse this project. Breath of Fire IV is © Capcom. This project is not affiliated with or endorsed by Capcom.

## Community and contact

Discord: **chrono.trigger**

[**R.A.I.D. — Retro AI Development**](https://discord.gg/Ad9BwSzctP) · a Discord for AI-assisted retro reverse-engineering, decomp & recomp. I post my work there; join to discuss this project and the others.

[**Gaia Labs**](https://discord.gg/kmcDSSrYXD) · prefer games the old-fashioned way, with disassembly and ROM hacks? Check out my friends' Discord.

## License

This project's own source is under the license in `LICENSE`. The toolkit and other components have their own terms. None of them covers the game data, which is not distributed here.
