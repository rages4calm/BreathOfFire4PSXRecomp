# Function map

Where things happen in Breath of Fire IV (USA, SLUS-01324). For developers.

**How sure is this?** Every function below was seen running in the game, in the scenes it should run in and with the
rest of the game standing still or doing something else for comparison. `tools/robot/functions.py` plays those scenes
and counts calls, so anyone can check it again. Most names and first descriptions come from the documentation of
[bof4-recomp](https://github.com/plaught-armor/bof4-recomp) by plaught-armor (facts only, no code or text). Entries
marked **(ours)** were found here.

**Code that moves.** Only the program below `0x80180000` is always in memory. The rest is loaded from the disc when it
is needed, and different code can sit at the same address: `0x801AA000` holds the battle in a battle and the menus in
a menu. An address above `0x80180000` means nothing without its scene.

## The main loop

The game thinks once every two frames. One loop around `0x8018F42C` calls the function of the current game mode
(u16 at `0x80114850`) from the table at `0x80199CD0`:

| Mode | Function | What |
|---|---|---|
| 0 | `8018DC58` | the game begins: runs once after a save is loaded. The title screen itself runs outside this loop **(ours)** |
| 1 | `8018DE00` | set up a map: runs once after every map change |
| 2 | `8018E068` | the field and the world map |
| 3 | `8018E45C` | the main menu **(ours)** |
| 4 | `8018E7C4` | a message box is open **(ours)** |
| 5 | `8018E880` | battle **(ours)** |
| 6 | `8018EC24` | the camera is turning |
| 7 | `8018EF48` | a full-screen shop-type screen: skills and masters in the tent **(ours)** |
| 8 | `8018EFA8` | resting and saving **(ours)** |
| 9 | `801BE694` | not seen yet |
| 10 | `8018F0F0` | a Manillo shop: fish for goods, and the stamp card **(ours)** |

| Function | What |
|---|---|
| `801396C8` | the main loop's own turn: waits for the picture (`80116B1C` screen blanks, 2 of 60 in a second), shows it, draws a random number, reads the controller, runs the tasks, counts the tick **(ours)** |
| `80139BA8` | end of a frame: puts the drawing layers in order |
| `801617B4`, `8016192C` | the library's VSync, and the loop inside it that waits for the next frame **(ours)** |
| `8016F384` | next random number. The main loop asks for one every tick, so one tick more or less changes everything random after it |
| `8013B6F4` | load a file from the disc, by number |
| `8013B86C`, `8013C3E8` | a sector is there: put it on the queue; once a tick: take everything off the queue. It has 24 places; when it is full, or a sector is bad, the file is loaded again from its start **(ours)** |
| `8013C608` | in the second of these: sounds could not be read, or no sector came for 300 ticks: the file starts over as well. `8011C9AA` says why: 98 the body of a sound set, 99 its head. The game remembers one head only (`8011C9CC`, a word for each place of the queue, -1: a new set begins), so a file with two sets, such as 573, the start of a new game, must not come faster than it is read |
| `801CCEA0`, `801CCFE0` | in the opening's own code: wait for a movie's first picture; the next one. Both ask the drive how it is (command 1) for every picture, and the library wipes the drive's last word away before it asks (`80164384`). `801CD458` takes a picture's sectors from the ring, `801CF280` and on are the player's state **(ours)** |
| `8018DE00`, `8018E068` | a map is there: fade in; doors, the menu and the way back: the music fades out over 16 ticks (`80116BD4`), the picture goes dark, then the map is loaded **(ours)** |
| `8013EA54`, `8013F2D4` | play a sound, stop a sound |
| `8013B2C4`, `8013AFA4` | reads the controllers; what one of them sent, a 0 for every pressed button. The result is at `80116D36`, held, and `80116D3A`, just pressed **(ours)** |
| `8018F150` | one step of the play time (`8011AD90`), and of the time left where there is a limit **(ours)** |
| `8013A4AC` | a task gives way until the next tick **(ours)** |
| `8018F474`, `8018F524`, `8018F880` | fade: draw it, one step of it, the menu's own |

## Field

| Function | What | Seen in |
|---|---|---|
| `801D10E0` | standing: reads the arrows and starts a step | still, walk |
| `801D9948` | turns the pressed arrow into a map direction, using the camera's angle | walk |
| `801D930C` | is the dash button held? No where dashing is forbidden: flag 0x400 at `801172AA`, or a cell of kind 2 or 3 unless flag 0x80 is set. The button is in `80116D8C`, what the walker holds in its object at +0xE6 **(ours)** | walk |
| `801D60F8` | may the party step from this cell to that one? | walk |
| `80153A3C` | the cell next to this one, in a direction | walk |
| `801D1B30` | moves the party along during a step | walk |
| `801541CC` | stops the movement | walk |
| `801D5828` | does this step lead out of the map? | walk, world |
| `801CFE5C`, `801CF598` | leave for another map: tell the story code, then ask for the map | door |
| `801D728C` | counts steps down to a random battle | walk, world |
| `801D7024`, `801D6EF0` | choose the next number of steps; which enemies live here | battle, door |
| `801D91F0` | what kind of place this is (world map, saving allowed) | all |
| `8014A8A0`, `8014A9CC` | height of the ground under a point | walk |
| `801537F0`, `801497A0`, `80149764`, `80149728` | look up one cell's kind; the tables behind it | walk |
| `801DFDBC`, `801DFDE8` | put a map's people in place | door |
| `801DA4B0` | one tick of everybody's scripts, walking and animation | still |
| `801CDBDC` | the others fade in as they step off the leader | door |
| `801CE370` | the compass: +0xC, +0x10 where it is drawn; it slides up and down by itself | still |
| `801D5C74`, `801D5FEC`, `801D5E60` | the three tests behind a step: may these kinds of ground touch, is the height difference small enough, does a diagonal clear both corners | talk, door |
| `801538C4` | change one cell's kind while the game runs | handle only |
| `801CD2F8`, `801CD438` | ledges to jump from: puts the ones near the party in place; the jump **(ours)** | jump |

### What the party is doing **(ours)**

Each party member on the map has a byte at +4 that says what it is doing; `801D4130` calls the function for it from
the table at `0x801E327C`. The byte at +5, and for some the one at +6, picks the step within it from a table of its own.

| +4 | Function | What | Steps |
|---|---|---|---|
| 0 | `801D0EDC` | being put on the map | |
| 1 | `801D1E54` | standing and walking | table `0x801E3160`: `801D10E0` standing, `801D1298`, `801D1B30` a step |
| 2 | `801D2090` | led by the story, or on a jump | table `0x801E316C`: `801D7CBC` walks where a script sends it, `801D8424` jumps from ledge to ledge, `801D891C` hops down a drop, `801D8C0C`, `801D8C48`, `801D8EA4`, `801D8FAC` not seen yet |
| 3 | `801D20CC` | waits while the camera turns | |
| 4 | `801D2770` | someone else comes to the front (L2, R2) | table `0x801E3188`: `801D2150` they gather, `801D22CC` spin, `801D23E0` change places, `801D2574` spin back. `801D6914` swaps the two |
| 5 | `801D2828` | talks | |
| 6 | `801D2864` | uses its own skill (TRIANGLE) | table `0x801E31A0`, by who leads |
| 7 | `801D2D08` | looks at something | table `0x801E31F0`; `801D28A4` finds out what kind of thing it is |
| 9 | `801D388C` | climbs a ladder | table `0x801E3264`: `801D3330` on to it, `801D33F0` waits for UP or DOWN, `801D36DC` one rung |
| 10 | `801D38C8` | stands still under a menu | |

Action 14 is a walk along a line instead of over cells: RIGHT and LEFT go along the stair outside the Tower of Wind
(map `0452`), UP goes in at a door. The flag for an open menu is set all the while **(ours)**.

A gondola is a person in the map's list who never talks. The party boards it by walking at it from the one side that
is open, not from the edge of the platform in front of it **(ours)**.

The wagons at the checkpoint before Shikk are people of kind 128 as well, run by the map's own functions: `801F0D78` and
`801F0A78` see whether one may roll (one goes north and south only, one east and west only, two have wedges under the wheels),
`801F08C8` moves the ground under it. A jump off the edge of the house's roof goes from wagon to wagon, four cells at a time
at x 22: rows 30, 26, 22 and then the top of the gate. `801F1198` looks after each hop whether a wagon stands there, and
picks the next script or the one that falls down **(ours)**.

Every cell the leader enters, `801D728C` takes one off the steps left to the next random battle **(ours)**.

A jump, `801D7F8C` to `801D8324`, always goes three cells the way the ledge points, and goes on for three more from a
stepping stone (ground `0xE4`). `80153958` tells whether it ends on another storey. The step on to a ledge with the
direction held is what starts it.

Ryu's skill is a swing of his sword: `801EE954`, and `801EE804` finds what it hits **(ours)**.

Cray's skill, `801EFC84`, has two parts: the press takes hold (`801EF610`), and he pushes for as long as the button stays
down, or the direction (`801EF738`). It is also what pushes a barrel: `801DB9D8` is the barrel rolling, `801DBED8` its stop.
A snowball on Ice Peak is the same thing, only it rolls on by itself, three cells on level ground and further downhill, and
fills the crack it falls into **(ours)**.
With two groups on one map, SELECT hands over to the other; the one that waits is kept at `0x8011B898`.

Who walks in front is kept at `0x8011AD88`: three in front, then the back row, as numbers of characters: 0 Ryu, 1 Nina, 2 Cray,
3 Scias, 4 Ursula, 5 Ershin, 6 Fou-Lu; `FF` is an empty place. Change in the menu swaps two of them. L2 and R2 only turn round
the three in front **(ours)**.

## People and their scripts

| Function | What | Seen in |
|---|---|---|
| `801DC798` | runs an object's script, one command after the other | talk, broker |
| `801E1288` | a script's question: is this part of the story done, which section is this, who leads? | contest, meeting |
| `80191828`, `801917D4` | read a story flag; set one | contest, handle |
| `801D0C04`, `801D09C8` | CROSS on the map: looks one cell ahead, then to either side by one and two eighths of a turn; whoever is less than a cell from there is talked to. While walking this happens only on the tick a cell is reached **(ours)** | tag, thief |
| `80153690`, `80153740`, `801535D8` | is someone in the way of this step: people; the party; do these two boxes touch **(ours)** | tag, thief |
| `801DAC08`, `801DAAC0` | talking to whoever the leader faces; a talk that starts a script instead of a text | contest, shop |
| `801E1610`, `801E0854`, `801E0944`, `801E0598` | put one more person on the map: a free slot, the kinds of people, the first values | contest |
| `801DB45C`, `801DB2C8` | wandering about: when to take a step, the step | broker, shop |
| `80152BB4` | next picture of a person's animation | all |
| `80191958` | is the leader inside this rectangle of cells? | dig, contest |
| `80194AE8` | put an item in the bag: kind, number, how many | dig, battle |

A map's data (`[80116BE8]`) starts with a list of pointers. Known so far: +0x00 exits, +0x08 and +0x0C people and
things, +0x10 who and what is there (below), +0x14 things to look at, +0x1C groups of enemies, +0x20 texts of scripts, +0x24 the map's own functions,
+0x28 its function for every arrival, +0x2C where which enemies live, +0x38 ledges **(+0x14, +0x2C and +0x38 ours)**.

### The commands of a script **(ours)**

`801DC798` reads them from the object's pointer at +0xB0: one byte says what to do, the bytes behind it how. Below 0xC0
the table at `0x801CC8CC` has the function, from 0xC0 on the one at `0x801CCB54`. A scene is several objects running
their scripts at once; they wait for each other through one shared step number.

| Byte | Length | What |
|---|---|---|
| `0D` | 3 | says this text of the map |
| `46`, `0C` | 1 | waits for the text to be read |
| `17`, `19 n`, `18 n` | 1, 2, 2 | the step number (`8011B7A4`): one more; set it; wait until it is exactly n |
| `16 n n` | 3 | waits until the camera's way (command `03`) has exactly n steps left (`8011A92A`) |
| `C0 n`, `C5 n n`, `C1`, `C2`, `C3` | 2, 3, 1, 1, 1 | waits so many ticks; one; seven; fifteen |
| `0E n` | 2 | goes on n bytes from here |
| `38` ... `3A n`; `38` ... `3B` | 1, 2, 1 | does this n times; for ever |
| `39 n n` | 3 | jumps so many times |
| `08`, `09` | 3 | this movement of the body |
| `0F n` | 2 | calls function n of the map's own list |
| `D0` to `D5`, `D6` | 3, 6 | turns to face something |
| `03` | 15 | the camera goes there: place, angles, how near, in how many steps (`801E16D0` moves it) |
| `11`, `20` to `23`, `2D` | 7, 1 or 2, 10 | walks |
| `40 n n` | 3 | plays this sound |
| `5B`, `47` | 9 | goes to another map; asks for it to be loaded |
| `89` | 2 | goes to the world map |
| `49 n` | 2 | the party plays part n of the scene (`801D65B0`): who runs which script is in list n at header +0x08 |
| `70`, `92` | 2 | goes on with another script of the map (header +0x20, +0x0C) |
| `3D a b` | 3 | sets story bit a.b |
| `F3 0E a b`, `F0 0E a b` | 4 | what follows is only for as long as story bit a.b is not set; once it is. Then `FC`: otherwise, `FD`: end |
| `F0 0A n` | 3 | only when character n leads |
| `02`, `C4`, `C6` to `CF` | 1 | the object is gone; the script ends |

The step number is compared for equality (`801DCEBC`). Whoever comes to an `18 n` after somebody else has counted on from n waits for ever. In the game
as sold the people who talk take long enough; with faster text they don't, so then `src/bof4_comfort.cpp` lets a script go on that came late.

How fast somebody goes is their +0x4F: `80174954` has the ticks for a square, 32, 16, 8 (3: walks), 4 (4: runs) and 2 (5: catches up). `801D930C` says
whether a step is a run; bit 3 of +0xD4 makes that run a 5 **(ours)**.

To see a scene without playing up to it, go to its map and give the command that starts it, `49 n` or the map's own `0F n`:
write it to free memory, for example `0x801F8200`, and point the script of any person there to it.

In a text, `09 n k` prints the name of item n of kind k (0 plain items, 1 weapons, 5 key items), `04 n` that of a character,
and `17 f c` opens the box with face f of the map in colours c.

### Pictures **(ours)**

A map's colours stay at `0x80036400`, sixteen to a set, those of the faces at `0x80037C00`. What is on screen is the copy
0x4000 further on, which is also the one that fades. The faces are at 962, 256 in video memory, ten steps wide and 48 high,
six to a row. `8016BBBC` puts a picture in video memory: where (x, y, width, height, two bytes each), and the picture.

### Ways out **(ours)**

A way out is 12 bytes in the map's list: the map and the section it leads to, flags, the first cell, where one arrives, how
many cells, and which way one faces then. Bit 0 of the flags: the cells run along z, not x. Bit 7: only for one floor, which
is bits 4 to 6. So two ways out can share a cell, one above the other.

### Who is on a map, and the chests **(ours)**

`801DFDE8` walks the list at +0x10 when a map is entered and puts people (`801E0854`), helpers and chests (`801E09B4`) in
place. The first byte says what a record is: below 0x16 someone or something, its length in the table at `801E3408`. From
0xF0 on it is a question or a bracket: `F0` if, `F1` a or b, `F2` a or not b, `F3` not a, `F4` not a or not b, `F5` not a or
b, `FC` else, `FD` end; `F8` which of these, `F9` this one, `FA` any other, `FB` leave, `FE` end; `FF` the end of the list.
`801E1288` answers a question: 7 the section, 14 a story bit (two bytes), 4 the island the party went ashore on, 15 to 19 an
item in the bag. The other lengths are in `tools/robot/chests.py`.

A chest is record 9, ten bytes: number, floor, x, z, direction, kind (0 item, 1 weapon, 2 armor, 3 accessory, 255 money),
which one, how many, look (0 a chest, 2 a bag; a chest stays when it is open, a bag is gone). Money is which one and how many
together. On the map it is a person of type 9 with the number at +8 and the contents from +9. `801D3944` opens it: it sets bit
number of `8011B63C` and adds one to `8011B688`. There are 167 with a number of their own, between 0 and 171; 255 is one that
has none. Some stand on two maps, before and after something has happened there; they share the number and hold the same.

A map's lists begin with the ways out (+0x00 of its header) and the hiding places (+0x14), one list for each section. A hiding
place is a record of eight bytes: x, z, direction and length of the edge, kind (0 to 3, or money together with the next byte),
which one, number, and how many in the low half of the last byte. The high half of that byte says what it is: 0 a thing, 0x10
money, from 0x20 on a text or a script. `801D29F8` finds it and `801D2BF4` gives it, and sets bit number of `8011B65C`. There
are 39.

### Snakes, beams and logs **(ours)**

In Ahm Fen (maps `042D`, `042E`) the snakes are things of kind 27 that lie across the mud. One can walk over them until
they move on; while one moves, bit 0x40 of `801172AA` stops the party. The walls of light on map `0430` throw the party
back to where the room begins. The logs before the Oracle of Wind's house (map `040A`) are things of kind 6, two for each
log. A log goes two cells at a time, only across its grain, until it meets the bank or another log.

### The Tower of Wind **(ours)**

Map `0453` is one shaft with ledges on two sides. Byte `801F34E8` is 1 while the wind blows, about three seconds on and three
off. Whoever steps off a ledge with the wind lands one floor higher on the other side; without it, lower. While they fly,
`8011B7B2` is 15. The ledges are in lists of 12 bytes for each section, a rectangle, a height and a floor: where one stands
(`801F33F8`, `801F344C`, `801F34AC`) and the first cell in the air (`801F332C`, `801F3380`, `801F33E0`). Section 7 is the way
from one part of the tower to the next. The story goes on at the end of the windmill's south sail (map `1018`), where three
Grunts wait.

### The lava in Mt. Glom **(ours)**

In `AREAD036`, map 0x424, five rocks float in the lava. They have two layouts and change from one to the other in every random
battle; the one at 16, 21 also rises then, with the party if it stands there, and that is the way up.

### The sandflier **(ours)**

Map `0824` is the ride through the desert. CIRCLE goes, CROSS brakes, left and right steer. The sandflier is at `80119394`
(x) and `8011939C` (z), 0x10000 for a step; its heading is `801193CA`, of 0x1000, 0 to the south and 0x400 to the east; its
speed is at `801F7BE4` (x) and +8 (z). `801F2080` moves it, `801F24D0` looks where it hit a wall. There are four ways, the
one in use is `801F7C1C`, and each is a map of 22 x 22 bytes behind the table `801F745C`: 0 is open sand, 0x38 rock, the
rest are pieces with walls, 16 steps wide. The little map on the screen shows the same with a dot for every 4 steps.
`801F5E8C` gives the points.

### The contest on the mast **(ours)**

Map `081F`, on the ship. `801F93A8` runs it; the clock is `801FD012` (30 for a second), the points `801FD014`, and `801FD020`
and `801FD024` point to Nina and Iggy: +0xC where they are along the mast (0x8000 to 0xB8000), +0x10 how high, +4 what they do,
+0x4D which way they face. `801F97C8` looks for a hit. Face to face she always flies off; in the back it carries him 3.4 cells
(`801FC03C`), and from above it stuns him (`801FC510`). He turns round 24 steps after she has got behind him.
The points go straight to the total, with 3,000, 2,000 or 1,000 more within 10, 20 or 30 seconds (`801F94C8`). The clock stays as
it was afterwards, and the voyage is on the same map: story bits 16 and 17 of area 14 tell them apart.

### The logs in the jungle's swamp **(ours)**

Map `0450`. Eight things of kind 65 are logs, each over the cells x + 1 to x + 4 of its row. The party member's byte at +4 is
`12` on one, +5 is 1 once standing there, +6 is 1 while it rolls, and +8 is the log's number. `801F1218` reads the buttons:
north and south roll it a cell at a time over ground `0x40`, or step over to a log or the bank next to it (`801F0D58`,
`801F0B64`); east and west only step over at its ends (`801F0C40`). Every visit begins with the logs in the same places.

### Under sail **(ours)**

Map `0821` is the open sea, free to roam once the party has landed in Lyp. LEFT and RIGHT turn the ship, CIRCLE rows, CROSS
sets and strikes the sails, TRIANGLE sends the boat ashore. With the sails up the ship does not go against the wind. Its record
is `80119404` (+0xC x, +0x14 z). The supplies are the u16 at `801F4150`: one less every two frames, whatever the ship does.

`801F35A4` looks for the place to go ashore: `801F3D18` has twelve of 16 bytes (x, z, map, section, then where the party
stands and which way it looks), and the ship must be within one cell of x, z. The first two are Shikk and Lyp, then the fishing
spot `0831`, the Island of Fire, and eight small islands that are all map `0238` in different sections. The eleventh, at 44,44, is
the Nameless Island with the herbs; it is there only once someone has told the party about it (story 42.128). The herbs are cut with Ryu's
sword.

### The ferries of Shan River **(ours)**

Map `0x434`, all in scripts. A lever at each landing calls its raft; the four rafts are things of kind 45, three cells wide,
on ropes along z = 10, 16, 24 and 35. While CROSS is held a raft goes 1/32 of a cell a frame; the landing on the other side
takes the party off by itself. Persons 1 and 2 are trunks that lie in wait at z = 43 and set off north at 1/16 of a cell a
frame, one as the party boards the raft on the last rope, one when that raft has gone some eight cells. A trunk that meets
the raft carries the party up to the bank with the chest instead of doing harm.

### The boxes and the locks on the river **(ours)**

South of Chiqua the way to the capital is two maps of boxes in the water (`0x448`, code in AREAD072; `0x1015`, AREAM021). A box is
a person of kind 128 on 2 by 2 cells; Cray pushes it when he stands more than one step below its top, that is from a ledge, not from
the bank. It slides until what lies ahead is too high (`801F0B84` in the first map, `801F10F0` in the second, give the number of cells),
and its top becomes ground: `801F0880` / `801F0A4C` write walking code 0 under it and 0x10 / 1 back where it was. In the first
map a push does nothing while one of the three stands where the first box starts.

The locks are three gates, flags of `8011B878`: 12 the first (x = 12), 13 the last (x = 46), 14 the middle one, which leads to the
drain; 15 = the water is high. Opening 12 or 13 lets the water in, 14 lets it out, and the program refuses each while the other kind
is open. High and low water are 1.25 cells apart, so boxes are pushed from the ledges at high water and walked on at low water. A raised
gate stands level with its towers: `801F166C` and `801F1790` keep the party on top of it.

### Chasing the chickens of Pauk **(ours)**

Map `0x843`, code in AREAE067. Each chicken decides at every cell what to do next (`801F0898`). Farther than five cells from the party
it strolls at random. Nearer, it tries four ways of four cells each, looking for its next step in the orders at `801F1CA4`, and takes the
way that ends farthest from the party: in the open that is straight away from it, along the longer of the two axes. Within three cells it
runs faster. So a chicken is steered from behind, five cells off. Tak is the first of the twenty.

| Address | What |
|---|---|
| `801F1174` | one of them is in the coop: it gets the next place in the row of those caught. When it was Tak, the gate shuts |
| `8011B7A6` | how many are in the coop |
| `801F1F58` | points: 2,000 for Tak, 100 for each other one, then the bonus under "Game points" |
| `801F15BC` | the end; story 17.11, 12, 13 and 14 = at least two, five, ten and fifteen caught |

### The floor of cubes in the First Emperor's Tomb **(ours)**

Map `0x427`, section 1, code in AREAD039. Six cubes (things of kind 32) lie on ten by ten cells, x 4 to 13 and z 6 to 15. The list of
switches is at `801F2C24`, 8 bytes each: place, direction, what it does.

| Address | What |
|---|---|
| `801F2FC4` | the floor, a byte per cell: `0` free, `N` blocked, `A` / `B` a red / blue cube, small letters while one moves |
| `801F1A04` | is the party at a switch? If so it draws the light and hands the button on |
| `801F1BB8` | starts all cubes of a row or column: CROSS one way, CIRCLE the other. Each moves one cell if the floor there is free at that moment, in the order of the list |
| `801F2584` | looks for three of one colour in a row: first north of the pedestal, then to its west or east. The places are at `801F2ECC` |

Near the switches (`801F29C0`) a direction does nothing while CROSS or CIRCLE is held, so nobody can dash there.

### The rolling cube and the stone lifts in the First Emperor's Tomb **(ours)**

Map `0x428`, section 1, code in AREAD040. The cube is a thing of kind 33 that rolls a step the way the party walks on it. The step that would
turn its red eye up takes health from everyone.

| Address | What |
|---|---|
| `801F22B4` | the floor, 7 rows of 8 bytes, one per place of the cube: `0` floor, `F` hole, `N` wall, `T` pedestal; `801F1634` reads it |
| `801F12D8` | one tick of the cube; `801F180C` carries who stands on it |
| `801F0EC8` | which side is up; 1 is the red eye, and `801F1E88` takes the health off |

Map `0x429`, section 0, code in AREAD041. Two blocks (things of kind 124) go up and down by themselves, the first at (12, 8) between
heights 0 and 4, the second at (2, 4) between -2 and 4. Each waits 96 ticks at either end; while somebody is on it, it stays (+7).

| Address | What |
|---|---|
| `801F1EE0` | one tick of a block. It opens and closes the four cells of its shaft (`801F2498`) |
| `801F216C` | carries the party over the edge: only at the lower end going up and at the upper end going down, and not in the last 8 ticks |

## Fishing **(ours)**

Its program is in the file of every fishing spot, at `801AA000`. What is seen are things of the usual list (`801192CC`, 0x9C bytes
each, place at +0xC): the first is the lure, the second leads through a throw (byte `8011936C`: 0 aiming, 2 strength, 3 lure in the water).

| Address | What |
|---|---|
| `801192D0` | what the lure is doing: 6 in the water, 7 with a fish on it, 1 nothing |
| `801C3AD6` | how tight the line is; the yellow window goes from 64 to 112. Winding in tightens it, waiting slackens it |
| `801B86DC` | the big words on the screen; `CATCH!` also sets story 16.1, "has caught something" |

LEFT and RIGHT turn the row of dots before a throw. The fish in the bag are plain items `2D` to `4B`. On the tidal flats the camp's scene
(`801F0C60` of map `0492`) goes on only when 16.1 is set and one of them is in the bag; otherwise the party sends Ryu back.

### The wreck off the Island of Fire **(ours)**

Map `0471`. The wisp beside the leader turns yellow near a rotten plank and red right next to one; a rotten plank is an exit
to section 2 of the same map, the hold.

## World map

| Function | What | Seen in |
|---|---|---|
| `800F8844` | is this place or road shown yet? | world, meeting |
| `801F0860`, `801F0D1C` | the place the party stands at; is Shift known? | world, meeting |
| `801F16A0`, `801F0D64` | the big map: the place under the cursor where the party has been, 0xFF when it has not; the list of all of them **(ours)** | the big map |
| `800F96D0`, `800F9998` | draws the places, red where the party has been: near by; on the big map **(ours)** | world |
| `801F37FC` | the "?" over the leader's head on a road | meeting only |
| `801F8A6C` | what the "?" leads to | meeting |

The roads are drawn when the world map is loaded; a story bit that opens one changes nothing while it is on screen.
A place is 20 bytes: where it is (2), the story bit that shows it (area, bit; from 0x80 on a list of bits at `800FB788`),
its four roads (4), where each arrow leads (4), then kind and name. Kind 5 are the forks and clearings called "?", and one
can go into those too: the way into the jungle south of Lyp is one **(ours)**.
Roads are 12 bytes at `800FA8A8`, with the bit that opens them at +8. Where the party has been is a bit for each place from
`8011B750`, and the game notes it only once Shift is known: bit 0 of `8011B893`, set in Shyde. Bit 1 of `801172AE` forbids Shift **(ours)**.
The files `SCENARIO/SCE00` to `SCE29` hold what belongs to the story as a whole rather than to one map, one file for each
story area. They are at `801F8800` while their area is being played. `SCE15` opens the roads around the jungle by the side
the party leaves map `830` and `450` from. `SCE18` begins the evening at the camp (map `0x102E`) when the party leaves the place south of
Kwanso (map `0x23C`) by its south side: a step of the story can hang on the way out of a map that says nothing about it **(ours)**.
`SCE19` does the same twice: leaving Astana for the world (map `0x100A`, x 5, z 18 to 20) after the farewell from Elina starts
the talk in map `0x233` and the night in the tent, and a strip in the streets of Chedo (map `0x1032`, x 57, z 10 to 15) starts
the last scene there.
`tools/robot/story.json` has 170 of the story's bits in the order they are set, with what a player does until then. The areas come in the
order 0, 2, 4, 3, 1, 5, 7, 6, 8, 9, 10 to 19, 22, 23 **(ours)**.

**The Imperial Castle.** Three charms open its sealed doors and lie in the bag of important things (`8011B598`): Blue `15`,
Yellow `16`, Red `17`. The statue in map 4A1 gives the blue one after its fight; the code that hands over the yellow one is in
the program of map 4AE (`801F1628`), for the red one in that of 4AF (`801F0CE8`). Map 49E is the lift shaft on all eight floors,
one section per floor: 5 fl, 4 fl, 3 fl, 2 fl, 1 fl, B1, B2, B3. Bits 99..102 at `8011B878` say the first lift waits in section
0..3, bits 103..106 that the second waits in 0, 5, 6, 7; with none set a lift is on the first floor. Standing in the cage's inner
corner opens the choice of floors (rectangles x 7, z 2 and x 7, z 8), with its texts at `801F181C` and the sections it leads to
at `801F185C`, four per lift and floor.

**The end.** The hall behind the throne (map 200) has no exit in its ground codes; the way on is standing at its far end
(x 27), which starts the chapter's own step to map 498, the ruin where Fou-Lu waits. The first fight there is Ryu alone against
1,000,000 HP: attacking does nothing and one blow back is the end, but whoever chooses Guard for about five turns gets through,
and Fou-Lu says something new after each. Then he asks his questions. Those answers come in a second text box over the first:
the box record that `8011DECC` points at has 4 in byte 0 instead of 2, its text begins with `14` (a choice) after the box codes,
and byte 2B is the line the cursor is on, as always **(ours)**.

Answering that Ryu does not know, twice, keeps him apart from Fou-Lu: bits 23.0 to 23.2, a last battle of everyone against 60,000 HP,
and then maps 84D, 82D, 847 (bit 23.3), 81F, 1004, 84D, 84E, 84F and 850 play by themselves with the first names of the credits
over them. Answering that people may be foolish makes the two one: a few lines more, no such battle, straight to the credits, and
the title. Both roads show the credits on map 48F. After the good one it goes on: any button leads to the totals (`801F9050` on),
then an offer to save. That save begins in front of the castle (map 1031), with everyone there and the last battles still to come.

The totals are kept in the save: fights at `8011B67C`, the most hits of one combo at `8011B694`, its damage at `8011B734`. The
last two are written only when a combo ends (in `BATTLE/BTLMOVE.EMI`), so they stay 0 for whoever never makes one **(ours)**.

## Shops, inns and minigames

| Function | What | Seen in |
|---|---|---|
| `801AF694`, `801AF6FC` | a shop: copies its list of goods, looks up a price. Which shop is at `8011A909`; the 41 lists of 32 bytes are at `801AF9A8` **(ours)** | shop only |
| `80195210`, `801E25E0` | an inn: everyone healthy again; one tick of the night, in the tent too: at +1 of its record 2 while the melody plays. `8011B697` is 2 for a night the story sends **(ours)** | inn, tent |
| `8013CD80`, `8011CCD4` | the player of melodies and speech from the disc: one tick; its record, +1 what it does (3 plays), +8 the sector where it ends **(ours)** | inn, scenes |
| `801F1428` | Sarai: offers to the man who sells what he knows | broker only |
| `801F0F7C` | Sandflier Valley: is something buried under this shovel? The list of places and finds is in the code **(ours)** | dig only |
| `801F0E54`, `801F0F94` | the woods by Kyria: an apple on a stump brings a beast that leaves a trail; the first waits for the beast, the second lights up its tracks one after the other **(ours)** | stump; trail |
| `801F3520`, `801F36A0` | the Golden Plains: a tick of the ride; the rider. UP rides, LEFT and RIGHT turn the camera. Steps to the next fight are at `0x801F7614` **(ours)** | plains |
| `801F6224` | the Golden Plains: where a ride ends up, by the side it left from, or by the story within 4 units of thing 2 **(ours)** | plains |
| `801F1160` | the woods: make one square of ground this bright **(ours)** | trail only |
| `801F17BC` | the woods: dizzy from a rock on a rope, until the direction buttons have shaken it off **(ours)** | dizzy |
| `801F0804` | Synesta: the child who plays tag. He looks two cells ahead and turns when the leader is within two cells of that point **(ours)** | tag only |
| `801F0804` | the thief's hideout: where he runs. Four walks of 7 steps in his mind, he takes the one that ends farthest from the leader; twice as fast within 4 cells. `tools/robot/thief.py` is the same in Python **(ours)** | thief only |
| `801541E0` | a quick distance without a square root **(ours)** | thief |
| `801F09E0`, `801F0CA8`, `801F0D68`, `801F0DD4` | the storeroom at the wharf: where each of the twelve is (north end, south end, broken); is one jar and one barrel in place and the rest gone; is everything broken; the points **(ours)** | store only |
| `801F0C70`, `801F19F8` | the crane at the wharf: what crane, crate and squares are doing; how arm and turn gain and lose speed **(ours)** | crane only |
| `801F2470`, `801F2260` | the crane: what is under the hook; the clock **(ours)** | crane only |

### Game points **(ours)**

Every small game adds its points through `80196034` (how many; below zero takes away), which keeps `8011B764` between 0
and 99,999. Who paid is told by where the call comes from:

| Return address | Game | Points |
|---|---|---|
| `801F9888` | Sarai, the tavern | under 8 drinks 1,000, under 10 500, else 100 |
| `801F110C` | Sarai, the broker | 1,000 at the first offer, else 500 |
| `801F95C4` | the Dam, the wheel | speed 16 1,500, 15 1,000, 13 500, else 100 |
| `801F2150` | the wharf, the storeroom | on top: under 7,200 ticks 1,500, under 9,000 1,000, under 10,800 500 |
| `801F0A88` | the wharf, the crane | up to 7,000 (`801F27D6`), a tenth of it the next times |
| `801F0AF8` | Pabpab, the herbs | 2,000, 1,000 or 500 |
| `801F0A3C`, `801F09FC` | Mt. Ryft, the raft | 200 for each bag, 20 the next times |
| `801F16C4`, `801F17E0` | Pauk, the chickens, later the pigs | on top: 3,000 for all twenty, 1,500 for 15, 1,000 for 10, 500 for 5; the pigs a tenth |
| `801F5E8C` | the sandflier | this run less the best one so far; the six best are at `8011B9AC` |

Hitting somebody with a skill takes one point away.

## The bags **(ours)**

There are two of everything: one for the side that walks now, one for the other. When the story goes over to Fou-Lu or back, the two
change places.

| Address | What |
|---|---|
| `8011AD98` + 0x200 per kind | items, weapons, armor, accessories: 128 pairs of number and how many, then the other side's 128 |
| `8011AD80`, `8011AD84` | money; the other side's |
| `8011B598`, `8011B5B0` | the bag of important things, 24 bytes with one number each; the other side's |
| `8011A914` + kind | how many places are taken in a bag (4: important things) |
| `8011B5DC` + 0x10 per kind | what this game ever had, a bit for each thing |
| `80194A5C`, `80194990` | find a thing's place; count the places again |
| `80194CD0`, `80194D1C`, `80194D6C` | important things: add one, take one away, is it there? |

The names lie in `BIN/SYSTEM/INIT.EMI`, in the part at `80021800`. Important things: 1 Sluice Key, 2 to 6 the gems, 7 Wind Flute, 8 Jadestone,
9 Crank, 10 to 17 the insurance, 18 Salt Stone, 19 Wave Stone, 20 Jar, 21 to 23 Blue, Yellow and Red Charm, 24 to 39 the balls, 40 Castle
Key, 41 Won-qu's Gem, 42 Bead, 43 Bond, 44 Bell.

| Handed over | Where | What asks for it |
|---|---|---|
| Wind Flute | map 47C, `801F19D0` | the Tower of Wind (map 1017) asks for story bit 10.3 at `801F0B98` |
| Bond | map 1020, `801F0878` | whoever sells the sandflier (map 222) stands there with story bit 14.1 |
| Bead, twice | map 427, `801F100C`; map 428, `801F1168` | the two seals of the tomb (map 426), the first one first; each takes its Bead and sets bit 157 or 158 of `8011B878` |
| Blue, Yellow, Red Charm | maps 4A1, 4AE, 4AF | the sealed doors, by `80194D6C` |
| Crank | map 404, `801F21C0` | the wheel of the dam. Until it turns, no way leads out of there |

**Leaving the castle:** the magic circle outside its gate (map 1028, cell 9, 12) asks and takes the party back to the front.
The way in again is the crystal beside the circle there (map 1027): Ryu's skill, from cell 41, 14 facing west.

## Text

| Function | What | Seen in |
|---|---|---|
| `8014C090` | open the message box with a message number | talk |
| `8014C0DC` | find a message's text | talk, menus |
| `8014C840` | one tick of the message box: prints letters, waits, turns the page, asks a question | talk |
| `8014C884` | the next letters **(ours)** | talk |
| `8014C464` | draw the message box | talk |
| `801516EC` | draw the speaker's portrait | talk only |
| `80140B2C` | draw a line of text | everywhere |
| `80141104` | draw a number | menus, battle |

There are two boxes, `8011DE2C` and `8011DE7C`, and `8011DECC` points at the one in use: +0 what it does (0 prints, 1 a
short wait, 2 waits for the button that closes it, 3 turns the page, 4 and 5 a question, 6 a pause, 8 another box goes on),
+8 the text's number, +0xC where the page began, +0x10 the letter it is at, +0x14 the way back from a name put in, +0x1D how
many letters there are so far, +0x4E its pace. It is closed when +0 is 2 and +1 is not 0. Where it stands is behind the
pointer `8011DE24`, at +8 and +0xA. The game's setting is `8011AD74` (0 slow, 1 normal, 2 the whole
page at once). For each, `801745FC` has how many steps pass between letters, and at +3 whether the next one follows at
once **(ours)**.

