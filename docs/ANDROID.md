# Android

The same game and the same Companion, as an app. You need your own **Breath of Fire IV** PlayStation disc, American or Japanese, as a file, as on Windows. Nothing of the game is included.

**This app is new.** Players have it running on real devices, one of them an AYN Thor. Tell us how yours does: [say how it went](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/new?template=device.yml), with the name of the phone.

1. Copy your disc to the phone or tablet: a `.chd`, or the big `.bin` file (Track 1).
2. Download `breathoffire4-x.y.z-android-arm64.apk` there and open it. Android asks once to allow installing from your browser or file manager. It needs a 64-bit ARM device with Android 8 or newer and OpenGL ES 3.0.
3. Open **Breath of Fire IV**, choose your disc and wait for the check. The app keeps a copy of its own (about 650 MB).
4. Press **Play**.

## Touch controls

The buttons say what they do and change with the situation.

| Where | What is there |
| --- | --- |
| Walking | **Talk**, **Run**, **Menu**, **Skill**, two arrows that turn the camera, **Leader**. Where the party is split in two, **Group** hands over to the others. |
| World map | **Enter**, **Run**, **Menu**, **Camp**, **Map**. With the big map open: **Search**, **List**, **Faster**, **Back**. |
| Battle | **Select**, **Back**, **Enemies**, **Help**, and **More** for the second page of commands: tap it and choose, or hold it. |
| Text | **OK**, **Back**, fast-forward |
| Opening, title, small games | every button, with the PlayStation's own signs |

The **…** button opens the pause panel: settings, save states, rewind, START and SELECT, **Touch controls** (size, visibility, vibration, labels, left-handed, high contrast) and **Move buttons**, where you drag each button where you want it, make it bigger or hide it.
**Settings** there is the same menu as Esc on a computer. Tap a line to read about it, tap its value to change it, and slide the list for more.

Tap the picture to use the game's own menus, to talk to someone or to walk there. It can be switched off under **Touch controls**.

With a controller connected, the buttons on the screen go away when you use it. Touch the screen to bring them back.

**No buttons at all:** Companion or the game's **Settings**, page **Game**, **Touch buttons**: Off. A touch then does nothing, except in the settings. Android's back button or back swipe opens those at any time.

**Straight into the game:** the same page, **Straight into the game**: On. Opening the app then starts the game at once. When you leave the game, the Companion is there with everything else.

**Something is wrong?** Companion, **Tools**, **Problem report**, and send the text to us.

## If it is slow

- **3D sharpness** (Picture) is what costs most. Try **2x** or **Original** first, and switch **Smooth edges** off.
- Switch your phone's **power saving** off, and let a hot phone cool.
- **Smooth motion** and **Rewind** cost speed on older phones. Both are off as shipped.
- Choppy music usually means the phone cannot keep up, so the same steps help.
- **Draw on a second core** (Display) helps a lot: on an Ayn Thor (Snapdragon 8 Gen 2) it ended the stutter in the opening and when a dragon appears ([#14](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/14)). **Automatic** switches it on by itself, from the next start after the game was slow. You need not wait for that: choose **On** and start the game again. If the picture is wrong, choose **Off** in the Companion.
- **3D sharpness** of 2x or 3x is plenty on a screen of that size. The player with the Ayn Thor would not go over 4x.

Still slow? Play for a few minutes where it is slow, close the game, then Companion, **Tools**, **Problem report**. It says how fast the game ran, how hot the phone was and how much memory was free. You choose who gets it.

## Saves

The game saves on its memory cards, as on Windows. Going to the home screen pauses the game.

**Uninstalling the app deletes its saves.** On the Companion's **Saves** page, *Save a copy elsewhere…* first; *Add a backup from a file…* brings them back. A newer APK over the old one keeps saves and settings.

## What is different from Windows

Not there: window and mouse settings, keyboard keys and choosing the reading voice. Everything else has its row; how much of it a phone can carry depends on the phone.

## Building it

With the Android SDK, its NDK 28, a JDK 21 and the .NET 10 SDK with its Android workload:

```
python tools/build.py --disc "path/to/Breath of Fire IV (USA).cue" --mode release --android
python tools/package_android.py
```

`tools/package_android.py` says where it looks for them and how to sign.
