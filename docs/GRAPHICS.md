# New graphics

Four switches make the maps look as if they had been made today. They are on the page **Picture** of the Companion and in the game's own settings (Esc). All are off until you turn them on, and each works without the others, so you can mix them and compare on the spot.

![Two places, each twice: the original on the left, everything on the right](images/new-graphics.jpg)

Left the original, right all switches and the HD pictures.

| Switch | What it does | Where |
|---|---|---|
| **Sunlight and shadows** | Real shadows of houses, trees and people, darker corners | Windows, Linux |
| **Living grass and water** | Blades of grass that stand up and bend in the wind, moving water, grain on sand and earth | Windows, Linux |
| **Wind in the trees** | The treetops sway a little | Windows, Linux |
| **New trees and plants** | Trees, bushes, ferns, grass and flowers made anew, leaf by leaf | Windows, Linux, Android |

They go well with the [HD pictures](HD.md), which give people, monsters, houses and faces four times the detail.

## What you need

- **Steady 3D**, on the same page, for the light, the grass and the wind. It is off until you turn it on, and the switches say so.
- **A good graphics card** for the sunlight and the grass. They are worked out for every dot of the picture, so a lower **3D sharpness** makes them lighter for the card.

## What stays as it was

- Rooms, caves, places at night and the blizzard: no sun, no grass and no wind there. Each place under the open sky was chosen by eye. If one is missing, or one should not be there, please [tell us](https://github.com/rages4calm/BreathOfFire4PSXRecomp/issues/new/choose).
- Where you can walk, what you can find, and everything else in the game. These switches change only the picture.

## New trees and plants

They are made once on your own PC or phone:

1. In the Companion, open the page **Picture** and press **Make the new plants**. It reads your disc and takes about half a gigabyte. On a PC it is done in a minute or two, on a phone it can take ten minutes or more. You can close the Companion and go on another time. With a `.chd` it does not work: choose the `.cue` with its `.bin` files, on Android the big `.bin`.
2. Turn **New trees and plants** on. Turned on while you play, they show from the next place you enter.

The leaves and the bark are modelled for this port. Your own disc says where each plant is, how it is shaped and which colours it has, so a red maple forest stays red and a pine stays a pine. No plant of the game is in the download.

They work with and without HD pictures: with both on, the plants are the new ones and everything else is HD. They sway with **Wind in the trees**, and throw shadows with **Sunlight and shadows**. Flowers and grass that are painted on the ground stay as they are; **Living grass and water** is for those. Some dead trees, water lilies and flower pots are still the game's own.

**Delete the new plants**, on the same page, frees the room again.

## Where the pictures come from

The grass, the water and the light are small programs for the graphics card. They take their colours from the picture below them, so every place keeps its own look. The leaves and the bark for the new plants are modelled with [Blender](https://www.blender.org), from nothing: no pictures of the game are in them. How they are made is in [tools/plants](../tools/plants).