The letters are those of ASCII, but `_` is the zenny sign, `$` a full stop, `*` a times sign, byte 7F a quotation mark, `^`
a wave, `{` an arrow, `|` a degree sign and `}` `~` a pair of brackets. Below 0x20 are the codes, handled by the table
`80138AB8` **(ours)**:

| Code | What |
|---|---|
| 00, 01, 02 | end, new line, new page |
| 03, 04 n | the leader's name, somebody's name |
| 05 n, 06 | colour, the colour before |
| 07 n | a text put in by the scene, `8011A64C` + 32n |
| 09 a b | the name of a thing: list a at `80021800` + word(`80021800` + 4a), entry b |
| 0A n, 0F n, 1C n | a sound, a movement, a camera |
| 0B, 16 n | a short wait, a pause |
| 0C n, 18 a b | which box, go on in another box |
| 10 n, 11 | pace, the pace before |
| 12 n, 13 n, 15 n | a picture; 15 is a button: 0 circle, 1 cross, 2 triangle, 3 square |
| 14 a b c | a question; its answers follow, with 01 between them |
| 17 a b | who says it |
| 19 a b | go on with another text |
| 1A n | go on only if person n mod 16 is in place n / 16 of the party; if not, three bytes further |

In battle `80140B2C` says everything. Who called it tells what it is: `801C36D0` a message, `801C21F0` the name of a skill,
`801C2390` whose turn it is, `801CE984` what the fight brought, `801D0488` what was found **(ours)**.

