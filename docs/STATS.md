# Lifetime numbers and speedrun timer

Both are off by default, under Game in the launcher and in the settings menu (Esc). They only watch: nothing in the game changes.

## Lifetime numbers

The Stats page of the settings menu shows battles won, escaped and lost, enemies defeated, the biggest hits, knock-outs,
experience, zenny, steps, chests, nights, fish and time played. The left column is the save you are playing, the right one is
everything you ever played. "Enemies defeated" opens the list of which ones.

- The game itself counts battles, enemies defeated, chests, things found, nights, the biggest hit and the best combos, so for a
  save these are complete. Someone in the faerie village will read some of them to you.
- The other numbers of a save start at zero when you first turn this on, also in a save you already have. They are kept in 32
  bytes of the save that the game never uses. They follow it to other slots, and save states and rewinding keep them right. The
  save still works everywhere else.
- The numbers of everything are in `stats.json` beside the game, with a copy of the one before in `stats.json.bak`.

## Speedrun timer

- **Real time** is the clock on the wall. It goes on while the settings menu is open.
- **Game time** counts the console's own picture frames, 59.94 a second, waiting for the disc included. The settings menu does
  not count, and playing faster than normal does not help: the frames are the same.
- A run starts when a new game begins, or with "Any save", when a save is loaded. Loading a save during a run goes on with it.
- Loading a save state or rewinding makes a run practice. So does anything changed on the page Cheats, small games that play
  themselves, Shift from the start and lessons from the Guide. It still times, but sets no record.
- The built-in list is every fight of the story in any order, 31 of them, and "The end", when the credits begin. Which fights you
  meet depends on the ending, so some stay open.

### Your own splits

Turn the timer on once and look in the `speedrun` folder beside the game. Copy `splits.example.json` to `splits.json`, change it,
and choose "My own list". The run ends with the last split of the list. Events:

| Event | When |
| --- | --- |
| `boss:4` | this fight of the story is over and not lost (the numbers are in the example) |
| `map:48F` | a map is entered. 48F is where the credits run |
| `flag:1.9` | a step of the story is done: chapter and number |

With `"ordered": true`, a split reached before an earlier one is marked as out of order.

### Files

| File | What |
| --- | --- |
| `speedrun/current.json` | the run, written at every split: a stream overlay can read it |
| `speedrun/pb.json` | the best run and the shortest stretch to each split; `pb-own.json` is the same for your own list |
| `speedrun/pb-fast.json` | the same for runs with faster loading, transitions, battles or text. Such a run saves minutes, so it is never compared with one at the PlayStation's pace; `pb-own-fast.json` is the one for your own list |
