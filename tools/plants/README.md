# Leaves and bark of the new plants

`leaves.py` models twelve kinds of leaves with [Blender](https://www.blender.org), `bark_height.py` and `bark.py` a piece of bark, all from nothing. `join.py` puts them into the two pictures the Companion has inside (`launcher/hd/plants/leaves.png` and `bark.png`). Each file says at its top how to run it.

`launcher/hd/plants/plants.txt` says where the plants are on the player's disc, and which kind of leaf fits: places and sizes only, nothing of the pictures. The Companion does the rest on the player's PC: `launcher/hd/HdPlants.cs` finds the plants, `HdPlantPainter.cs` paints them.