A button's name is never written out: a text always shows the sign out of the font, at 1002, 182 in video memory, circle,
cross, triangle and square in a row, three words wide and 11 high. The world map's help has signs of its own **(ours)**.

`801C35CC` shows the first of four messages in a battle: at `8011DFD8`, 8 bytes each, the text (-1: none) and the steps it still stands (45 as a rule,
-1: until something else takes it away). While one is up, bit 1 of `8011DEE7` makes the battle wait **(ours)**.

## Menus

| Function | What | Seen in |
|---|---|---|
| `801AA578` | picks the main menu's page **(ours)** | menu |
| `801B2BF0` | page Items, and Ability **(ours)** | items, abilities |
| `801B512C` | page Equip **(ours)** | equip only |
| `801B773C` | page Status **(ours)** | status only |
| `801B88F8` | pages Order and Settings **(ours)** | order, settings |
| `801AB538` | draws a window through a table of window kinds at `0x801B9600` **(ours)** | menu |
| `80150CCC`, `801510E8`, `801521C4` | a window; the small side window; its title tab | menus |
| `80151F54`, `8015241C` | the frame round the chosen line of every list (x, y, width, height; a fifth value that is not 0 draws it darker, for a line further back); a line | menus |
| `801E6D7C`, `801E6C3C` | the yellow frame round one of the party, or round a file on a memory card, from the record at `[8011DE24]`: +6 width, +7 height, +8 x, +0xA y; moving between the six of the party **(ours)** | menu, save |
| `801AC448`, `801AC668`, `801E7610` | play time, money, the money sign | menu |
| `80150018` | end of a menu's tick | menus |
| `801ACB44` | put a save together | save only |
| `801AB140` | the master screen **(ours)** | masters only |
| `801961B4`, `80196324` | work out everyone's strength again from level and equipment | equip, rest |
| `801D91F0` | asked by the main menu, twice: may Save be chosen, and is it grey? 1 on the world map, 2 where one can rest **(ours)** | menu |
| `80194AE8` | the bag: what kind, which one, how many. A negative number takes away; 3 comes back when that was the last one. `801B3508` calls it for an item used in the menu, `801AB108` for the Aurum at a camp **(ours)** | battle, shop, menu |
| `80194A5C` | where an item is in the bag. `0x8019BB4C` lists the five bags (plain, weapons, armor, accessories, key items), two bytes for each item: which, how many **(ours)** | battle, menu |

