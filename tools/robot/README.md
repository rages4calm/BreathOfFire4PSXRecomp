# Robot player

Plays the game by itself, with no window and no sound, to test changes. It talks to the test build over the toolkit's
remote control and reads the game's own memory, so it knows where it is and what is happening.

    python tools/build.py --disc "YOUR DISC.cue" --mode debug
    python tools/robot/first_save.py --disc "YOUR DISC.cue" --work EMPTY_FOLDER

| File | What it does |
|---|---|
| `bof4.py` | The `Game` class: buttons, walking, talking, doors, the world map, fights, camping, saving, loading, pictures |
| `first_save.py` | Plays from power-on to the first save, closes the game, starts it again, loads and compares |
| `functions.py` | Plays short scenes and counts which of the game's functions run. The source of [docs/FUNCTIONS.md](../../docs/FUNCTIONS.md) |
| `boot.py` | Starts the game and takes a picture every so often |

Everything it writes (saves, states, pictures) goes into the work folder you give it. Keep that outside this
repository.
