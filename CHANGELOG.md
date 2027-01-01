# Changes in each version

## 0.3.4

- **Sunlight and shadows: bright pieces on rocks no longer come and go.** The light knew of nine people at once, and when the ninth place was taken it guessed: whatever stands upright is a person. So whole sides of rocks were lit like people, until somebody moved and it changed back. Now it knows
  of 25 and guesses nothing.
- **Sunlight and shadows: no more dark triangles and blades on rocks.** On the sides of a rock that are turned away from the sun, our light guessed from how thick the rock is, and that drew hard triangles. And where the sun only grazes a rock, small dents threw shadows much too long. Now a side
  turned away has one even tone, and dents stay quiet. Shadows of houses, trees and people are as before.
- **Smooth motion: no more white line between walls while the view turns.** A narrow wall can be in sight in one picture and show its back in the next. In the picture we draw in between it was missing, and for a sixtieth of a second you saw the sky through the gap. Worst at the Cliff. The game's own
  pictures are the same as before, dot for dot.
- **The open sea around the ship goes along evenly with Steady 3D.** The corners of its squares were still rounded to whole dots.
- Autentist sent us a screenshot of the Cliff with a full problem report ([#15](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/15)). Thank you!

## 0.3.3

- **Great spells no longer overload the graphics card.** Eraser is made of hundreds of see-through pieces, and we handed each one over by itself: about 300 jobs for one picture, where a calm scene has 20. That cost the same at every setting, so turning the settings down did not help. Now
  pieces that belong together go together: 15 jobs, and the graphics card is done in about a sixth of the time. Every place with see-through pieces gains from this, fights most of all. The picture is the same: more than 1,000 pictures compared, dot by dot.
- **Short delays in the graphics driver stay unheard.** With **Draw on a second core**, the game now runs up to six pictures ahead instead of two before it waits. A driver that is busy for a tenth of a second, as with an effect it sees for the first time, used to stop the game and its music for about as long.
- **Draw on a second core: Automatic now works on phones too.** Zanshou tried it on an Ayn Thor and the stutter was gone ([#14](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/14)). Thank you!
- **Problem reports say more:** your processor and memory, and how long the game waited for the picture. With that we can tell your processor, your graphics card and a mistake of ours apart.
- hyperspeedgx told us about Eraser and Fou-Lu's first scene, with saves and logs, which is how we found it ([#12](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/12)). That scene is the heaviest we know, and [what your computer needs](README.md#what-your-computer-needs) now says what it takes.
- **Talks can go on by themselves.** New row on the page **Comfort**: **Auto-advance text**, 1, 2, 3 or 5 seconds after a page is written out. Off by default. A button still goes on at once, questions wait for your answer, and with **Read text aloud** each page waits until the voice is done.
  Asked for by hyperspeedgx, who also asked for it in [Breath of Fire III](https://github.com/rages4calm/BreathOfFire3PSXRecomp/issues/41).
- The Companion says two more settings in Brazilian Portuguese.

## 0.3.2

- **No more short stops in sharp 3D (2x and up).** To keep the edges of tiles clean, we looked at their pictures once a second, and in some scenes up to 15 times a second. Each time the whole game waited until the graphics card had finished and handed over everything
  it had drawn. On our PC that is a thousandth of a second. In exclusive full screen or on a phone it can be long enough to see and hear. Now it never happens: counted in 78 places of the game, before and after. The edges are the same.
- **A second core for computers that need it.** Running the game, drawing the picture and handing it to the screen take turns on one core of the processor. Now each can have its own (on Linux the last two share one): a picture that comes a little late does not hold up the
  game and its sound, and the core that runs the game has about a tenth less to do. The picture stays the same. New row on the page **Display**: **Draw on a second core**. **Automatic** switches it on by itself, from the next start after the game was slow or the sound had
  gaps. On phones it is off, because nobody has tried it on a real one yet: if your phone slows down, choose **On**, restart the game and [tell us](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/new/choose) how it goes.
- A player told us of gaps in the sound at the Cliff and in Fou-Lu's first scene, which led us to both ([#12](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/12)).
- **Shadows, see-through parts and Smooth motion are drawn in fewer steps**: 5 to 23% less work for the core that draws, depending on the place.
- **If the second core does not work with your graphics driver**, Automatic goes back by itself after three starts that ended within seconds. **Off** does the same by hand.
- **New in the README:** [what your computer needs, and which settings cost the most](README.md#what-your-computer-needs).

## 0.3.1

- **Boss battles with HD pictures run at full speed again.** With HD pictures on, a big animated boss could slow the game to about half its speed and break up the sound, on any computer; a player with a very fast one sent us the log. The game kept too few finished pictures ready and built the same ones again and again. Measured in the battle with Khafu: 60 pictures a second now, 32 before. Without HD pictures nothing changes.

## 0.3.0

- **The Japanese disc works now** (Breath of Fire IV: Utsurowazaru Mono, SLPS-02728), as a player asked ([#11](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/11)): choose it on the page **Disc** and press **Play**. It is a game of its own inside the
  same download, with its Japanese text, its own buttons (circle says yes) and its own saves. Widescreen, sharp 3D, smooth motion, fast loading, cheats, map, guide and the other options work with it. What needs the English texts or the numbers of the American disc is
  greyed out: [the list](README.md#the-japanese-disc).
- **Yes and back buttons:** with the Japanese disc they start from circle and cross, and every button sign follows your choice.

## 0.2.5

- **RecompLauncher opens the Breath of Fire IV Companion now**, not the game itself: every setting, the disc check, hacks and translations, and the problem report are there, the same as from GitHub. It uses the memory cards, save states and settings you already have in RecompLauncher, right where they are; nothing is moved or copied. The short list of settings in RecompLauncher itself is gone, so the two cannot undo each other. That copy is still updated by RecompLauncher.

## 0.2.4

- **The French translation (CRHack 1.0a) plays now, from the opening on.** With 0.2.3 the opening movie was a white picture with sound ([#9](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/9)). The French disc puts the team's logo in front of the movie and has no entry for the movie in its folders, so the game looked for it in the wrong place. This time it was tried here with the real translation: the whole opening with its sound, a new game up to where you walk, the menus, a battle, and every map with all its texts. The Companion prepares the translation again by itself after the update, if the patched disc is still where it was.
- **The problem report** now says what is in the hacks and translations the Companion has prepared: names of the disc's files and numbers, nothing from the game itself.

## 0.2.3

- **Every hack and translation failed for players whose disc is one single `.bin` file.** The Companion prepared it, and then the game closed at once ("package does not target this game/image"). This was wrong in every version so far; a player found it with the French translation ([#9](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/9)). A disc in two `.bin` files always worked. What the Companion has already prepared is put right by itself, so nothing has to be added again.

## 0.2.2

- **Fan translations that make the game's files longer** can be played now. The Companion refused them until now ("This hack rebuilds the disc in a way the game cannot follow yet"), as a player found with the French one ([#9](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/9)). The longer files now go behind the end of the disc, and the game is told where they are. Tried with a test disc on which 371 files are longer: every map loads with all its texts. **The French translation itself has not been tried here yet.** If you have it, please tell us how it goes.
- If the Companion still has to refuse a hack, it names the file that is in the way.

## 0.2.1

- **The creature in the crater, near the start of the game,** came with black and striped pictures ([#10](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/10)). It is invisible there and only bends what lies behind it, and now it does. This was wrong in every version so far, on every system.
- **Android: a save state could come back with wrong pictures, and the Map page could stay black.** Some graphics drivers hand back more of the picture memory than they are asked for. We found it in an Android player for the computer (LDPlayer); whether phones do it too is not known. Quick saves are save states as well. **A save state that was already damaged stays damaged.** What you save in the game itself was never touched.
- **Music and speech from the disc:** the fix for the silent first ride now sits in the part that plays the disc, for every scene and not only for that one.
- **A Stop button** for work in the Companion that takes long: the HD pictures, the new trees and plants, and moving the game. The HD pictures and the plants go on from there the next time. Until now the only way was to close the Companion.
- **Android and Linux:** each page of the Companion opens at its top. It used to open as far down as the page before had been scrolled.

## 0.2.0

One update for everything players reported after 0.1.1: speed, sound, and the Android app. Thank you for every report!

- **Faster everywhere:** the game now needs almost a fifth less work from the processor (measured on Windows, in ten places; Linux and Android are built in the same way). A robot first played the opening and 53 places from all over the game, and the compiler then made what the game does most the fastest. There is nothing to switch on, and picture and sound are exactly the same.
- **Music that stops after a battle**, with **Loading** on Fast: on a computer that is only just fast enough, loading now holds back for a moment when the sound is about to run out.
- **Sound delay** on **Automatic** remembers what your computer needed. Before, it began anew at every start, and you heard the same gaps again.
- **The first ride on the sandflier was silent** with **Loading** on Original. Other music from the disc could be lost in the same way.
- **Loading** no longer loses pieces of a file now and then and has to wait for them again. One harbour went from 2.5 seconds of black to 1.
- **Ultrawide:** in the first ride through the desert by day, the sky with the mountains broke off on the right at 32:9 and 48:9. Now it goes on all the way round. At 48:9 the desert itself, seen from above in the same ride, ended inside the picture; now it goes on to the edges.
- **The opening movie** no longer begins with a black blink.
- **Android: Touch buttons Off** takes them away for good, for playing with a controller. The picture then takes no touch either.
- **Android: Straight into the game** starts the game as soon as you open the app.
- **Android: the back button** of a handheld opens the settings of the game, also when it is part of the controller.
- **Android: New trees and plants** can be made on the phone. The app said there was not enough room, however much was free.

## 0.1.1

Repairs of what players found in the first hours. Thank you for telling!

- **A new game** could stay black for good after you gave the hero his name. It happened with **Loading** on Fast, which is how the game comes.
- **Wide picture:** the game stopped after the Capcom logo, before the opening. It did so with every shape but the original one.
- **Text speed** on Fast or Instant: in the first scene, the two on the sandflier just stood there and nobody spoke.
- **The opening** lost about one picture in fifty, and the one before it turned black for a moment.
- **Wide picture:** in the first scene, a strip of wrong colours stood at the left of the desert's sky.

## 0.1.0

The first version, for Windows and Linux, and an Android app that nobody has run yet.

- Breath of Fire IV as a PC game, from your own American disc (SLUS-01324). Without a change in the settings it plays and looks as it did on the PlayStation, only with less waiting: the console's start-up screen is skipped, **Loading** is on Fast and **Transitions** on Quick. Choose **Original** in both, on the page **Comfort**, to have the old pace back.
- **Breath of Fire IV Companion**, the launcher: choose your disc, change every option, set keys and controller, back up saves, make a problem report. Its menu sounds are the game's own, read from your disc. In English or Brazilian Portuguese.
- **Settings in the game:** press Esc, or both sticks on a controller. The same options as in the launcher, and save states. It opens where you left it. Quick save and quick load can have a button of the controller each.
- **Picture:** 3D up to 16 times as sharp, without the dark dots along roofs and cliffs that usually come with it, steady 3D, smooth edges, texture filters, old-screen looks, brightness and colour. Widescreen up to 48:9 that shows more of every map and battle and lets the great spells fill the whole screen, and smooth motion at 60 pictures a second.
- **HD pictures** with four times the detail, made on your PC from your own disc. They stay while a spell darkens the place or a scene fades. Windows and Linux only.
- **New trees and plants:** every tree, bush, fern and tuft of grass made anew, leaf by leaf, in the colours of the originals. Made once on your PC from your own disc, in a minute or two. Windows and Linux only.
- **Sunlight and shadows, living grass and water, wind in the trees:** three switches of their own, for places under the open sky. They need a good graphics card. Not on Android.
- **Camera:** turn it freely with the right stick, and see through walls that hide you.
- **Comfort:** faster battles, text and loading, enemy HP, saving anywhere, running without holding the button and twice as fast, quick transitions where a button ends battle messages and the night at an inn, skipping the opening, clearer descriptions, a bag that sorts itself, yes and back buttons the way you like them, less flashing, and filters for people who see colours differently.
- **Auto save** when you close the game, or leave the app on Android, and straight back there at the next start. It has a place of its own beside your slots, and closing at Game Over keeps the one from before. Off until you choose it.
- **Mouse:** point and click in the menus, in shops and in battle; walk, talk and turn the camera with it. New, and only tried with a simulated mouse.
- **Easier, if you want:** fewer random battles, more experience and money, health and AP that come back, items that stay, sure drops, the highest numbers in battle, enemies that fall in one hit.
- **Guide** that reads your own game: what to do next in the story, game points, dragons, masters and chests. If you like, it reminds you after loading. It can tell you how many chests a place still has, or only where they are gone for good later. Hints for the small games, five of which can play themselves.
- **Map** of every place you have seen, drawn from the game's own ground and houses, turned the way you look: where you stand, the ways out, chests and the hiding places you found. It fills in as you walk, for each save on its own. Press M, or a stick of the controller if you choose one.
- **Read aloud** by a voice of your computer, and captions.
- **Your own music and pictures:** music packs with a jukebox of all 96 songs, and picture packs.
- **Lifetime numbers** of each save and of everything you play, and a **speedrun timer** with splits.
- **RetroAchievements** in Casual mode. New, and not yet proven with a real unlock.
- **Randomizer** with own saves for every seed. Each part was tried in the game by a robot; nobody has played a whole shuffled game yet.
- **Archipelago:** the client is in the game, and the launcher takes you into a room. New: nobody has finished a room yet.
- **Uncut English:** two cut scenes, the skill Identify and the Dengeki Store, each with its own switch.
- **Hacks and languages** from patches you bring yourself. Tried with Better Descriptions, Cancel Button is Circle, Identify and the German translation.
- **Fast-forward** and **rewind**.
- **Android:** an app with the Companion and touch buttons that say what they do where you are. Built and tested in parts on a computer, never on a phone.

Not tried by a person yet, and not with a real controller: a robot played the story from the first scene to both endings, with weakened enemies.