## Battle

The battle's phase (u8 at `0x8011DED4`) picks a function from the table at `0x801C5E30`:

| Phase | Function | What |
|---|---|---|
| 1 | `801CCA5C` | the player gives commands |
| 2 | `801AB298` | a short wait, then the round's files are loaded |
| 3 | `801CCBE0` | the round |
| 5 | `801AB628` | about 40 frames, once in a battle. Not looked into |
| 7 | `801CC9D0` | after the last blow: experience, money, items |
| 8 | `801AC270` | about 30 frames on the way out |

Phases 0, 4 and 6 (`801AA9D0`, `801AB520`, `801CC804`) have not been seen running.

| Function | What | Seen in |
|---|---|---|
| `801CCC90`, `801C49EC` | the command menu: its tick, its picture | battle |
| `801CFA20`, `801CFCD8` | the special list: opening it, moving in it | special only |
| `801AED7C` | can this fighter be chosen as a target? | battle |
| `801B0504` | who acts when, once per round | battle |
| `801B222C` | does the next move combine with this one? | special |
| `801D8ECC` | take damage off, or heal | battle |
| `801AF9D8` | the numbers that pop up | battle |
| `801D8208` | can this skill be learned from the enemy? | special |
| `801BA2B4` | open a battle window | battle |
| `801AEC7C`, `801B9B18` | get the party and the enemies ready before the first round | foulu |
| `8019671C` | work out a fighter's battle values | battle, special |
| `801D3B58`, `801D4910`, `801D4E10` | damage of a blow; how much the elements change it; is it a weak spot? | battle |
| `801D378C` | does the target resist a bad condition? | foulu |
| `801DF3FC` | put a condition on the target | battle |
| `801AF948`, `801BA12C`, `801BA1F0` | one tick of the numbers; of the effects | battle |
| `801C37E8`, `801C38A8` | the health bars | battle |
| `801C2924` | the bar beside an enemy that is being chosen, or a ? when +0x11D of its block is 0; during a combo the damage so far, below it **(ours)** | battle |
| `801D24E0` | end of a round: commands and guards are cleared | foulu |
| `801DBBB4` | Steal and Pilfer at one enemy: takes the first thing it carries (+0x124). Two factors, by the skill (`801E5288`) and by who is faster (`801E527C`), times the odds of the thing (`801E526C`: 0, 2, 4, 16, 32, 64, 128, 256), against 2048 **(ours)** | stealing |

