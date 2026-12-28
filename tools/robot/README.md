# Robot player

Plays the game by itself, with no window and no sound, to test changes. It talks to the test build over the toolkit's
remote control and reads the game's own memory, so it knows where it is and what is happening.

    python tools/build.py --disc "YOUR DISC.cue" --mode debug
    python tools/robot/first_save.py --disc "YOUR DISC.cue" --work EMPTY_FOLDER

| File | What it does |
|---|---|
| `bof4.py` | The `Game` class: buttons, walking, talking, doors, the world map, fights, camping, saving, loading, pictures |
| `first_save.py` | Plays from power-on to the first save, closes the game, starts it again, loads and compares |
| `explore.py` | Plays on from a saved state without being told how: talks to everyone, looks everywhere, takes every way out, and saves a state whenever the story moves |
| `story.json` | The steps of the story in their order, found by `explore.py`, with a hint for each. `tools/gen_guide.py` makes the page Guide's "What to do next" from it |
| `ground.py` | Where one can walk: the game's own rules for a step, stairs, ledges and stepping stones |
| `minigames.py` | The games within the game |
| `mips.py` | Runs one of the game's functions on a copy of its memory, to ask it things such as how high the ground is |
| `functions.py` | Plays short scenes and counts which of the game's functions run. The source of [docs/FUNCTIONS.md](../../docs/FUNCTIONS.md) |
| `menu.py` | Opens the settings menu with keys, checks that nothing in it overlaps at any size of window, and that a changed option is written to its file |
| `options.py` | Starts the game once for each choice of each picture option in the same scene and compares: does it do something, and is "off" exactly the original? |
| `comfort.py` | Random battles, experience and money: every setting of these options against the same moment as shipped |
| `eyes.py` | Watches the game move: walks about in every saved state and holds each picture against the one before and after it. Finds what flickers, tears or jerks, which no still picture shows |
| `wide.py` | Plays the same steps in the original picture and in a wide one and compares the middle, which has to be the same. Finds what is missing, black or in the wrong place |
| `spells.py` | Casts every great spell in a wide picture and finds what comes and goes at the sides |
| `scenes.py` | Plays the story's scenes twice with the same buttons, drawn by the graphics card and by the exact renderer, and shows where the two pictures differ |
| `sweep.py` | From every saved state: talks to everyone, takes every way out, and does it again with nearly every option switched on. Finds what freezes |
| `auto_save.py` | Closes the game by its window and starts it again: is it the same moment, and does a changed memory card or a broken file start normally? |
| `tour.py` | Visits every map of the disc and takes a picture, to see that a picture option works everywhere |
| `atlas.py` | Reads from the disc which map leads where |
| `chests.py` | Reads every chest from the disc: number, place, contents. Checks the list in the Guide |
| `new_game.py` | Plays a new game from power-on to where one can walk, with any settings, and says where it stops if it does |
| `boot.py` | Starts the game and takes a picture every so often |

`explore.py` knows no walkthrough. It has general rules instead: what it has not seen yet comes first, then things that
answered differently last time, then walking at walls, people and lifts from every side. When it is stuck it says so and
saves a state.

`explore.py --cheat` keeps the party healthy and leaves ordinary enemies one hit from defeat. That is for getting
through the story to look for freezes; it says nothing about whether a fight can be won.

Everything it writes (saves, states, pictures) goes into the work folder you give it. Keep that outside this
repository.
