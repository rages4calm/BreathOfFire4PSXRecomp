# Linux and Steam Deck

The same game and the same Companion as on Windows. **It is new:** the programs are started on six distributions in our tests, without a disc. A first player had 0.1.0 running on a ROG Ally with SteamOS. How it does on a Steam Deck, nobody has told us yet.
Please [say how it went](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/new?template=device.yml).

You need a 64-bit PC, a system with glibc 2.29 or newer (from about 2019 on) and OpenGL 3.3. Nothing else has to be installed; .NET is inside.

**AppImage:** put `BreathOfFire4-x.y.z-Linux-x64.AppImage` where you want the game, make it executable and open it. [Where the game is](#where-the-game-is).

**Zip:** unzip `breathoffire4-x.y.z-linux-x64.zip` into a folder you can write to and start `Breath of Fire IV Companion`.

**Steam Deck:** in Desktop Mode, add either of them to Steam as a non-Steam game. The Companion works with a controller.

## Where the game is

An AppImage cannot be written to, so the first start puts the game, about 260 MB, in the folder **Breath of Fire IV Recomp** beside the AppImage. Saves and settings are in it too. Where nothing can be written beside the AppImage, it goes to `~/.local/share/breath-of-fire-4-recomp`.

**To move it, to an SD card for example:** Companion, page **Disc**, **Move the game**, and choose a folder. Everything comes along, the Companion starts again from there, and the old folder is removed. The drive must allow programs to start from it: ext4 and btrfs do, as on a card formatted by the Steam Deck.

What stays in your home folder is small: the Companion's own choices and its save backups in `~/.local/share/CompanionGames`, and `~/.local/share/breath-of-fire-4-recomp.place`, which says where the game is.

After an update from the page **Updates** the version before stays beside the new one until you delete its folder. Opening a newer AppImage instead replaces it.

## Reading aloud

**Read aloud** uses the desktop's own voice (`spd-say`, from speech-dispatcher). Captions work without it.