An enemy's own block (`0x801C6EC0`, 0x1C8 bytes each) has its agility at +0xE2: with much of it, it parries again and
again. +0xE6 is how well it takes a blade, a shot, magic and a dragon's attack, +0xEA the eight elements: 0 and 1 weak,
2 and 3 as usual, 4 and more strong; for holy (+0xEE) these begin at 4 and 6 instead **(ours)**.

One of the party (`0x801C79B8`, 0x1A4 bytes each, six places): byte 0, bit 0 the place is taken; +0xA4 who it is; +0xAE bit
0x8000 down; +0xB0 health, +0xB4 AP, +0xB8 the AP that come back by resting; +0xD4 and +0xD8 the most of both; +0x138 what it is about to do (6 a skill), +0x139 to whom, +0x13A which skill. The saved
record of each character (`0x8011A94C`, 0x98 bytes each) has health at +0x14, AP at +0x18, and the most at +0x38 and +0x3C.
The numbers a battle works with are two blocks: now at +0xD4, before any magic at +0xF8; power, defense, agility and wisdom
are at +0xA to +0x10 of a block. An enemy carries two things at +0x124 and +0x128 (kind, which) with the chance as a third
byte: `801B7284` rolls when it falls, against 2, 4, 16, 32, 64, 128 or 256 in 256. `801D53CC` takes an item out of the bag
as soon as it is chosen in battle and keeps its place at +0x188, to put it back when the choice is taken back **(ours)**.

`801D8ECC` reads who is hit at +0xC of `0x8011E130` and the blow at +0x10, whose +0xC is the damage. An enemy with exactly
1,000,000 health belongs to a fight that the story ends **(ours)**.

Skill 239 is Identify, which nobody learns in the English version. Its window comes with the spell's own file:
`801E9868` draws it. `801953E4` and `80195550` draw the small signs before a skill and before an item; the port puts
them there in place of the words **(ours)**.

What is being chosen is at `8011DEDA` (the record + 6): 1 a command, 2 a target, 3 what is known of an enemy, 4 a special, 5 an item.
`8011DEE3` (+15) is the command: 0 to 3 Attack, Special, Use Item and Guard; 4 and 5 Charge and Escape, on a page that is there only as long as
a camera button is held; 7 the enemies, after the square button. `8011DEE2` (+14) is whose turn it is to be told. Whom it is for is byte 4 of the
record at `[8011E02C]`: 0 to 5 the party, 6 on the enemies, 0x40 all of them. In a fighter's block, as in that of a person on a map, +0x58 and
+0x5A are where the feet are on the screen **(ours)**.

A fight with rules of its own brings them along: byte +0x17 of `0x8011DED4` is set, and each enemy has a list of functions
at +0x140, of which `801D6238` calls the third as that enemy's turn begins. Yuna's four guards are such a fight:
`801EE888` writes 7 (nothing gets through) into all they can be hurt by, unless Fou-Lu has turned into a dragon; then 2
**(ours)**. Of the two guardians in the First Emperor's Tomb one is born with 7 for blades and shots: magic and a dragon's breath hurt it.

