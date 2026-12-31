# Every setting

All of them are in the Companion and in the menu of the game (**Esc**). The choice in **bold** is the one it starts with, and it is
nearly always the original. **¹** only with the American disc: it needs that disc's English texts or numbers. This page is written by `tools/make_settings_doc.py`.

## Display

| Setting | Choices | What it does |
|---|---|---|
| Full screen | **Window** · Full screen · Exclusive | A window, the whole screen, or exclusive full screen. Alt+Enter switches it in the game too. |
| Window size | **Fit the screen** · 640 · 960 · 1280 · 1600 · 1920 · 2560 · 3840 | How wide the window is when it opens. |
| VSync | **On** · Off · Adaptive · Variable refresh | Waits for the monitor, which stops the picture from tearing. Variable refresh is for G-Sync and FreeSync monitors. |
| Scanlines | **Off** · On | Dark lines between the rows of the picture, as on an old television. |
| Scanline strength | 25% · **50%** · 75% · 100% | How dark the lines are. |
| Screen look | **None** · Curved television · Arcade monitor · Handheld · Painted | Old screens. A curved television in the dark, an arcade monitor, a handheld's screen, or a picture as if painted. |
| Brightness | 70% · 80% · 90% · **100%** · 110% · 120% · 130% · 150% | Lifts or lowers the dark parts of the picture. |
| Colour | 0% · 50% · 75% · **100%** · 115% · 130% · 150% | How strong all colours are. 0% is black and white. |
| Whole-step size | **Off** · On | Makes the picture 2, 3, 4... times as big and never in between, so all pixels are the same size. Leaves a black border. |
| Smooth scaling | **Off** · On | Softens the finished picture when it is stretched to the window. Off keeps hard pixel edges. |
| Draw on a second core | **Automatic** · On · Off | One core of the processor draws the picture while another runs the game, so the game waits less. The picture stays the same. Automatic: on a computer, on from the next start after the game was slow or the sound had gaps; on a phone, off. A change needs a restart. |

## Picture

| Setting | Choices | What it does |
|---|---|---|
| Picture shape | **Original (4:3)** · Original, stretched (16:9) · Wide (16:9) · Ultrawide (21:9) · Super ultrawide (32:9) · Three screens (48:9) · Match the window | Wider shows more of the maps and battles at both sides. Menus and movies stay as they are. |
| Smooth motion | **Original (30)** · Smooth (60) | The game draws 30 pictures a second. This draws the ones in between, so walking and fights look smoother. The game itself runs as always. |
| Free camera | **Off** · On | The right stick turns and tilts the view while you walk about. L1 and R1 turn it as before and put it straight again. Some rooms can only be seen from one side. |
| Compass | **In the corner** · Farther in · Hidden | The one that shows which way you look. In a wide picture it moves to the corner, or stays where the corner of the old picture was. |
| See-through walls | **Off** · On | A wall or roof that hides the one who walks in front fades around them. |
| 3D sharpness | **Original** · 2x · 3x · 4x · 5x · 6x · 8x · 12x · 16x · Match the screen | Draws the 3D world with more detail. The original is what the PlayStation did. Higher needs a faster graphics card. |
| Smooth edges | **Off** · On · High quality | Softens stair-steps on the edges of 3D shapes. |
| Steady 3D | **Off** · On | Stops the 3D world and the people in it from wobbling when the camera moves. The PlayStation rounded every corner to a whole pixel. |
| Straight textures | **Off** · On | Stops floors and walls from bending near the camera. |
| Glow | **Off** · A little · Some · A lot | Light from bright parts of the world spreads a little. Menus and letters stay sharp. |
| Texture filter | **Original pixels** · Smooth · Smooth, ground only · Redrawn edges (xBR) | Smooths the pictures on the 3D world and the sprites. |
| HD pictures | **Off** · On | People, monsters, places, faces, menus and letters with four times the detail, made from your own disc. They have to be made once, in the Companion: Picture, Make the HD pictures. Turned on while you play, they show from the next place you enter. A picture pack you chose is used instead. |
| Sunlight and shadows | **Off** · On | Under the open sky houses, trees and people throw real shadows, and corners are darker. Needs Steady 3D and a good graphics card. |
| New trees and plants | **Off** · On | Trees, bushes, ferns and flowers made anew from leaves and bark modelled for this port, in the colours of the originals. They have to be made once, in the Companion: Picture, Make the new plants. Turned on while you play, they show from the next place you enter. Works with and without HD pictures. |
| Living grass and water | **Off** · On | Under the open sky blades of grass stand up and bend in the wind, water moves, and bare ground has grain. Needs Steady 3D and a good graphics card. |
| Wind in the trees | **Off** · On | Under the open sky the treetops sway a little. Needs Steady 3D. |
| Dithering | **Original** · Fine · Off | The fine dot pattern the PlayStation used to hide colour steps. |
| Movie filter | **Original pixels** · Smooth · Sharp · Bicubic | Smooths the movies, which are smaller than the screen. |

