# Read aloud and captions

A voice of your computer can read the game's text: conversations, questions with their answers, shop talk, what happens in battle and
level-ups. Captions show the same text once more in large plain letters. Either works without the other. Both are off at first.

Rows: **Reading**, in the launcher and in the settings menu of the game (Esc). They apply at once.

| Setting | `bof4.ini`, `[voice]` |
|---|---|
| Read text aloud | `read` |
| Voice: every voice installed in Windows, old and new | `name` |
| Voice speed: slow, normal, fast, fastest | `speed` |
| Voice volume | `volume` |
| Captions | `captions` |

- A page is read when it opens, at any text speed. The next page cuts it off. The game never waits for the voice, except with **Auto-advance text** (page **Comfort**): then each page stays until it has been read.
- Captions stand at the top of the picture, or at the bottom while the game's own box is at the top. In a battle they are at the top, away from the health of your party.
- Buttons are read by their names, and follow your button layout.
- It reads the original English game and hacks in English. In a translation it is off, because its letters are not known to the reader.
- Lists in menus (items, skills, status) are not read.
- More voices: Windows settings, Time & language, Speech.
- Linux: the text goes to the desktop's own reader (speech-dispatcher, the `spd-say` command), which also chooses the voice. Without it nothing is read; captions work. Not tried on a real Linux desktop yet.

How it works: `src/bof4_voice.cpp`. Nothing in the game is changed.