What enemies do:

| Function | What | Seen in |
|---|---|---|
| `801CD4BC`, `801D6238` | the enemy's turn begins; it decides what to do | foulu |
| `801D68D8`, `801D6B64` | whom to hit; whom to use a skill on | foulu |
| `801D72D0` | anyone in the front row, by chance | foulu |
| `801D6650` | someone may step in the way for a friend | foulu |

After the battle:

| Function | What | Seen in |
|---|---|---|
| `801CCA50`, `801CCCC8`, `801CCD10` | experience: begin, show, count | battle |
| `801CDAC0` | hands each character's copy back to the saved record and works the strength out again **(ours)** | battle |
| `801CDDB0` | shares the experience out among all who are in the party and not down, those who wait behind too: weights 100 to 150 at `801D0AA0`, more for lower levels, into six words at `801C8390`. Ryu or Fou-Lu when away gets a share at once, at least 1 **(ours)** | battle |
| `801CD518`, `801CD84C`, `801CD8AC` | money, then what the enemies dropped | battle |
| `801956EC`, `80195358` | how much is missing to the next level; add experience to somebody | battle, special |

### The fights of the story **(ours)**

`80197500` starts one by its number (1 to 32); the table `8019D1D8` has 6 bytes for each. In a battle the number stands at `8011DEEB` (the
battle's record `8011DED4` + `17`), 0 for enemies met by chance. Found by starting each one:

1 Maman, 2 Skulfish, 3 Kham, 4 Joh, 5 Fantam, 6 Ymechaf, 7 Kahn, 8 Sparrow, 9 Soldier, 10 three grunts, 11 the same with Scias, 12 Kahn again,
13 Papan, 14 Khafu, 15 Marl, 16 Il and I, 17 Ight, 18 Umadap, Azeus, Agiel and Yeleb, 19 Won-qu, 20 A-tur, 21 Kahbo, 22 Kamyu, 23 Glebe,
24 two elite troopers, a Diviner and an Evoker, 25 Tyrant, 26 Astral, 27 Kahn, the third time, 28 Diviner, 29 Nina, Cray, Scias, Ursula and
Ershin (the other ending), 30 Dragonne, 31 Angler, 32 Fou-Lu.

The first byte of the record is how far the battle is: 1 while commands are chosen, 3 in a round, 7 after the last blow. What it brings is at
`8011DF48` (experience) and `8011DF4C` (zenny).

### Who stands on a map to be fought **(ours)**

Each map with random battles brings a part for `801F5800`: eight groups of 20 bytes, then eight enemies of 0x108 bytes from +0xA0 on. A group is
up to six pairs of three bytes, the first of them which enemy (0xFF nobody), and at +18 how likely it is, out of the total at +19 of the first. An enemy begins with its name;
+8 is its number, +0x28 its HP, and at +0x38 and +0x3C are the two things it may leave behind: number, then kind. `801B9858` picks a group.

### Dragons and masters **(ours)**

A dragon's form is six bytes at `8011B8D8` for Ryu (Aura, Kaiser, Wyvern, Myrmidon, Behemoth, Mutant) and at `8011B8FC` for
Fou-Lu (Astral, Tyrant, Serpent, Myrmidon, Behemoth, Mutant): bit 0 of the first byte says it is owned, 0x80 that it has
grown. `801CEB48` lets one grow when it is taken in a battle and the game points have passed the next mark; the marks, in
thousands, are at `801E4EEC`: 10, 20, 35, 50.

What a level brings is at `8019BBF8`: 800 bytes for each of the seven, 8 for each level. The first two are half the experience it takes, +6 the
spell learned, +7 the one for Ershin's second list. `80196EB8` raises a level and `80197464` does it for Ershin when Deis wakes.

The seven that help once in battle are two bits each at `8011B72C`: owned, and ready. `80195958` gives one. In order they
are Sand, Mud, Grass, Wind, Sea, Rock, Tree, and their spells are the skills 67 to 73.

The masters share one piece of code, `800F886C`, which twelve maps bring along. For each master there are 24 bytes at
`800F9684`. How far a lesson has got is a byte at `8011B6A1` + master, counted from 0, 0xFF when all are done; who has been met is a bit
from `8011B6A0`. The four lessons of a master are pairs of kind and number from +0xC of the 24 bytes. `80193704` gives a name by kind and number (3 accessories, 4 skills), out of the table at `80021800`.
`80191828` and `801917D4` test and set a bit.

`800F88C4` (master) asks whether a lesson is due: 1 yes, 0 no, 0xFF nothing left. It leaves out what the party knows already, writes how far that is, and
asks the master's own test, at +8 of the 24 bytes. While one is taught, `8011B7B4` is the master, `8011B7B5` the step and `8011B7B6` the skill;
the master screen puts it into one of the eight places of whoever is chosen. Things go into the bag with `80194AE8`.

### Skills **(ours)**

A skill is 12 bytes at `8019ADD0`; the low half of byte 2 says from which level it is learned. What the party knows is a bit each from
`8011B5C8`, for the skills 84 to 159, and each character keeps eight of them at +0x2E of their record. `80194DA8` (record, skill, 0) teaches
one: into the first free place, or only into the bits when there is none. `80194F0C` (skill, 0) is -1 when nobody knows it. At a camp a known
skill is handed to somebody else for one Aurum.

## Music **(ours)**

`BIN/BGM/BGM000.EMI` to `BGM075.EMI` hold the songs, up to six in a file, in Sony's SEP form: the instruments, a table with
8 bytes for each song (+0 bit 0 goes round for ever, +4 its number, +5 volume, +6 tempo), the notes, the samples. There are
96 different songs; [MUSIC.md](MUSIC.md) lists them. Most files of the wilds hold a fight, its end and the song of the place.

| Function | What |
|---|---|
| `80190FA4` | get the music file of a track, if another one is there; 1: it is on its way |
| `80190F3C` | the same, wait for it, and start |
| `80191018`, `801910C4` | start and stop a track |
| `80191134`, `801911B4` | pause and go on, around a battle |
| `80191274`, `801912B0`, `80191354` | volume; fade to (track, volume, steps); fade out (track, steps) |
| `801CFE5C` | which tracks a place wants (map, section) |
| `8018DF6C` | at a door: fade out what the next place does not want (track, second track, *what fades*) |
| `8019092C` | a battle begins: pause the place's song, start song 0 of the same file |
| `8013E320`, `8013E54C`, `8013E614`, `8013E6E8`, `8013E894`, `8013E978` | the layer below, by bank << 8 and song: start, stop, pause, go on, volume, fade |
| `801596B4`, `8015AAEC`, `8015E344` | Sony's library: SsSepPlay, SsSepSetVol, the start of one note |
| `8015CEB4` | just before a channel of the sound chip starts; which one is at `8017D9C0`. The 24 channels are 56 bytes each at `8017D178`: +16 the song it belongs to, 0x21 for a sound effect |

| Where | What |
|---|---|
| `801A0E7C` | the 129 tracks: music file (0x10 is BGM000), bank and song |
| `8019DE78`, `8019F478`, `8019FC18`, `801A0318` | the tracks of every AREAD, AREAS, AREAM and AREAE map: 8 sections of two pairs (track, 1: `801A0E30` has a list of conditions) |
| `80116BCE` | the two tracks this place wants, 0xFF none |
| `80116BD0`, `80116BDC` | the music file that is there; track 1 playing, track 1 paused, track 2 playing, track 2 paused |
| `8017C8E0` | Sony's six running songs, 0xB0 bytes each: +4 where the notes begin plus 1, +0x58 volume left and right, +0x98 flags (1 plays, 2 paused) |

In a script, `50 n` gets the music file for track n (FF: the place's own) and the next command waits for it, `52 n` starts
it, `54 n n` changes what the place wants and `55` starts the place's own again.

## Picture and camera

| Function | What |
|---|---|
| `8014307C` | builds the view from the camera's place and angle |
| `801420A4`, `801CCCBC` | draw the scene: map, models, people |
| `80143304`, `80143930`, `80145654` | one layer of the map: set up, its tiles, the layer itself |
| `80145674`, `80145C08`, `80149EE0` | models on the map: draw them, are they in sight, are they hidden from this side |
| `80141F1C`, `8014193C`, `80145958`, `801423F0` | people: put them on the list, draw them as pictures or as models, their shadow |
| `801401B8` | tints a palette: 16 at a time (`0x80116C00`), so much red, green and blue added to each of its colours **(ours)** |
| `8013AE34` | hand the finished packet at `0x80116CC0` to a drawing layer: which layer, how many bytes |
| `80169E04`, `80169E34`, `8016C034` | the PlayStation library: set rotation, set position, draw everything |

`80145C08` and `80149EE0` decide what is left out at the edges and behind walls.

A picture is one long list, drawn from back to front. `801420A4` puts the whole scene on it, and works out the view for
itself, so it can be called with another one. The camera's record is `80138168`: +0x24 how far it is tilted (0x9C0; 0x400
is a quarter), +0x26 which way it looks (0x1000 is all the way round), +0x54 the matrix. The game has four views, at 0x200,
0x600, 0xA00 and 0xE00, and L1 and R1 take 25 steps from one to the next. How far a map may be turned is a byte for each
section, three bytes apart, at +0x30 of what `80116BE8` points to: 0xFF all round, odd two views, even one **(ours)**.

How a map gets on the screen **(ours)**: `80143304` works out which cells are in sight and lists them in rows with
`801434D4`, at most 64 (`0x8017C618`; count and next free one at `0x1F800090`, `0x1F8000E0`). Then `80143958` draws the
floors of the rows and `80144800` their walls. A tile is 16 bytes; bit 0 of the first word says it has ground, and
without ground the rest of that word is how many walls it has. Each square becomes a packet of 52 bytes at the cursor
`0x1F80006C`, at most 1,024 for a picture. The camera's record is `0x80138168`; +0x7C and +0x7E are how far it sees,
to the front and to the sides. People get their place on the screen in +4 and +6 of the record that `8014193C` draws,
with the cursor `0x80116CC0`, and their shadow right after them.

Things on a map, such as doors, chests, cranes, fans and moving water, are drawn by `80145958` **(ours)**. The list is at `0x80116D98`: +0x210
how many, +0x10C their records. A record keeps its place at +0xC (three words, 512 to a dot of the ground) and from +0x54 on
how it is drawn: +0 which model, +1 what kind (bit 0 it faces the screen, bit 1 it has parts that move, bit 2 those are drawn by
`8014829C`, bit 3 every corner has a colour of its own), +3 how it sways (the table at `0x801745EC`), +0xA which of the functions at
`0x80174520` draws it, +0xC its turn. `80146FA0` sets the view for one of them.

- A stiff one (`80148EFC`; nearly all are): how many squares, then from +8 on 24 bytes each: four corners of 4 bytes (times 16), four
  places in the texture of 2 bytes. `801497DC` finds the model by its number.
- One with parts (`8014756C`, `8014829C`): +4 how many parts, +6 the parts (16 bytes), +8 the squares (20 bytes), +0xA the corners,
  +0xC the corners that several parts share. Each part has a matrix of 56 bytes.

Neither tells which squares were left out because they cannot be seen.

Each picture ends with a copy of two dots onto themselves (`0x8017C388`), from the library. The port leaves it out while
smooth motion is on: those dots are part of the picture on the screen.

What is painted behind a map goes to layer 5, by a function of the map itself. 73 maps have one. Some draw one shade or a bit
of water, always 320 wide; some put a sky together from sprites, once or side by side. The packets lie in two buffers that take
turns, `0x80024000` and `0x8002D000`, and `0x80116CF4` + 4 for each layer points to the last one so far. In wide pictures the
port makes the first kind wider and repeats or enlarges the sky, before the list is drawn **(ours)**.

The sky of the opening and of the sandflier trip is a ring of three pieces of 256 dots: the first one is always less than a piece
left of the picture, and once it is out on the left it comes back on the right. A fourth sprite behind them has no picture and no
colours. A snowstorm or fog in front of a map is one picture of 128 by 128 laid side by side, once moving and once at rest, 384 wide.

Water that runs is a copy within video memory in the picture's own list: the next step of the pattern, 16 words wide, onto the place
the map takes it from. In Fou-Lu's village that copy is 64 rows high from row 480 on, so half of it goes on at row 0 **(ours)**.

What smooth motion has to know **(ours)**: the records of things are reused, so the same record can be another slope a moment later
(on the sandflier, all of them); what stays is the model and the place. The faces of a model and the squares of a map can be told
apart by their number in the model or by their cell and the square's number in it. The camera needs a cut when the middle of the
ground goes more than 48 dots and more than twice as far as before. A stove in a shop of Sarai has a face with page 0 and thus
shows a piece of the finished picture; the others hide it. While the view turns, a narrow wall can be in sight in one picture and
show its back in the next, where the game leaves it out. Half way between it is still to be seen, so `turned_away()` in
`src/bof4_smooth.cpp` keeps it in the list for one more picture, pressed flat to a line.

Some pictures are made from the picture before. `8018FEC4` draws the turn into a fight: two quads that show the last picture
again, turned a little more each time and in one colour (`8011DED9`: bit 1 the enemies are first, red; bit 0 the party is,
green; otherwise blue). Seven spells (files `MAGIC002`, `032`, `043`, `083`, `205`, `209`, and one more in `SCE00`) lay 24
columns of 16 dots of the last picture over the new one for their glow; the last four columns are beyond the screen and show
whatever lies there in memory. In wide pictures both are carried on into the sides **(ours)**.

Great spells hide the place of the fight. First they store the last picture in two halves of 160x240 with copies in video memory (spell
65: to (320, 256) and (512, 256); spell 68: to (352, 256) and (512, 256)), then they show it as two sprites, or as a hundred squares of
32x24 that fly apart, eighty of 32x30 that turn over (208), or eight times as tall (100). What they show instead is made exactly for the old
picture: shades of colour and textured quads from 0 to 320, a ground of 300 sprites of 16x16 (9), or one of 512 triangles that can break (24).
`src/bof4_spells.cpp` makes these wider. Clouds that pass by (70) are the same piece twice, side by side **(ours)**.
A single cloud that ends at the old edge is made wider, but only one that never stands anywhere else: a light that sways (71) touches the
edge for a picture now and then, and was wide in those **(ours)**.

Colours: `80036000` has 32 rows of 256, which go to rows 240 to 255 and 496 to 511 of video memory. The map's pieces use
whole rows. Rows 501 to 503 are always empty **(ours)**.

A step of the game begins at `8013A15C`, right after the wait for the picture. In a battle it needs most of a screen blank of
the PlayStation's time, so for more than twice the speed the port lets the console run faster during a step, and only then
**(ours)**. A wide picture sends up to three times as many pieces, and in large places the game then managed only 20 or 30 steps in
the time of 60. So with a wide picture a step may take a quarter of the time as well.

Four more things a wide picture has to mind **(ours)**:

- **1023 dots.** The PlayStation's graphics chip leaves out every piece wider than that. At 48:9 the picture is 1280 dots wide, so
  a backdrop stretched over all of it vanished. The port cuts such pieces in two.
- **1024 pieces.** The map has two rooms of 1024 pieces of 52 bytes, `8011E168` and `8012B168`, one for each of the two pictures it
  takes turns with. Scratchpad `1F800064` counts the pieces of this picture, `1F800076` is how many there may be, `1F80006C`
  the next free place and `1F800080` where it goes on after 1024. Only maps with camera record +0x82 set go on, at `8004E800` or `80054800`
  up to 1474; in the others that memory belongs to something else. Kyria at 48:9 needs 1842. The port lets every map go on in the room
  of the other picture, which the graphics chip has read by then; were it still reading, the end of the room for people and effects would do.
- **The world map's sky** (`801F4EE0`, in the world map's own code) is a ring of eight parts of 128 dots around the camera. The game draws five
  of them, each a strip of plain colour from a texture window of 16 dots, the clouds, and for parts 3 and 4 a mountain top.
  `801F7558` has the place of each part's picture, `801F760A` how high the sky stands.