## Sound

| Setting | Choices | What it does |
|---|---|---|
| Volume | Off · 10% · 20% · 30% · 40% · 50% · 60% · 70% · 80% · 90% · **100%** | How loud the whole game is. |
| Music volume | Off · 10% · 20% · 30% · 40% · 50% · 60% · 70% · 80% · 90% · **100%** | How loud the music is, beside the game's own volume. A music pack follows it too. |
| Sound effects volume | Off · 10% · 20% · 30% · 40% · 50% · 60% · 70% · 80% · 90% · **100%** | How loud everything that is not music is: steps, hits, doors, menus and battle cries. |
| Cleaner sound | **Off** · On | Mixes the music and sounds with more precision than the PlayStation did. |
| Sound delay | **Automatic** · 40 ms · 60 ms · 80 ms · 120 ms · 180 ms (safest) | How long a sound waits before you hear it. Shorter fits the picture better. If the sound crackles or drops out, choose a longer one. A change needs a restart. |

## Comfort

| Setting | Choices | What it does |
|---|---|---|
| Battle speed | **Original** · 2x · 3x · 4x | How fast attacks and magic play out. Choosing commands and the music keep their speed. |
| Text speed | **Original** · Fast · Instant | How fast people talk. Original is what you choose in the game's own menu. Pauses in a scene stay as they were written. |
| Auto-advance text | **Off** · After 1 second · After 2 seconds · After 3 seconds · After 5 seconds | Talks go on by themselves, this long after a page is written out. A button still goes on at once, and questions wait for your answer. With Read text aloud it waits for the voice first. |
| Enemy HP | **Original** · Always a bar · Bar and number | What you see of an enemy while you choose whom to attack. The game shows a bar, and a ? for some. |
| Loading | Original · **Fast** | Fast leaves out the wait for the disc drive, so the start, doors, menus and battles come sooner. Speech and movies keep their time. Original waits as long as the PlayStation did. The game counts on while it waits, so random battles can come at other steps. |
| Transitions | Original · **Quick** | Quick makes the dark at doors and around the menu shorter and turns pages faster, and a button ends messages in battle and the night at an inn or in the tent. Scenes of the story keep their time. |
| Descriptions ¹ | **Original** · Clear | What the menus say about equipment. Clear tells the rules of the pieces that keep something to themselves, such as the Cursed Sword and the Rigs, in our own words. |
| Masters' lessons | **Visit them** · From the Guide | From the Guide: when you have what a master asks for and somebody studies there, the page Guide of this menu gives you the lesson without the walk. You have to have met the master. |
| Shift | **As in the game** · From the start | The game's own way to travel at once: SELECT on the world map, then a place where the party has been. It is taught late, in Shyde. From the start: it is open from the beginning, for places you have been to since this is on, as far as the open roads lead. |
| Chests left | **Say nothing** · Where they go for good · On every map | Says how many chests are still shut when you walk into a place. Where they go for good: only where the story closes the place or takes the chests away later. The Guide has the count for every place. |
| Opening | **Play** · Skip | Skip goes straight to the title. Any button also ends the opening movie while it plays. |
| Running | **Hold the button** · Always · Always, twice as fast | Always runs without holding the button; holding it walks instead. |
| Save anywhere | **Off** · On | Save in the game's own menu works wherever that menu opens, not only on the world map. Save states work everywhere without this. |
| Bag in order | **Off** · On | Sorts the bag whenever the menu, a shop or a battle opens: weapons by who carries them, armor by kind, the strongest first, everything else in the game's own order. |
| Reduce flashing | **Off** · On | Darkens the picture when a large part of it flashes. Lowers the risk for people sensitive to light, but cannot promise the game is safe. |
| Colour filter | **None** · Red-blind (protanopia) · Green-blind (deuteranopia) · Blue-blind (tritanopia) · See as red-blind · See as green-blind · See as blue-blind | Moves colours that are hard to tell apart. The last three show others what it is like. |
| Filter strength | 25% · 50% · 75% · **100%** | How far the colours are moved. |

