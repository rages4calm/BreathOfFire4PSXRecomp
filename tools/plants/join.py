"""Puts what Blender drew into the two pictures the Companion has inside: python join.py OUTDIR   (needs numpy and opencv-python)

OUTDIR holds face.png and light.png (leaves.py) and bark.png (bark.py). launcher/hd/plants/leaves.png gets the kinds that are used, one row
each: above, which way each dot of a leaf faces and how solid it is; below, how light it is by itself.
"""
import sys
from pathlib import Path

import cv2
import numpy as np

DRAWN = ["broad", "long", "round", "maple", "fern", "needle", "blade", "heart", "twig", "flower", "palm", "three"]
USED = ["broad", "long", "round", "maple", "fern", "blade", "flower", "palm", "three"]          # as in HdPlantPainter.cs
CELL = 115.2

out = Path(sys.argv[1])
to = Path(__file__).resolve().parents[2] / "launcher" / "hd" / "plants"
face, light = (cv2.imread(str(out / name), cv2.IMREAD_UNCHANGED) for name in ("face.png", "light.png"))
rows = [round(DRAWN.index(kind) * CELL) for kind in USED]
above = [face[y:y + 115] for y in rows]
below = [np.dstack([light[y:y + 115, :, 0]] * 3 + [np.full((115, light.shape[1]), 255, np.uint8)]) for y in rows]
cv2.imwrite(str(to / "leaves.png"), np.vstack(above + below), [cv2.IMWRITE_PNG_COMPRESSION, 9])
bark = cv2.imread(str(out / "bark.png"), cv2.IMREAD_GRAYSCALE)
cv2.imwrite(str(to / "bark.png"), np.dstack([bark] * 3), [cv2.IMWRITE_PNG_COMPRESSION, 9])