- **The desert's sky in the opening** (`801F199C`, map `081E`) is a ring of three pieces of 256 dots. Their order is a list of three on the
  stack, but the game draws four from it. The fourth is whatever lies behind the list, always to the right of the old picture **(ours)**.
- **Water a map lays itself.** Two maps have code of their own that lays squares on the ground around the middle of the view, and leaves out each
  square that is not in the old picture. The sea around the ship (map `081F`): `801F2C78` lays 10 by 10 squares of 0x200, half of the map's units,
  and is called four times, for the place below the camera and for three of the eight around it; a table of a sine at scratchpad `1F800200` gives
  the height of each corner. The poisoned water at the fishing spot of Chamba (map `044B`): `801F0DD4`, squares of 0x100, with light from the
  table at `801F19A4`. The port lays the same squares as far as the picture reaches.

A saved state may be made in the middle of a picture, and may be loaded into the middle of one of another place. What a mod remembers of
a picture's packets is then wrong. The port keeps a number at `8001F000`, where the game has nothing, and leaves the picture alone when it differs.

## The map file **(ours)**

`8011C954` points to the map that is loaded (`M`). Checked by building 80 places from it and laying them over the game's own picture:
everything fits except doors, chests and monsters, which are things of their own.

| At | What |
|---|---|
| +0, +1, +2, +3 | how many layers of tiles, models, tables of cell kinds, and placement lists |
| +4 + 4i | layer i |
| +0x24 + 4i | model i |
| +0xA4 + 4i | cell kinds i |
| +0xC4 + 4i | placement list i |
| +0x128 | colour sets of the models |

**Placement list:** byte 0 is the layer it uses, byte 2 the number of models. From +4 on 12 bytes for each model: number, colour set, flags
(bits 0 and 1 quarter turns, bit 5 shown), then x, y and z divided by 16. The lists in sight are the section's own and the ones after it,
as many as the byte at `80138170` says. Each may be moved: two halves for each at +0xA0 of the camera's record.

**Layer:** +2 number of rows, +4 the table of rows (first x, count, first tile), +8 the tiles, +0xC the table for cells with many walls
(count, first wall), +0x10 the walls. A cell is 256 units wide, as much as two steps; its corner is at cell · 256 − 64. y goes up.

**Tile,** 16 bytes. First word: bit 0 has ground, bit 1 mirrored, bits 2 and 3 turned, bit 4 see-through, bit 5 far back; byte 2 has the
number of its colours and picture page (low half) and of its size; byte 3 the place in the picture, divided by 16. With ground the
number of the walls is byte 1 plus bits 6 and 7 of byte 2 (0x3FF: none), without ground it is in the upper half. Second word: the heights of the
four corners, divided by 16. The other two: a colour for each corner.

**Wall,** 32 bytes: four corners with three signed bytes each, times 16. The fourth byte is the number of colours and page at the first corner and
flags at the second (bit 4 see-through, bit 5 far back). Then four places in the picture and four colours. **Model:** the number of faces, and from +8 on
24 bytes for each. The numbers for colours and page go through a table of 32 at +0xE0 of the camera's record (`80138248`): the low half is the place
of the colours, the high half the picture page, and its bits 5 and 6 say how something see-through mixes. While the map is drawn a copy lies at
`0x1F800114`; at other times something else may be there.