## Reading

| Setting | Choices | What it does |
|---|---|---|
| Read text aloud ¹ | **Off** · On | A voice of your computer reads conversations, questions, shop talk, battle messages and level-ups. The next page cuts it off, and the game never waits for it. |
| Voice ¹ | what is there on your computer | Every voice installed in Windows. More can be added in the Windows settings under Time & language, Speech. On Linux the desktop chooses the voice. |
| Voice speed ¹ | Slow · **Normal** · Fast · Fastest | How fast the voice reads. |
| Voice volume ¹ | 10% · 20% · 30% · 40% · 50% · 60% · 70% · 80% · 90% · **100%** | How loud the voice is, beside the game's own volume. |
| Captions ¹ | **Off** · On | Shows the same text once more in large plain letters, above or below the game's own box. Works with or without the voice. |

## Game

| Setting | Choices | What it does |
|---|---|---|
| Mouse | **Off** · On | Point at a line in any of the game's menus, or at an enemy, and click. A right click goes back. On a map, click to talk or act, hold the left button to walk and right click for the menu. The wheel turns the camera, scrolls lists and changes numbers. |
| Straight into the game | **Off** · On | Opening the app starts the game at once. When you leave the game, the Companion is there as before, with every setting. Only on Android. |
| Touch buttons | Off · **On** | The buttons on the screen. Off takes them away for good, for playing with a controller, and the picture takes no touch either. Android's own back button or back swipe still opens this menu, where a finger works and you can turn them on again. Only on Android. |
| Yes and back buttons | **As on the disc** · Cross yes, circle back · Circle yes, cross back | Which buttons choose and go back. The American game uses cross and triangle, the Japanese one circle and cross. The third button takes over what is left, and every button sign in the game changes with them. |
| Guide | **Off** · In this menu · Also tell me | Two pages in this menu that read your game. Guide: what to do next, your game points, which dragons and masters you have, where the others are and what they ask for. Map: every place you have seen, with its chests and ways out. The M key opens the map at once. It can also say what is next after loading, and when a master has something new to teach. |
| Map button | **Off** · Press the left stick · Press the right stick | Opens the map at once when you press a stick of the controller, and closes it again. On a keyboard the M key does that, unless you gave M to another button. |
| Lifetime numbers | **Off** · On | Counts battles, enemies, steps, fish and more, for each save and for all you ever play. A page in the settings menu shows them. |
| Speedrun timer | **Off** · Real time · Game time · Both | Times a run and splits at each fight of the story. Real time is the clock on the wall, game time counts the console's own frames. |
| Timer starts with | **A new game** · Any save | Loading a save during a run goes on with it. A save state, rewinding or anything on the page Cheats, Shift from the start or lessons from the Guide makes a run practice: it still times but sets no record. |
| Splits | **All story fights** · My own list | Every fight of the story in any order, or your own list from "speedrun", beside the game. An example is written there when the timer is first turned on. |
| Timer on the picture | **Top right** · Top left · Bottom right · Bottom left · Hidden | Where the clock stands. The settings menu shows the run either way. |
| Small games | **Say nothing** · Tell me how · Play themselves | The games within the game, such as the crane, the raft or the tavern in Sarai. Says in a few words how each one is done when it begins. The tavern, the broker, the wheel at the Dam, the crane and the contest on the mast can also play themselves. |
| Auto save | **Off** · Save on exit · Save and resume | Keeps the moment when you close the game, and on Android when you leave the app, in a place of its own. Save and resume also goes back there at the next start; Restart the game in the settings menu brings the title screen. Your slots and the game's own saves stay as they are. |
| Stick dead zone | 10% · 15% · 20% · **24%** · 30% · 40% · 50% | How far the stick must be moved before it counts. Raise it if you walk without touching anything. In the Companion it is on the page Controller. |
| Skip the start-up screen | Off · **On** | Goes straight to the game instead of the console's start-up screen. |
| Fast-forward speed | 1.5x · 2x · 3x · **4x** · 5x | How fast the game runs while you fast-forward (Tab, or Select and L1 unless you change it below). There is no sound meanwhile. |
| Fast-forward button | **Hold** · Press once | Hold it down, or press once to start and once more to stop. |
| Controller: save states | Off · Select + L1 · **Select + R1** · Select + L2 · Select + R2 · Select + left stick · Select + right stick · Select + triangle (Y) · Select + square (X) · Press the left stick · Press the right stick · Press the touchpad · Back button, upper right · Back button, upper left · Back button, lower right · Back button, lower left | What to press on a controller for the save states. A single press of a stick is easier than two buttons at once. In the game's own settings (Esc) you can press the button you want instead, also one that is not in this list. |
| Controller: quick save | **Off** · Select + L1 · Select + R1 · Select + L2 · Select + R2 · Select + left stick · Select + right stick · Select + triangle (Y) · Select + square (X) · Press the left stick · Press the right stick · Press the touchpad · Back button, upper right · Back button, upper left · Back button, lower right · Back button, lower left | One press keeps the moment, in a place of its own beside the save states, and takes the place of the last quick save. In the game's own settings (Esc) you can press the button you want instead, also one that is not in this list. |
| Controller: quick load | **Off** · Select + L1 · Select + R1 · Select + L2 · Select + R2 · Select + left stick · Select + right stick · Select + triangle (Y) · Select + square (X) · Press the left stick · Press the right stick · Press the touchpad · Back button, upper right · Back button, upper left · Back button, lower right · Back button, lower left | One press goes back to the last quick save, without a question. In the game's own settings (Esc) you can press the button you want instead, also one that is not in this list. |
| Controller: fast-forward | Off · **Select + L1** · Select + R1 · Select + L2 · Select + R2 · Select + left stick · Select + right stick · Select + triangle (Y) · Select + square (X) · Press the left stick · Press the right stick · Press the touchpad · Back button, upper right · Back button, upper left · Back button, lower right · Back button, lower left | What to press on a controller to fast-forward. In the game's own settings (Esc) you can press the button you want instead, also one that is not in this list. |
| Rewind | **Off** · On | Keeps the last seconds of play so you can step back. Uses more memory, and on an older computer some speed. |
| Rewind length | Short · **Normal** · Long · Longest | How many steps back are kept. |
| Controller: rewind | Off · Select + L1 · Select + R1 · Select + L2 · Select + R2 · Select + left stick · **Select + right stick** · Select + triangle (Y) · Select + square (X) · Press the left stick · Press the right stick · Press the touchpad · Back button, upper right · Back button, upper left · Back button, lower right · Back button, lower left | What to press on a controller to rewind. In the game's own settings (Esc) you can press the button you want instead, also one that is not in this list. |

