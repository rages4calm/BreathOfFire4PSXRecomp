# Randomizer

Turn it on in the Companion on the **Randomizer** page, or in the game's Esc menu on the page of the same name. It takes effect
at the next start of the game, as a new game.

| Row | What it does | At first |
|---|---|---|
| Randomizer | everything below, as a game of its own | off |
| Seed | any text, up to 64 characters; empty: the game makes one up and writes it down | empty |
| Chests | what lies in the 167 chests | on |
| Hiding places | what lies in the 39 places to search: barrels, cupboards, corners | on |
| Shops | what is on sale; a weapon shop still sells weapons, and each thing keeps its price | off |
| What enemies leave behind | every kind of enemy leaves other things | off |
| Spells learned by level | your friends learn each other's spells, healing in place of healing | off |
| What masters teach | the 39 lessons change places | off |
| Who fights together | the enemies of a place stand together in other groups | off |
| Music of places | towns, dungeons and the world map play each other's songs | off |
| Spoiler file | writes `spoiler.txt` into the save folder of the seed | off |

## The story can always be finished

Nothing the story needs is ever moved:

- **Story items** are handed over in scenes. None of them lies in a chest or a hiding place; the tables of every map on the disc
  were read to make sure.
- **Dragons** stay where they are. Several come with the story, and some ask for things done elsewhere first.
- **What a character can do from the start** stays, and so do the few skills that belong to one character alone.
- **Meat, straw and scrap** stay with the enemies who have them, because people in the game ask for them.
- **Bosses and the groups of a scene** stay as they are. No enemy leaves its place, so its strength stays fair.
- **Three shops with rare goods** stay.
- **What a master asks for** stays. Only the lessons change, and the Guide in the Esc menu shows the ones of your seed.

Nothing is lost either: what is shuffled is dealt out again, so every single thing is still somewhere in the game.
`tools/rando/check.py` deals thousands of seeds with the tables of your own disc and checks each of these rules.

## Same seed, same game

The same seed with the same choices is the same game on every PC, so friends can play one side by side. The Esc menu shows the seed.

Each seed has its own folder, `saves/rando/<number>/`, with its memory cards and `seed.txt`, which holds everything that was
shuffled. The next start reads that file instead of shuffling again, so an update never touches a game that has begun. Your
normal saves are not used and not changed: turn the randomizer off and they are back.

If the game cannot switch to the right save folder, for instance because `settings.toml` is locked, it closes and says why. It
does not go on with the wrong saves.

## With other options

- **Achievements** are off while it is on.
- **Hacks:** it does not run together with one, and says so. Translations are fine.
- The other options are meant to go together with it: they change how the game plays, not what your seed deals out. Not every
  combination was tried.

## What was tried

A robot opened chests and hiding places, looked at what a shop sells, won fights, gained levels, looked at the masters and walked through doors
with every row switched on, and each time compared the game with the seed. No person has played a whole shuffled game yet.