**How a piece is drawn** (`80143958`, `80144800`, `80145D90`): only if its first triangle turns one way or its second the other, so the backs of
walls are left out. A tile's picture is turned by bits 2 and 3 (which corner of the ground gets its first corner) and mirrored by bit 1. The colours
of the corners have five bits each with red on top, and 16 leaves the picture as it is. A model's colours are 8 bytes for each face at C + (u16 at
C + 4 + 2 · set), C being the file + (u32 at +0x128). With bit 2 of its flags a model is hidden from some sides: the byte at +0xB has a bit for each
eighth of a turn, asked with ((turn + 0x100) & 0xFFF) >> 9 (`80149EE0`).

`src/bof4_scene.cpp` reads all of this too, for the map in the Guide.

**Room:** the map may have 1,024 pieces in a picture (`0x1F800076`), 1,496 where byte +0x82 of the camera's record is set. `0x1F800064`
counts them, `0x1F80006C` is where the next one goes. At 1,024 the drawers go on at `0x1F800080`. Kyria at 48:9 needs up to 1,842, so in
wide pictures `src/bof4_smooth.cpp` lets the map go on in the room of the other picture (`8011E168`, `8012B168`), as long as the console is not
still drawing from it (bit 24 of `1F8010A8`; it never was). Otherwise the map gets the end of the room for people and effects (`80024000`,
`8002D000`: 36 KB each, seldom more than 12 used).

`src/bof4_light.cpp` builds the place once more from this file and draws it as the sun sees it; that is where the shadows come from. Which places
lie under the open sky is a list in the same file. What the light has to mind:

- **People are drawn before the map**, and only then is the camera of this picture sure. Their place in the world is worked out in
  `bof4_light_list()`, at the very end. With the camera of the picture before, everyone was off by half a step while walking, and flashed.
- **People** come to the light in a small picture, one dot for each (`who_picture()`), 25 at most. It never guesses from the shape who is
  a person: a rock that faces the camera looks just like one.
- **Sides turned away from the sun** get one even tone. What the sun sees cannot tell how dark they are: a thin piece lets the light
  through and a thick one does not, which drew triangles on the rocks of the Cliff (map `0414`). And the more the light only grazes a
  side, the more room it needs before it shades itself: there a small dent throws a long shadow.
- **What the map has is not always what is drawn:** treetops over somebody are left out. So the distance has to come from the
  picture, never from the map.
- **The pictures in between** (smooth motion) mix the camera and the places, but not how far a person's picture is away. `u_sun.w` is 1 plus
  how far the camera went, and a person may be off by that much more.
- **Where the map has no more squares** there is one plain colour behind it. If that is water (`sea()` in the shader: blue or green, and the
  same all round), it gets waves and shadows like the rest, or the water would end in hard triangles.

## Picture files **(ours)**

An `.EMI` begins with the number of its parts, then from +0x10 on 16 bytes for each: size, address, two unused, kind. The parts follow
from 0x800 on, each at a multiple of 2,048. What a part is:

- **Kind 3: pictures**, in squares of 32 words by 32 rows. The address says where in video memory: bits 24 to 29 how far right (times 32
  words), bits 16 to 20 how far down (times 32), bits 8 to 13 how many squares side by side.
- **Kind 0 at `0x80036000` + 0x200 n: colours** for row 240 + n, sixteen sets of 16 or one of 256; from `0x80038000` on for row 496 + n.
- **Kind 0 at `0x80069800`**: the map. +0xE4 32 pages (bits 0 to 3 times 64 words, bit 4 times 256 rows, bit 6 the second 16 rows of colours,
  bit 7: 256 colours), +0x104 their 32 colours (low half the row, high half times 16). Skies are often pages that no floor or wall uses, or not
  in the list at all.
- **Kind 0 at `0x8004E000`: who is there**: how many, then 8 bytes each: number, first set of colours, 256 colours or 16, page, first row.
- **Kind 0 at `0x8003E000`: their movements**: frames of pieces of 7 bytes: x, y, u, v, width, height, mirrored.

Spells are 202 files `BMAGIC/MAGICnnn.EMI`, by the number of the skill; 122 have pictures. One two squares wide has 16 colours, others 256
(but not `020` and `021`). Its colours stand right before or after it in the file.

People come packed; `8013B57C` puts them in line: width, height, how (0 plain, 1 five bits a dot, unpacked by `8013B30C`, 2 Lempel-Ziv with a
window of 512 bytes, `8013B404`). Those of the party are in `PLAYER` and `BPLAYER`.

The letters are at (960, 0): cells of 8 by 8 from row 0, 56 and 224 on, of 8 by 12 from row 64 and 112 on, icons of 12 by 12 from row 232 on, with
the colours of row 240. Windows, words of the menus and faces are at (832, 0), colours in rows 241 and 511; six files bring different ones
(`BTLEND`, `AB000_00`, `CAMP`, `MSHOP`, `LOT_SHOP`, `SGAMEN`). What lies behind the menus is at (320, 0), 256 colours, row 254: a quarter of a picture, in pieces.
`ART00` to `ART13` are drawings of 256 by 192.

A picture is a chain from the top of one of two tables of 1,024 layers (`0x80114A90`, `0x80115B14`). Behind the last packet of a picture
the memory still holds packets of the pictures before, even of other maps: only what the chain leads to is drawn.

## Memory

| Address | What |
|---|---|
| `80114850`, `80114870` | game mode; what the field is doing (0 walking, 2 message, 4 changing map) |
| `80116B20` | the game's tick counter |
| `8011C998` | the file being loaded: number, part; +4 and +5 the places on the queue to take from and to fill, +6 state (1 start, 2 reading, 3 all read, 4 done), +0x14 ticks without a sector, +0x1C the places, 0x80 for a free one **(ours)** |
| `8011C944`, `8011C946`, `8011C954` | map, section, the map's data |
| `80116FB0` | the party on the map, 0xFC bytes each. +4 state (1 standing, 8 idle), +0x4C facing |
| `801172AF`, `801172A7` | who leads; steps left to the next battle |
| `801172AA` | what the field may not do now: bit 0x40 no walking, 0x800 dizzy, 0x2000 no random battles **(ours)** |
| `8011AD88` | the order they walk in, the leader first **(ours)** |
| `8011B898` | what a map keeps for itself: the group that waits; at the dam's flywheel +2 it wants a push, +3 it got one, +4 strength left, +6 speed; at the wharf `801F2604`, a word for each jar and barrel **(ours)** |
| `8011B63C` | which chests are open, one bit each **(ours)** |
| `8011B65C` | which hiding places have been found, one bit each **(ours)** |
| `8011B674`, `8011B678` | not the game's: a mark and the number of this playthrough, for the files of the map. The bits of the hiding places would reach to here, but there are 39 of them. In 240 saves nothing else was ever in these bytes |
| `8011936D` | the world map: 3 while walking, 5 with the big map open **(ours)** |
| `801172B0`, `801192CC` | people (32 of 200 bytes) and things (32 of 156 bytes) on the map |
| `8013818E` | camera angle, 0x200 for each eighth of a turn |
| `8011A94A` | bit 0: the compass is put away, for a menu or while digging in the sand; bit 1: it begins anew |
| `8011DECC` | the open message box |
| `8011DF48`, `8011DF4C` | experience and money of this battle, all together **(ours)** |
| `8011DED4` | battle state: +0 phase, +6 what is being chosen, +14 for whom, +15 command cursor |
| `801148D0`, `801148D2`, `801148E6` | the opening: 2 the movie, 1 the title; 1 "press start", 2 the menu, 3 further in; its cursor: 0 new game, 1 load game, 0x80 option **(ours)** |
| `8011BF9C`, `8011BFB1`, `8011BFB2` | memory cards: 1 and 1 choosing a card, 3 and 0 choosing a file, 3 and 1 the question about it, 0 not there; which card; which file, 0 to 14 **(ours)** |
| `80116D84` | what each button is for, two bytes each: yes, back, act, menu, dash, turn left, turn right |
| `801C6EC0`, `801C79B8` | enemies (0x1C8 bytes each) and party in battle (0x1A4 bytes each) |
| `800FAE9C`, `8011B728` | world map: the places (20 bytes each), the one the party is at |
| `8011A94C` to `8011C04B` | **everything a save holds**, 0x1700 bytes. In a save file it follows the 0x180-byte card header unchanged |
| `8011AD80`, `8011AD90` | money; play time (hours, minutes, seconds, frames) |
| `8011B67C`, `8011B738` | battles; enemies defeated: the game's own counts, kept in the save **(ours)** |
| `8011B684`, `8011B688`, `8011B73C` | things found without a chest; chests opened; nights rested, in the tent or an inn **(ours)** |
| `8011B68C` | how many faeries are in the village **(ours)** |
| `8011B694`, `8011B734`, `8011B760` | hits of the best combo, one byte; its damage; the biggest blow **(ours)** |
| `8011B764`, `8011B780` | game points; 32 bytes of the save that no code uses: the port's own numbers ([STATS.md](STATS.md)) **(ours)** |
| `8011B6B4`, `8011B7D0` | party order; story flags |
| `8011B6BC`, `8011B6C4` | the insurance: a byte for each of the eight policies (bit 0: it runs), and what each has taken of the money won, 4 bytes each **(ours)** |
| `8011B6E8` | 14 bytes of the save that no code uses: the port's notes for Archipelago **(ours)** |

## Not mapped yet

The raft from within, which fish lives where, and the rest of Fou-Lu's part.