## Cheats

| Setting | Choices | What it does |
|---|---|---|
| Random battles | None · A quarter · Half · **Original** · Twice · 4 times | How often enemies attack while you walk. Bosses and battles of the story always happen. |
| Experience | None · **Original** · 2x · 4x · 8x · 16x | How much experience a battle gives. |
| The fallen learn too | **Nothing** · Half a share · A full share | What somebody who is down when a battle is won still learns from it. The others get no less. Those who waited behind always learn, that is the game's own way. |
| Zenny | None · **Original** · 2x · 4x · 8x · 16x | How much money a battle gives. |
| Party health | **Original** · Full after every battle · Nobody falls | Full HP after every battle, or nobody can be knocked out at all. The few battles that the story decides keep their own rules. |
| AP | **Original** · Never runs out | AP is always full, so magic, skills and dragon forms can be used without end, in battle and in the menu. |
| Enemies | **Original** · Fall at one hit | Any hit of yours that hurts an enemy finishes it, bosses too. The few that the story keeps standing stay as they are. |
| Used items | **Used up** · Stay in the bag | Whether an item is gone once it is used, in battle, in the menu and at the camp. What you sell, trade, plant or fish with is always gone. |
| What enemies leave behind | **By chance** · Always | Always: a beaten enemy leaves everything it carries. |
| Steal and Pilfer | **By chance** · Always | Always: the two skills never miss when an enemy has something that can be taken. Some enemies carry nothing. |
| Max stats | **Off** · On | In battle everyone has 999 power, defense, agility and wisdom. HP and AP stay, and the menu keeps showing the real numbers. Nothing of it goes into your save. |
| Small games pay | **What you earn** · Always the most | The most game points, however well you do. Game points let Ryu's dragons grow. You still have to play to the end, and what else you win stays as it is. |
| Add items and skills | **Off** · On | While you play, this page of the in-game settings gets lists of every item, weapon, armor, accessory and learnable skill. Choose one and you have it. What you add stays in your save. No achievements meanwhile. |

