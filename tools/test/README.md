# Marking bugs while playing

For whoever tests the game. No release has this switched on, and nothing in the game or the launcher can switch it on.

It is on while a file `diagnostics/on.txt` is in the game's folder. Then these keys never reach the game:

| Key | What it does |
|---|---|
| **B** | Marks this moment: a save state, one from up to a minute earlier, a picture of the window and the 3 seconds before it. "MARK 3" shows for a moment and play goes on. Also works over the settings menu |
| **N** | Asks for a one-line note about the last mark |
| **,** | Copies a text about the last mark, ready to send |

Everything goes into `diagnostics`. A mark's pictures need OpenGL, the picture this port draws with.

| Script | What it does |
|---|---|
| `update_copy.py ZIP FOLDER` | Unpacks a release into a tester's own copy, with the marking on. Settings, saves and marks stay, the program before it is kept as `.bak` with its `.execution.json`. It stops if the game or the Companion is open |
| `check_playtest.py` | Tests all of this: hidden, silent, in about 20 seconds |

Marks and save states hold game data. Keep them out of this repository.

# Before every release

`start.py FOLDER DISC` starts the finished program from power-on the way a player does, hidden and silent: the opening has to play and a new
game has to reach its first place, as it comes, wide, with fast text and with the disc's own pace. `--every 0` (1, 2 ...) goes through all
options, eight at a time. Version 0.1.0 went out without this, and a new game stayed black.

`renderers.py --disc DISC --work FOLDER STATE ...` is for changes to the picture: it plays on from saved states twice, drawn by the graphics
card and by the exact renderer, and shows where they differ. The creature in the crater had wrong pictures up to version 0.2.0, and a robot
had walked past it many times: a game that can be played through is not yet a picture somebody has looked at.