## Uncut

| Setting | Choices | What it does |
|---|---|---|
| Cut scenes ¹ | **Off** · On | Brings back what was cut from two scenes: a joke at a guarded gate, and a killing in a castle late in the game. Safe with old saves. |
| Dengeki Store ¹ | **Off** · On | Opens a cut shop with a lottery, in a wood south-west of Mt. Glom, once you know the way to the mountain. In English. Safe with old saves. |
| Scias can Identify ¹ | **Off** · On | His cut skill: shows an enemy's HP, treasure and what hurts it. Red is weak, blue is strong. Safe with old saves. |

## Randomizer

| Setting | Choices | What it does |
|---|---|---|
| Randomizer ¹ | **Off** · On | A new game with everything below shuffled. Your normal saves are not used and not changed. Achievements are off. |
| Seed ¹ | text | The same seed with the same choices is the same game for everybody. Any text. Empty: the game makes one up. |
| Chests ¹ | Off · **On** | What lies in the 167 chests. |
| Hiding places ¹ | Off · **On** | What lies in the 39 places to search: barrels, cupboards, corners. Together with the chests, things move between both. |
| Shops ¹ | **Off** · On | What the shops sell. A weapon shop still sells weapons, and each thing keeps its price. Three shops with rare goods stay. |
| What enemies leave behind ¹ | **Off** · On | Each kind of enemy leaves other things behind. Meat, straw and scrap stay with those who have them: people ask for them. |
| Spells learned by level ¹ | **Off** · On | Your friends learn each other's spells: healing in place of healing, attacks in place of attacks. What they can do from the start stays. |
| What masters teach ¹ | **Off** · On | The 39 lessons of the masters change places. What a master asks for stays. |
| Who fights together ¹ | **Off** · On | The enemies of a place stand together in other groups. No enemy leaves its place, so its strength stays fair. Bosses stay. |
| Music of places ¹ | **Off** · On | Towns, dungeons and the world map play each other's songs. Battles and scenes keep their own. |
| Spoiler file ¹ | **Off** · On | Writes what lies where into spoiler.txt in the save folder of the seed. |

## Archipelago

| Setting | Choices | What it does |
|---|---|---|
| Archipelago ¹ | **Off** · On | The room decides what lies in chests, in hiding places and where seven things of the story were, and keeps saves of its own. The randomizer and achievements are off meanwhile. |
| Server ¹ | text | Address and port as your room's page shows them, for example archipelago.gg:12345. |
| Slot name ¹ | text | Your player name in the room, exactly as in your YAML file. |
| DeathLink ¹ | **Off** · On | When your party falls in battle, everybody with DeathLink falls, and the other way round. The room's own choice counts when you connect. |

## Packs

| Setting | Choices | What it does |
|---|---|---|
| Picture pack | what is there on your computer | New pictures for people, places and menus. Each folder in "pictures", beside the game, is one pack. A change shows from the next place you enter. |
| Collect pictures | **Off** · On | For making a pack: every picture you come across is saved in "dumps" in the pack's folder, or in "pictures/My pack". |
| Music pack | what is there on your computer | Other recordings in place of the game's music. Each folder in "music", beside the game, is one pack. Songs a pack does not have are played by the game. |

## RetroAchievements

| Setting | Choices | What it does |
|---|---|---|
| Use RetroAchievements ¹ | Off · **On** | Unlocks achievements while you play, once you are signed in. Without a sign-in the game never contacts the site. Casual only: save states and rewind rule out Hardcore. |
